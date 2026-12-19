#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <unistd.h>
#include <string.h>
#include <time.h>
#include <poll.h>
#include <stddef.h>
#include <linux/if_packet.h>
#include <net/ethernet.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <arpa/inet.h>

// Packet filter in kernel BPF
#include <linux/filter.h>
#include <linux/if_ether.h>
#include <linux/ip.h>
#include <linux/udp.h>

// Logging configuration
#ifndef DHCP_LOG_ENABLED
#define DHCP_LOG_ENABLED 1  // Set to 0 to disable all logging
#endif

#if DHCP_LOG_ENABLED
#define DHCP_LOG(fmt, ...) printf("[DHCP] " fmt, ##__VA_ARGS__)
#define DHCP_LOG_INFO(fmt, ...) printf("[DHCP-INFO] " fmt, ##__VA_ARGS__)
#define DHCP_LOG_ERROR(fmt, ...) printf("[DHCP-ERROR] " fmt, ##__VA_ARGS__)
#define DHCP_LOG_DEBUG(fmt, ...) printf("[DHCP-DEBUG] " fmt, ##__VA_ARGS__)
#else
#define DHCP_LOG(fmt, ...)
#define DHCP_LOG_INFO(fmt, ...)
#define DHCP_LOG_ERROR(fmt, ...)
#define DHCP_LOG_DEBUG(fmt, ...)
#endif

#define DHCP_SERVER_PORT 67
#define DHCP_CLIENT_PORT 68
#define DHCP_DISCOVER 1
#define DHCP_REQUEST 3
#define DHCP_OFFER 2
#define DHCP_ACK 5
#define DHCP_NAK 6
#define DHCP_RELEASE 7
#define DHCP_MAGIC_COOKIE 0x63825363

// DHCP Options
#define DHCP_OPTION_MESSAGE_TYPE 53
#define DHCP_OPTION_REQUESTED_IP 50
#define DHCP_OPTION_SERVER_ID 54
#define DHCP_OPTION_PARAM_REQUEST 55
#define DHCP_OPTION_SUBNET_MASK 1
#define DHCP_OPTION_ROUTER 3
#define DHCP_OPTION_DNS 6
#define DHCP_OPTION_LEASE_TIME 51
#define DHCP_OPTION_RENEWAL_TIME 58
#define DHCP_OPTION_REBIND_TIME 59
#define DHCP_OPTION_END 255
#define DHCP_OPTION_PAD 0

// BOOTP operation codes
#define BOOTP_REQUEST 1
#define BOOTP_REPLY 2

// Hardware types
#define HARDWARE_ETHERNET 1

// Hardware address length
#define HARDWARE_ADDR_LEN_ETHERNET 6

#define ETH_HDR_LEN 14
#define IP_HDR_LEN  20
#define UDP_HDR_LEN 8

struct sock_filter dhcp_filter[] = {

    /* Load EtherType */
    BPF_STMT(BPF_LD  | BPF_H | BPF_ABS, 12),
    /* EtherType == IPv4 ? */
    BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, ETH_P_IP, 0, 7),
    /* Load IP protocol */
    BPF_STMT(BPF_LD  | BPF_B | BPF_ABS, 23),
    /* UDP ? */
    BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, IPPROTO_UDP, 0, 5),
    /* Load UDP source port */
    BPF_STMT(BPF_LD  | BPF_H | BPF_ABS, 34),
    /* Source port == 67 ? */
    BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, 67, 0, 3),
    /* Load UDP destination port */
    BPF_STMT(BPF_LD  | BPF_H | BPF_ABS, 36),
    /* Destination port == 68 ? */
    BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, 68, 0, 1),
    /* Accept packet */
    BPF_STMT(BPF_RET | BPF_K, 0xFFFFFFFF),
    /* Reject packet */
    BPF_STMT(BPF_RET | BPF_K, 0),
};

struct sock_fprog prog = {
    .len = sizeof(dhcp_filter) / sizeof(dhcp_filter[0]),
    .filter = dhcp_filter,
};

static int ifindex;
// DHCP lease state structure
struct dhcp_lease {
    uint32_t client_ip;        // Assigned IP address
    uint32_t server_ip;        // DHCP server IP
    uint32_t lease_time;       // Lease duration in seconds
    uint32_t renewal_time;     // T1 - Time to start renewal (50% of lease)
    uint32_t rebind_time;      // T2 - Time to start rebinding (87.5% of lease)
    time_t lease_start;        // When lease was acquired
    uint8_t server_id[4];      // Server identifier
    uint8_t client_mac[6];     // Client MAC address
    int is_valid;              // Whether lease is currently valid
};

struct dhcp_packet {
    uint8_t op, htype, hlen, hops;
    uint32_t xid;
    uint16_t secs, flags;
    uint32_t ciaddr, yiaddr, siaddr, giaddr;
    uint8_t chaddr[16];
    uint8_t sname[64];
    uint8_t file[128];
    uint32_t magic_cookie;
    uint8_t options[312];
};

struct dhcp_lease current_lease = {0}; // Initialize lease structure

uint16_t ip_checksum(const uint8_t *ip_hdr, uint16_t len) {
    uint32_t sum = 0;

    // Sum all 16-bit words
    while (len > 1) {
        sum += ((uint16_t)ip_hdr[0] << 8) | ip_hdr[1];
        ip_hdr += 2;
        len -= 2;
    }

    // If odd number of bytes, pad last byte with zero
    if (len) 
        sum += ((uint16_t)ip_hdr[0] << 8);

    // Fold carries into 16 bits
    while (sum >> 16) {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }

    // One's complement
    return (uint16_t)(~sum);
}

void add_header(uint8_t *eth_packet, const uint8_t *dhcp_packet, uint16_t dhcp_packet_len) {
    if (dhcp_packet == NULL || dhcp_packet_len == 0) {
        printf("Invalid packet format\n");
        return;
    }

    uint8_t eth_hdr[ETH_HDR_LEN] = {0};
    uint8_t ip_hdr[IP_HDR_LEN] = {0};
    uint8_t udp_hdr[UDP_HDR_LEN] = {0, 68, 0, 67, 0, 0, 0, 0}; // UDP header: src port 68, dest port 67
    uint16_t total_len = dhcp_packet_len + 28;       // 20 bytes IP header + 8 bytes UDP header
    uint16_t udp_len = 8 + dhcp_packet_len;

    // Setup Ethernet header
    memset(eth_hdr, 0xFF, 6);        // Destination MAC: Broadcast
    memcpy(eth_hdr + 6, current_lease.client_mac, 6); // Source MAC
    eth_hdr[12] = 0x08;              // EtherType: IPv4
    eth_hdr[13] = 0x00;              // EtherType: IPv4

    // Setup UDP header
    udp_hdr[4] = udp_len >> 8;
    udp_hdr[5] = udp_len & 0xFF;

    // Setup IP header
    uint16_t id = rand();           // Identification, or a counter
    ip_hdr[0] = (0x04 << 4) | 0x05; // Version(4) + IHL(5) * 4 = 20
    ip_hdr[2] = total_len >> 8;     // Total IP length (high byte)
    ip_hdr[3] = total_len & 0xFF;   // Total IP length (low byte)
    ip_hdr[4] = id >> 8;            // Identification (high byte)
    ip_hdr[5] = id & 0xFF;          // Identification (low byte)
    ip_hdr[6] = 0x40;               // Flags + Fragment Offset (high byte)
    ip_hdr[7] = 0x00;               // Flags + Fragment Offset (low byte)
    ip_hdr[8] = 64;                 // TTL
    ip_hdr[9] = 17;                 // Protocol = UDP
    memset(&ip_hdr[12], 0, 4);      // Zero out source
    memset(&ip_hdr[16], 0xFF, 4);   // 0xFF for broadcast destination
    
    uint16_t csum = ip_checksum(ip_hdr, IP_HDR_LEN);
    ip_hdr[10] = csum >> 8;
    ip_hdr[11] = csum & 0xFF;

    memcpy(eth_packet, eth_hdr, ETH_HDR_LEN);
    memcpy(eth_packet + ETH_HDR_LEN, ip_hdr, IP_HDR_LEN);
    memcpy(eth_packet + ETH_HDR_LEN + IP_HDR_LEN, udp_hdr, UDP_HDR_LEN);
    memcpy(eth_packet + ETH_HDR_LEN + IP_HDR_LEN + UDP_HDR_LEN, dhcp_packet, dhcp_packet_len);
}

static int sock;

void set_dhcp_discover_options(uint8_t *options, uint32_t requested_ip) {
    int offset = 0;
    
    // DHCP Message Type
    options[offset++] = DHCP_OPTION_MESSAGE_TYPE;
    options[offset++] = 1;
    options[offset++] = DHCP_DISCOVER;
    
    // Requested IP Address (optional)
    if (requested_ip != 0) {
        options[offset++] = DHCP_OPTION_REQUESTED_IP;
        options[offset++] = 4;
        memcpy(&options[offset], &requested_ip, 4);
        offset += 4;
    }
    
    // Parameter Request List
    options[offset++] = DHCP_OPTION_PARAM_REQUEST;
    options[offset++] = 6;
    options[offset++] = DHCP_OPTION_SUBNET_MASK;
    options[offset++] = DHCP_OPTION_ROUTER;
    options[offset++] = DHCP_OPTION_DNS;
    options[offset++] = DHCP_OPTION_LEASE_TIME;
    options[offset++] = DHCP_OPTION_RENEWAL_TIME;
    options[offset++] = DHCP_OPTION_REBIND_TIME;
    
    // End option
    options[offset++] = DHCP_OPTION_END;
}

void set_dhcp_request_options(uint8_t *options, uint32_t req_ip, uint8_t *server_id, int is_renewal) {
    int offset = 0;
    
    // DHCP Message Type
    options[offset++] = DHCP_OPTION_MESSAGE_TYPE;
    options[offset++] = 1;
    options[offset++] = DHCP_REQUEST;
    
    if (!is_renewal) {
        // Requested IP Address (only for initial request, not renewal)
        options[offset++] = DHCP_OPTION_REQUESTED_IP;
        options[offset++] = 4;
        memcpy(&options[offset], &req_ip, 4);
        offset += 4;
        
        // Server Identifier (only for initial request)
        options[offset++] = DHCP_OPTION_SERVER_ID;
        options[offset++] = 4;
        memcpy(&options[offset], server_id, 4);
        offset += 4;
    }
    
    // Parameter Request List
    options[offset++] = DHCP_OPTION_PARAM_REQUEST;
    options[offset++] = 6;
    options[offset++] = DHCP_OPTION_SUBNET_MASK;
    options[offset++] = DHCP_OPTION_ROUTER;
    options[offset++] = DHCP_OPTION_DNS;
    options[offset++] = DHCP_OPTION_LEASE_TIME;
    options[offset++] = DHCP_OPTION_RENEWAL_TIME;
    options[offset++] = DHCP_OPTION_REBIND_TIME;
    
    // End option
    options[offset++] = DHCP_OPTION_END;
}

void dhcp_broadcast(struct dhcp_packet *pkg, uint32_t xid) {
    uint16_t total_len = ETH_HDR_LEN + IP_HDR_LEN + UDP_HDR_LEN + sizeof(struct dhcp_packet);
    uint8_t *eth_packet = malloc(total_len);

    // Build DHCPDISCOVER packet
    memset(pkg, 0, sizeof(*pkg));
    pkg->op = BOOTP_REQUEST;
    pkg->htype = HARDWARE_ETHERNET;
    pkg->hlen = HARDWARE_ADDR_LEN_ETHERNET;
    pkg->xid = xid;
    pkg->flags = htons(0x8000); // Broadcast flag - IMPORTANT!
    memcpy(pkg->chaddr, current_lease.client_mac, HARDWARE_ADDR_LEN_ETHERNET);
    pkg->magic_cookie = htonl(DHCP_MAGIC_COOKIE);
    set_dhcp_discover_options(pkg->options, 0); // No specific requested IP

    add_header(eth_packet, (uint8_t *)pkg, sizeof(*pkg));

    struct sockaddr_ll addr;
    memset(&addr, 0, sizeof(addr));

    addr.sll_family   = AF_PACKET;
    addr.sll_protocol = htons(ETH_P_IP);
    addr.sll_ifindex  = ifindex;

    addr.sll_halen = ETH_ALEN;
    memset(addr.sll_addr, 0xff, ETH_ALEN);   // Broadcast MAC

    printf("\nSending DHCPDISCOVER packet with xid 0x%08x\r\n", ntohl(xid));
    int ret = sendto(sock, eth_packet, total_len, 0, (struct sockaddr *)&addr, sizeof(addr));
    if (ret < 0)
        perror("sendto");
    free(eth_packet);
}

bool wait_dhcp(uint32_t xid, int expected_type, struct dhcp_packet *recv, uint8_t *server_id) {
    struct pollfd pfd;

    pfd.fd = sock;
    pfd.events = POLLIN;      // Wait for data to read
    
    if (expected_type == DHCP_OFFER)
        printf("Polling() socket fd for DHCP offer message\r\n");
    else if (expected_type == DHCP_ACK)
        printf("Polling() socket fd for DHCP ACK message\r\n");

    int ready = poll(&pfd, 1, 20000); // Wait up to 5 seconds
    if (ready) {
        if (pfd.revents & POLLIN) {
            uint8_t buffer[1500];
            ssize_t len = recvfrom(sock, buffer, sizeof(buffer), 0, NULL, NULL);
            if (len < 0)
                return false;
            
            memset(recv, 0, sizeof(*recv));
            memcpy(recv, buffer + ETH_HDR_LEN + IP_HDR_LEN + UDP_HDR_LEN, sizeof(*recv));
            
            if (xid == recv->xid) {
                if (expected_type == DHCP_OFFER) {
                    struct iphdr *ip = (struct iphdr *)(buffer + ETH_HDR_LEN);
                    char server_ip[INET_ADDRSTRLEN];
                    char offered_ip[INET_ADDRSTRLEN];

                    inet_ntop(AF_INET, &(struct in_addr){ .s_addr = ip->saddr }, server_ip, sizeof(server_ip));
                    inet_ntop(AF_INET, &(struct in_addr){ .s_addr = recv->yiaddr }, offered_ip, sizeof(offered_ip));
                    printf("Received DHCP offer message:\n\r- From: %s\n\r- Xid: 0x%08x\r\n- Offered IP: %s\r\n", server_ip, ntohl(recv->xid), offered_ip);
                    if (recv->options[0] == DHCP_OPTION_MESSAGE_TYPE && recv->options[2] == expected_type) {
                        for (int i = 0; i < len - offsetof(struct dhcp_packet, options); ) {
                            if (recv->options[i] == DHCP_OPTION_SERVER_ID && recv->options[i+1] == 4) {
                                memcpy(server_id, &recv->options[i+2], 4);
                                return true;
                            }
                            if (recv->options[i] == DHCP_OPTION_END) break;
                            i += 2 + recv->options[i+1];
                        }
                    } else {
                        printf("Unexpected DHCP message type: %d\r\n", recv->options[2]);
                    }
                } else if (expected_type == DHCP_ACK) {
                    if (recv->options[2] == DHCP_ACK) {
                        printf("Received DHCP ACK message\r\n\n");
                        // Parse options to extract lease times
                        uint8_t *options = recv->options;
                        for (int i = 0; i < 312 && options[i] != DHCP_OPTION_END; ) {
                            if (options[i] == DHCP_OPTION_PAD) { i++; continue; } // Padding
                            
                            uint8_t option_type = options[i];
                            uint8_t option_len = options[i + 1];
                            
                            switch (option_type) {
                                case DHCP_OPTION_LEASE_TIME:
                                    if (option_len == 4) {
                                        current_lease.lease_time = ntohl(*(uint32_t*)&options[i + 2]);
                                        current_lease.renewal_time = current_lease.lease_time / 2; // 50%
                                        current_lease.rebind_time = (current_lease.lease_time * 7) / 8; // 87.5%
                                        current_lease.is_valid = 1;
                                    }
                                    break;
                                case DHCP_OPTION_RENEWAL_TIME:
                                    if (option_len == 4) {
                                        current_lease.renewal_time = ntohl(*(uint32_t*)&options[i + 2]);
                                    }
                                    break;
                                case DHCP_OPTION_REBIND_TIME:
                                    if (option_len == 4) {
                                        current_lease.rebind_time = ntohl(*(uint32_t*)&options[i + 2]);
                                    }
                                    break;
                            }
                            
                            i += 2 + option_len;
                        }
    
                        printf("Lease parsed: lease_time=%u, renewal_time=%u, rebind_time=%u\n", current_lease.lease_time, current_lease.renewal_time, current_lease.rebind_time);
                        // close(sock);
                        return true;
                    } else if (recv->options[2] == DHCP_NAK) {
                        printf("Received DHCP NAK message\r\n");
                    }
                    return true; // For simplicity, assume ACK is valid if xid matches
                }
            } else {
                printf("DHCP offer does not match the expected xid: 0x%08x\r\n", ntohl(recv->xid));
            }
        }
    } else {
        if (expected_type == DHCP_OFFER)
            printf("No DHCP offer received within timeout\r\n");
        else if (expected_type == DHCP_ACK)
            printf("No DHCP ACK received within timeout\r\n");
    }
    return false;
}

int lease_expired(struct dhcp_lease *lease) {
    if (!lease->is_valid) return 1;
    
    time_t now = time(NULL);
    time_t elapsed = now - lease->lease_start;
    
    return (elapsed >= lease->lease_time);
}

int lease_needs_renewal(struct dhcp_lease *lease) {
    if (!lease->is_valid) return 1;
    
    time_t now = time(NULL);
    time_t elapsed = now - lease->lease_start;
    
    return (elapsed >= lease->renewal_time);
}

void dhcp_request(uint32_t xid, uint32_t yiaddr, uint8_t *server_id) {
    struct dhcp_packet pkg = {0};
    uint16_t total_len = ETH_HDR_LEN + IP_HDR_LEN + UDP_HDR_LEN + sizeof(struct dhcp_packet);
    uint8_t *eth_packet = malloc(total_len);

    pkg.op = BOOTP_REQUEST;
    pkg.htype = HARDWARE_ETHERNET;
    pkg.hlen = HARDWARE_ADDR_LEN_ETHERNET;
    pkg.xid = xid;
    pkg.flags = htons(0x8000); // Broadcast flag
    memcpy(pkg.chaddr, current_lease.client_mac, 6);
    pkg.magic_cookie = htonl(DHCP_MAGIC_COOKIE);
    set_dhcp_request_options(pkg.options, yiaddr, server_id, 0); // is_renewal = 0

    add_header(eth_packet, (uint8_t *)&pkg, sizeof(pkg));

    // Send DHCPREQUEST
    struct sockaddr_ll addr;
    memset(&addr, 0, sizeof(addr));

    addr.sll_family   = AF_PACKET;
    addr.sll_protocol = htons(ETH_P_IP);
    addr.sll_ifindex  = ifindex;

    addr.sll_halen = ETH_ALEN;
    memset(addr.sll_addr, 0xff, ETH_ALEN);   // Broadcast MAC

    printf("\nSending DHCPREQUEST packet with xid 0x%08x\r\n", ntohl(pkg.xid));
    int ret = sendto(sock, eth_packet, total_len, 0, (struct sockaddr *)&addr, sizeof(addr));
    if (ret < 0)
        perror("sendto");
    free(eth_packet);

}

void dhcp_renew_lease(struct dhcp_packet *packet) {
    if ((sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)) < 0) {
        printf("Failed to create socket for DHCP renewal\n");
        return;
    }

    // Set socket options
    int broadcast = 1;
    setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast));
    
    int reuse = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    // Bind to current IP address for renewal
    struct sockaddr_in bind_addr = {0};
    bind_addr.sin_family = AF_INET;
    bind_addr.sin_port = htons(DHCP_CLIENT_PORT);
    bind_addr.sin_addr.s_addr = current_lease.client_ip; // Bind to current IP
    
    if (bind(sock, (struct sockaddr *)&bind_addr, sizeof(bind_addr)) < 0) {
        printf("Failed to bind to current IP for renewal\n");
        close(sock);
        return;
    }

    // Build DHCPREQUEST packet for renewal
    memset(packet, 0, sizeof(*packet));
    packet->op = BOOTP_REQUEST;
    packet->htype = HARDWARE_ETHERNET;
    packet->hlen = HARDWARE_ADDR_LEN_ETHERNET;
    packet->xid = htonl(rand());
    packet->ciaddr = current_lease.client_ip; // Current IP address
    memcpy(packet->chaddr, current_lease.client_mac, 6);
    packet->magic_cookie = htonl(DHCP_MAGIC_COOKIE);
    set_dhcp_request_options(packet->options, 0, NULL, 1); // is_renewal = 1

    // Send DHCPREQUEST to server (unicast for renewal)
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(DHCP_SERVER_PORT);
    addr.sin_addr.s_addr = current_lease.server_ip;
    
    if (sendto(sock, packet, sizeof(*packet), 0, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        printf("Failed to send DHCP renewal request\n");
        close(sock);
        return;
    }
    
    printf("DHCP renewal request sent with XID: 0x%08x\n", ntohl(packet->xid));
}

int main(int argc, char *argv[]) {
    struct dhcp_packet pkg = {0};
    uint8_t server_id[4];
    int lease_acquired = 0;
    struct ifreq ifr;

    // Open socket
    sock = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_IP));
    if (sock < 0) {
        perror("socket");
        return -1;
    }

    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, "wlan0", IFNAMSIZ - 1);

    if (ioctl(sock, SIOCGIFHWADDR, &ifr) < 0) {
        perror("SIOCGIFHWADDR");
        return -1;
    }
    memcpy(current_lease.client_mac, ifr.ifr_hwaddr.sa_data, HARDWARE_ADDR_LEN_ETHERNET);
    printf("Source MAC: %02x:%02x:%02x:%02x:%02x:%02x\n",
           current_lease.client_mac[0], current_lease.client_mac[1], current_lease.client_mac[2],
           current_lease.client_mac[3], current_lease.client_mac[4], current_lease.client_mac[5]);

    ifindex = if_nametoindex("wlan0");
    if (ifindex == 0) {
        perror("if_nametoindex");
        exit(EXIT_FAILURE);
    }

    struct sockaddr_ll sll = {
        .sll_family = AF_PACKET,
        .sll_ifindex = ifindex,
        .sll_protocol = htons(ETH_P_IP),
    };
    bind(sock, (struct sockaddr *)&sll, sizeof(sll));

    if (setsockopt(sock, SOL_SOCKET, SO_ATTACH_FILTER, &prog, sizeof(prog)) < 0) {
        perror("SO_ATTACH_FILTER");
        exit(EXIT_FAILURE);
    }

    while(1) {
        if (!lease_acquired && lease_expired(&current_lease)) {
            uint32_t xid = htonl(rand());
            dhcp_broadcast(&pkg, xid);
            if (!wait_dhcp(xid, DHCP_OFFER, &pkg, server_id)) {
                printf("Failed to receive DHCP offer. Resend broadcast...\r\n");
                // sleep(5); // Wait before retrying
                continue;
            }
            dhcp_request(xid, pkg.yiaddr, server_id);
            if (!wait_dhcp(xid, DHCP_ACK, &pkg, NULL)) {
                printf("Failed to receive DHCP ACK. Resend broadcast...\r\n");
                // sleep(5); // Wait before retrying
                continue;
            }

            // Set IP address on interface
            char cmd[128];
            snprintf(cmd, sizeof(cmd), "ifconfig wlan0 %s", inet_ntoa(*(struct in_addr *)&pkg.yiaddr));
            if (system(cmd) != 0) continue;

            current_lease.client_ip = pkg.yiaddr;
            current_lease.server_ip = *(uint32_t *)server_id;

            lease_acquired = 1; // For demonstration, assume lease is acquired after one attempt
            printf("Set IP address to: %s\r\n", inet_ntoa(*(struct in_addr *)&pkg.yiaddr));

            // Calculate next renewal time
            current_lease.lease_start = time(NULL);
            time_t next_renewal = current_lease.lease_start + current_lease.renewal_time;
            char renewal_time_str[64];
            strftime(renewal_time_str, sizeof(renewal_time_str), "%Y-%m-%d %H:%M:%S", localtime(&next_renewal));
            printf("Next renewal scheduled for: %s\n", renewal_time_str);
        } else if (lease_needs_renewal(&current_lease)) {
            // Try to renew existing lease
            // printf("Attempting to renew DHCP lease\n");
            
            // if (dhcp_renew_lease(ifname, &current_lease)) {
            //     printf("DHCP lease renewed successfully\n");
                
            //     // Calculate next renewal time
            //     time_t next_renewal = current_lease.lease_start + current_lease.renewal_time;
            //     char renewal_time_str[64];
            //     strftime(renewal_time_str, sizeof(renewal_time_str), "%Y-%m-%d %H:%M:%S", 
            //             localtime(&next_renewal));
            //     printf("Next renewal scheduled for: %s\n", renewal_time_str);
            // } else {
            //     printf("DHCP renewal failed, will try full handshake next time\n");
            //     current_lease.is_valid = 0; // Mark lease as invalid
            // }
        } else {
            printf("Lease acquired, waiting for renewal time...\r\n");
            sleep(300); // Simulate waiting for lease renewal
        }
    }
    return 0;
}