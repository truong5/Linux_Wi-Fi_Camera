#ifndef _WIFI_H_
#define _WIFI_H_

#include "sl_wifi.h"
#include "sl_status.h"
#include "sl_si91x_driver.h"
#include "sl_wifi_callback_framework.h"
#include "sl_wifi_device.h"
#include "sl_net_wifi_types.h"
#include "sl_net_si91x.h"
#include "sl_net.h"
#include "sli_wifi_utility.h"

#define WIFI_DEBUG                      1

/**
 * @brief Maximum length of the WiFi SSID.
 */
#define WIFI_RSI_SSID_LEN               34

#define WIFI_PREFIX                     "\r\n[WIFI INFO    ]:"
#define ADDR_EXP(addr)                  addr[0], addr[1], addr[2], addr[3]
#define MAC_EXP(mac)                    mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]
//******************************************************************************
//                          TYPEDEF ENUMERATIONS
//******************************************************************************

/**
 * @brief Structure holding Wi-Fi credentials.
 *
 * - ssid: Pointer to the SSID string.
 * - ssid_len: Length of the SSID.
 * - psk: Pointer to the password string.
 * - psk_len: Length of the password.
 * - security: Security type (e.g., WPA2, WPA3).
 */
typedef struct {
    uint8_t ssid_len; ///< Length of the SSID
    uint8_t *ssid;    ///< Pointer to the SSID string
    uint8_t psk_len;  ///< Length of the password
    uint8_t *psk;     ///< Pointer to the password string
    sl_wifi_security_t security; ///< Security type (e.g., WPA2, WPA3)
} wifi_credential_t;

/**
 * @brief Structure holding current Wi-Fi connection information.
 *
 * Contains connection status, SSID, BSSID, IP address and security type.
 */
typedef struct __packed {
    uint8_t connection_status;       ///< 0: disconnected, 1: connected
    uint8_t ssid[WIFI_RSI_SSID_LEN]; ///< Remote SSID
    uint8_t bssid[6];                ///< Remote BSSID
    sl_ip_address_type_t type;       ///< IP address type (IPv4 or IPv6)
    struct {
        sl_net_ipv4_setting_t ipv4;  ///< Remote IPv4 Address
        sl_net_ipv6_setting_t ipv6;  ///< Remote IPv6 Address
    } ip;
    sl_wifi_security_t security;     ///< Security type of the connected AP
} __attribute__((packed, aligned(1))) wifi_info_t;

static inline const char *wifi_scan_security_to_string(uint8_t security_mode) {
    switch (security_mode) {
        case SL_WIFI_OPEN:
            return "open";
        case SL_WIFI_WPA:
            return "wpa";
        case SL_WIFI_WPA2:
            return "wpa2";
        case SL_WIFI_WPA_WPA2_MIXED:
            return "wpa_wpa2";
        case SL_WIFI_WPA3:
            return "wpa3";
        case SL_WIFI_WPA3_TRANSITION:
            return "wpa3_transition";
        case SL_WIFI_WPA_ENTERPRISE:
            return "wpa_enterprise";
        case SL_WIFI_WPA2_ENTERPRISE:
            return "wpa2_enterprise";
        case SL_WIFI_WPA3_ENTERPRISE:
            return "wpa3_enterprise";
        case SL_WIFI_WPA3_TRANSITION_ENTERPRISE:
            return "wpa3_trans_enterp";
        default:
            return "unknown";
    }
}

//******************************************************************************
//                          ETHERNET PROTOCOL HELPERS
//******************************************************************************

typedef enum {
    ETH_PROTO_IPV4    = 0x0800,
    ETH_PROTO_ARP     = 0x0806,
    ETH_PROTO_IPV6    = 0x86DD,
    ETH_PROTO_CUSTOM  = 0x8386,
    ETH_PROTO_UNKNOWN = 0x0000,
} ethernet_protocol_t;

static inline char* ethernet_protocol_to_string(ethernet_protocol_t protocol) {
    switch (protocol) {
        case ETH_PROTO_IPV4:   return "IPv4";
        case ETH_PROTO_ARP:    return "ARP";
        case ETH_PROTO_IPV6:   return "IPv6";
        case ETH_PROTO_CUSTOM: return "Custom";
        default:               return "Unknown";
    }
}

//******************************************************************************
//                          FUNCTION PROTOTYPES
//******************************************************************************
void wifi_init(void *argument);
sl_status_t wifi_scan_callback_register(void);
sl_status_t wifi_scan_callback_unregister(void);
void wifi_connect_handler(const uint8_t* cmd_data, const uint8_t len);
uint8_t wifi_convert_buffer_to_wifi_credential(const uint8_t *buf, uint8_t buf_len, wifi_credential_t *credential);
void wifi_connect(void);
sl_status_t wifi_connect_with_network_info(wifi_credential_t *credential, bool is_send_event_callback);
void wifi_info_handler(void);
void wifi_disconnect_handler(void);
sl_status_t wifi_disconnect_callback(sl_wifi_event_t event, sl_status_t status_code, void *data, uint32_t data_length, void *optional_arg);
void wifi_get_port_from_ip_pkg(const uint8_t *packet, uint16_t length, uint16_t *src_port, uint16_t *dst_port);
void wifi_icmp_handle(const uint8_t *pkg, uint16_t length);
void wifi_dhcp_handle(const uint8_t *pkg, uint16_t length);

#endif /* _WIFI_H_ */