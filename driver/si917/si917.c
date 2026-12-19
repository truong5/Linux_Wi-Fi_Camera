#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/mmc/sdio_func.h>
#include <linux/mmc/card.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/netdevice.h>
#include <linux/etherdevice.h>
#include <linux/workqueue.h>
#include <linux/uaccess.h>
#include <linux/ioctl.h>
#include <linux/atomic.h>

#define DEBUG                        0

//******************************************************************************
//                           DEFINES & TYPEDEFS
//******************************************************************************
#define SDIO_VENDOR_ID_SILABS        0x041b
#define SDIO_DEVICE_ID_SILABS_SI917  0x0917
#define DEVICE_NAME                  "si917"
#define NET_DEV_NAME                 "wlan0"

/** @def IS_CUSTOM_ETHERTYPE_PACKET
 *  @brief Custom Ethertype packet identifier.
 */
#define IS_CUSTOM_ETHERTYPE_PACKET        0XFF

/** @def RSI_SSID_LEN
 *  @brief Maximum length of an SSID.
 */
#define RSI_SSID_LEN        34
/** @def POS_MARK
 *  @brief Position index for the mark in the packet.
 */
#define POS_MARK            0
/** @def POS_LEN_PACKET
 *  @brief Position index for the packet length field.
 */
#define POS_LEN_PACKET      1
/** @def POS_MAC_DST
 *  @brief Position index for the destination MAC address.
 */
#define POS_MAC_DST         3
/** @def POS_MAC_SRC
 *  @brief Position index for the source MAC address.
 */
#define POS_MAC_SRC         9
/** @def POS_COMMON_HEADER
 *  @brief Position index for the common header.
 */
#define POS_COMMON_HEADER   15
/** @def POS_IP_TYPE
 *  @brief Position index for the IP type field.
 */
#define POS_IP_TYPE         17
/** @def POS_LEN_COMMAND
 *  @brief Position index for the command length field.
 */
#define POS_LEN_COMMAND     19
/** @def POS_DATA_COMMAND
 *  @brief Position index where the command data starts.
 */
#define POS_DATA_COMMAND    20

/** @def CUSTOM_ETHERTYPE
 *  @brief Custom Ethernet type used for SI917.
 */
#define CUSTOM_ETHERTYPE        0x8386
/** @def SIOCS_CUSTOM_MAC
 *  @brief IOCTL command for setting a custom MAC address.
 */
#define SIOCS_CUSTOM_MAC        0xAA11
/** @def SIOCS_CUSTOM_IP
 *  @brief IOCTL command for setting a custom IP address.
 */
#define SIOCS_CUSTOM_IP         0xAA22
/** @def SIOCS_CUSTOM_SCAN_WIFI
 *  @brief IOCTL command for initiating a WiFi scan.
 */
#define SIOCS_CUSTOM_SCAN_WIFI  0xAA33
/** @def SIOCS_CUSTOM_GET_SSID
 *  @brief IOCTL command for retrieving the SSID.
 */
#define SIOCS_CUSTOM_GET_SSID   0xAA44

/** @def SIOCSIWSCAN
 *  @brief IOCTL command for initiating a wireless scan.
 */
#define SIOCSIWSCAN  0x8B18
/** @def SIOCGIWSCAN_CUSTOM
 *  @brief Custom IOCTL command for retrieving scan results.
 */
#define SIOCGIWSCAN_CUSTOM  0x8B30

/** @def SIOCS_CUSTOM_ALARM_OVERFLOW
 *  @brief IOCTL command for indicating alarm overflow.
 */
#define SIOCS_CUSTOM_ALARM_OVERFLOW 0xAB23
/** @def SIOCS_CUSTOM_CLEAR_OVERFLOW
 *  @brief IOCTL command for clearing alarm overflow.
 */
#define SIOCS_CUSTOM_CLEAR_OVERFLOW 0xBC64

/** @def POS_DATA_REQ
 *  @brief Position index for the request type in data packets.
 */
#define POS_DATA_REQ        20
/** @def POS_DATA_IPV4
 *  @brief Position index for the IPv4 address in data packets.
 */
#define POS_DATA_IPV4       21
/** @def POS_DATA_MAC
 *  @brief Position index for the MAC address in data packets.
 */
#define POS_DATA_MAC        21
/** @def POS_DATA_SCAN_COUNT_WIFI
 *  @brief Position index for the WiFi scan count in data packets.
 */
#define POS_DATA_SCAN_COUNT_WIFI    21
/** @def POS_DATA_LEN_SSID
 *  @brief Position index for the SSID length in data packets.
 */
#define POS_DATA_LEN_SSID           21
/** @def POS_DATA_SSID_NAME
 *  @brief Position index where the SSID name starts in data packets.
 */
#define POS_DATA_SSID_NAME          22

/** @def MAX_CMD_LENGTH
 *  @brief Maximum allowed command length.
 */
#define MAX_CMD_LENGTH 1500  // or another safe limit
/** @def REQUEST_INFO
 *  @brief Request information command identifier.
 */
#define REQUEST_INFO 1
/** @def REPLY_INFO
 *  @brief Reply information command identifier.
 */
#define REPLY_INFO   2

/** @def SOF
 *  @brief Start Of Frame indicator.
 */
#define SOF 0x01  /**< Start Of Frame */
/** @def ACK
 *  @brief Acknowledge frame reception successfully.
 */
#define ACK 0x06  /**< Acknowledge successful frame reception */
/** @def NAK
 *  @brief Not Acknowledge frame reception.
 */
#define NAK 0x15  /**< Not Acknowledge successful frame reception - please retransmit */
/** @def CAN
 *  @brief Indicates that the frame was dropped and is waiting for ACK.
 */
#define CAN 0x18  /**< Frame received (from host) was dropped - waiting for ACK */

/** @def SDIO_DEBUG_PRINT
 *  @brief Enable or disable debug print statements.
 */
#define SDIO_DEBUG_PRINT 0

/** @def SDIO_STATUS_REG
 *  @brief Register address for SDIO status.
 *
 *  Used to check the status of the SDIO device.
 */
#define SDIO_STATUS_REG 0xf3

/** @def NORMAL_STAT
 *  @brief Normal status value for SDIO.
 *
 *  Indicates that the SDIO device is operating normally.
 */
#define NORMAL_STAT      0

/** @def OVERFLOW_STAT
 *  @brief Overflow status value for SDIO.
 *
 *  Indicates that the SDIO device has encountered an overflow condition.
 */
#define OVERFLOW_STAT    1

typedef unsigned char uc;

typedef struct buffer_info {
    unsigned short length;     /**< Length of the buffer */
    uc *buffer;     /**< Pointer to the buffer */
} if_buffer_info_t;

typedef struct buffer_info_kernel {
    uint16_t length;    /**< Length of the buffer */
    uint8_t __user *buffer; /**< Pointer to the user-space buffer */
} si917_buffer_info_kernel_t;

//******************************************************************************
//                           FUNCTION PROTOTYPES
//******************************************************************************
static ssize_t event_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf);
static ssize_t event_store(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count);
static void si917_sdio_process(struct work_struct *work);
static netdev_tx_t si917_start_xmit(struct sk_buff *skb, struct net_device *dev);
static void si917_setup(struct net_device *dev);
static long si917_ioctl_handler(struct file *file, unsigned int cmd, unsigned long arg);
int si917_sysfs_init(void);
void si917_sysfs_exit(void);
//******************************************************************************
//                           LOCAL VARIABLES
//******************************************************************************
static dev_t si917_dev;
static struct cdev si917_cdev;
static struct class *si917_class;
static struct device *si917_device;
static struct net_device *si917_netdev;
static struct sdio_func *si917_sdio_func;
static const struct file_operations si917_ioctl = {
    .owner = THIS_MODULE,
    .unlocked_ioctl = si917_ioctl_handler,
};

/** Event attribute for sysfs notifications */
static struct kobj_attribute event_attribute = __ATTR(event, 0664, event_show, event_store);
/** Pointer to the SI917 kernel object */
static struct kobject *kobj;
/** Buffer storing event data for sysfs */
static unsigned char event_data[255] = {0xFF};
/** Flag to indicate if event_store was recently invoked */
static bool is_event_store_called = false;

static bool mac_set = false;
/** Si917 workqueue */
static struct work_struct si917_work;
/** Buffer for tx data */
static uc *net_tx_buffer;
/** Buffer for rx data */
static uc *net_rx_buffer;
/** Head of the transmit socket buffer queue */
static struct sk_buff_head skb_tx_head;
static atomic_t sdio_fault = ATOMIC_INIT(0);

/** Buffer holding scan count information */
unsigned char scan_count[4];
/** Buffer to receive SSID name from the kernel */
char ssid_name[128]; // Buffer to receive data from the kernel

/** Structure holding the WiFi information returned from device */
// si917_wifi_info_t wifi_info_917_return;
/** Completion structure for reply notifications */
struct completion reply_done;

/** Si917 netdev ops */
static struct net_device_ops si917_netdev_ops = {
    .ndo_start_xmit = si917_start_xmit,
};

//******************************************************************************
//                                IOCTL COMMANDS
//******************************************************************************

/**
 * @def IF_IOCTL_ID_SERIAL_API
 * @brief IOCTL command ID for the Serial API.
 *
 * This command is used to send and receive data through the Serial API.
 */
/* SERIAL_API */
#define IF_IOCTL_ID_SERIAL_API          _IOWR('S', 1, if_buffer_info_t)

/**
 * @brief Aligns a given length based on SDIO requirements.
 *
 * Calls sdio_align_size() with the provided length.
 *
 * @param len Length to align.
 * @return Aligned length.
 */
static int si917_sdio_align_size(int len)
{
    int ret = 0;
    ret = sdio_align_size(si917_sdio_func, len);
    return ret;
}

/**
 * @brief Copies data from SDIO IO to the destination buffer.
 *
 * Performs alignment checks and copies data from the SDIO device into dst.
 *
 * @param func Pointer to the sdio_func structure.
 * @param reg_id Register identifier.
 * @param dst Destination buffer.
 * @param count Number of bytes to copy.
 * @return Return value from sdio_memcpy_fromio().
 */
static int si917_sdio_copy_from_io(struct sdio_func *func, unsigned int reg_id, void *dst, size_t count)
{
	unsigned int sdio_addr = reg_id << 2;
	int ret;

	//WARN(reg_id > 7, "chip only has 7 registers");
	WARN(((uintptr_t)dst) & 3, "unaligned buffer size");
	WARN(count & 3, "unaligned buffer address");

	ret = sdio_readsb(func, dst, sdio_addr, count);
    
	return ret;
}

/**
 * @brief Copies data from the source buffer to SDIO IO.
 *
 * Checks for unaligned addresses and writes data to the SDIO device.
 *
 * @param func Pointer to the sdio_func structure.
 * @param reg_id Register identifier.
 * @param src Source buffer.
 * @param count Number of bytes to copy.
 * @return Return value from sdio_writesb().
 */
static int si917_sdio_copy_to_io(struct sdio_func *func, unsigned int reg_id, const void *src, size_t count) 
{
    unsigned int sdio_addr = reg_id << 2;
    int ret;

    //WARN(reg_id > 7, "chip only has 7 registers");
    WARN(((uintptr_t)src) & 3, "unaligned buffer size");
    WARN(count & 3, "unaligned buffer address");
    ret = sdio_writesb(func, sdio_addr, (void *)src, count);
    
    return ret;
}

/** Flag indicating if the transmit queue has been stopped */
volatile uint8_t req_stop_queue = 0;

//******************************************************************************
//                           FUNCTION
//******************************************************************************
/**
 * @brief Store user-provided event data into the kernel buffer.
 *
 * Copies input from userspace into event_data and marks that event_store was called.
 *
 * @param kobj Pointer to the kobject.
 * @param attr Pointer to the kobj_attribute.
 * @param buf Userspace buffer containing event data.
 * @param count Number of bytes in buf.
 * @return Number of bytes stored.
 */
static ssize_t event_store(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{
    // printk("Event store called\n");
    is_event_store_called = true;
    // Copy data from userspace buffer to kernel buffer
    if (count > sizeof(event_data) - 1)
        count = sizeof(event_data) - 1;

    memcpy(event_data, buf, count);
    event_data[count] = '\0'; // Null-terminate the string

    return count;
}

/**
 * @brief Show event data via sysfs.
 *
 * Reads the event data from the rx_data_buffer and copies either the
 * stored event_data (if recently written) or the raw rx_data_buffer into buf.
 *
 * @param kobj Pointer to the kobject.
 * @param attr Pointer to the kobj_attribute.
 * @param buf Buffer into which event data is copied.
 * @return Number of bytes copied.
 */
static ssize_t event_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
    size_t len = 0;

    // printk("Event show called\n");
    if (net_rx_buffer[0] == SOF) {
      len = net_rx_buffer[1] + 2;
      // printk("Receive response with len: %d\n",len);
    } else {
      len = 1;
      // printk("Value net_rx_buffer[0]: %d\n",net_rx_buffer[0]);
    }
    // for(i = 0; i < len; i++) {
    //     // printk("%02x ", net_rx_buffer[i]);
    // }
    // // printk("\n");
    if (is_event_store_called) {
        len = strlen(event_data);
        memcpy(buf, event_data, len);
        is_event_store_called = false;
    } else {
        memcpy(buf, net_rx_buffer, len);
    }


    return len; // Example read function
}

// workqueue to transfer data.
static void si917_sdio_process(struct work_struct *work) {
    int i;
    struct sk_buff *skb;
    int aligned_len = 0;
    int ret = -1;
    unsigned int checksum = 0;
    unsigned int net_val;

    while ((skb = skb_dequeue(&skb_tx_head)) != NULL)
    {
        if (atomic_read(&sdio_fault)) {
            dev_kfree_skb(skb);
            continue;
        }

        memcpy(&net_val, skb->data, sizeof(net_val));
        unsigned int host_val = ntohl(net_val);

        if (host_val == IF_IOCTL_ID_SERIAL_API) { // 4 byte magic padded in app htonl(IF_IOCTL_ID_SERIAL_API)
            aligned_len = si917_sdio_align_size(skb->len - 4);
            memset(net_tx_buffer, 0, aligned_len);
#if DEBUG
            netdev_info(si917_netdev, "recv ioctl serial api packet len: %d\n", skb->len - 4);
            printk("recv ioctl serial api packet len: %d, aligned_len: %d\n", skb->len - 4, aligned_len);
#endif
            for(i = 0 ; i < skb->len -4 ; i ++) {
                net_tx_buffer[i] = skb->data[i+4];
            }
        } else { // used for dhcp (raw socket),
            aligned_len = si917_sdio_align_size(skb->len + POS_MAC_DST + 3);
#if DEBUG
            //netdev_info(si917_netdev, "recv network packet len: %d\n", skb->len);
            netdev_info(si917_netdev, "aligned_len: %d, recv network packet len: %d\n", aligned_len, skb->len);
#endif
            aligned_len = si917_sdio_align_size(skb->len + POS_MAC_DST + 3);
            memset(net_tx_buffer, 0, aligned_len);

            net_tx_buffer[POS_MARK] = 0xFF;
            net_tx_buffer[POS_LEN_PACKET] = (skb->len)>>8;
            net_tx_buffer[POS_LEN_PACKET+1] = (skb->len)&0xFF;
            for(i = 0 ; i < skb->len ; i ++) {
                net_tx_buffer[i+POS_MAC_DST] = skb->data[i];
            }
    
            checksum = 0;
            for(i = 0 ; i < skb->len+POS_MAC_DST ; i ++)
            {
                checksum += net_tx_buffer[i];
            }
            net_tx_buffer[skb->len+POS_MAC_DST] = (uc)checksum;
            net_tx_buffer[skb->len+POS_MAC_DST+1] = 0xAA;
            net_tx_buffer[skb->len+POS_MAC_DST+2] = 0x55;
        }
        
        
        ret = -1;
        
        uc val;
        int rt;
        sdio_claim_host(si917_sdio_func);
        val = sdio_f0_readb(si917_sdio_func, SDIO_STATUS_REG,&rt);
        if (rt) {
            atomic_set(&sdio_fault, 1);
            netif_stop_queue(si917_netdev);
            netdev_err(si917_netdev, "SDIO status read failed: %d\n", rt);
        } else if (val != OVERFLOW_STAT) {
            // print_hex_dump(KERN_INFO, "si917 TX buffer: ", DUMP_PREFIX_OFFSET, 16, 1, net_tx_buffer, aligned_len, false);
            ret = si917_sdio_copy_to_io(si917_sdio_func,
                                        5,
                                        net_tx_buffer,
                                        aligned_len);                
            if (ret != 0) {
                atomic_set(&sdio_fault, 1);
                netif_stop_queue(si917_netdev);
                netdev_err(si917_netdev,
                           "SDIO TX failed: %d; interface stopped\n", ret);
            }
        }
        sdio_release_host(si917_sdio_func);

        dev_kfree_skb(skb);
    }
        
    if ((req_stop_queue == 1) && (skb_queue_len(&skb_tx_head) < 10)) {
        req_stop_queue = 0;
        netif_wake_queue(si917_netdev);
    }
}

// called when apps send an ioctl command.
static long si917_ioctl_handler(struct file *file, unsigned int cmd, unsigned long arg) {
    struct sk_buff *skb;
    si917_buffer_info_kernel_t cmd_info;

    if (cmd == IF_IOCTL_ID_SERIAL_API) {
        if (copy_from_user(&cmd_info, (si917_buffer_info_kernel_t __user *)arg, sizeof(cmd_info))) 
            return -EFAULT;

        if (cmd_info.length > MAX_CMD_LENGTH || cmd_info.length == 0)
            return -EINVAL;

        skb = alloc_skb(cmd_info.length, GFP_ATOMIC);
        if (!skb) 
            return -ENOMEM;
        
        memcpy(skb_put(skb, cmd_info.length), cmd_info.buffer, cmd_info.length);

        skb->dev = si917_netdev;
        skb->protocol = htons(CUSTOM_ETHERTYPE);
        skb->pkt_type = PACKET_OUTGOING;  
        skb->ip_summed = CHECKSUM_NONE;  

        skb_reset_mac_header(skb);        

        skb_queue_tail(&skb_tx_head, skb);

        if (!work_pending(&si917_work)) 
            schedule_work(&si917_work);

        if ((req_stop_queue == 0) && (skb_queue_len(&skb_tx_head) > 200)) {
            req_stop_queue = 1;
            netif_stop_queue(si917_netdev);
        }
        return 0;

    } else {
        dev_info(si917_device, "Invalid IOCTL command: %u\n", cmd);
        return -EINVAL; // Invalid command
    }
}

/**
 * @brief Processes SDIO IRQ events.
 *
 * Reads incoming SDIO data, determines packet type, and either
 * processes serial API packets or raises a sysfs event.
 *
 * @param func Pointer to the sdio_func structure.
 */
static void si917_sdio_irq_handler(struct sdio_func *func)
{
    int ret;
    int len = 0;
    int i;
    int is_serial_api_packet = false;
    struct sk_buff	*skb;

    if (atomic_read(&sdio_fault))
        return;

    ret = si917_sdio_copy_from_io(func, 5, net_rx_buffer, 1536);
    if (ret) {
        atomic_set(&sdio_fault, 1);
        netif_stop_queue(si917_netdev);
        netdev_warn(si917_netdev, "SDIO RX read failed: %d\n", ret);
        return;
    }
    
    // Decode the length
    if (net_rx_buffer[POS_MARK] == IS_CUSTOM_ETHERTYPE_PACKET) { // custom ethertype packet (MAC reply)
        len = net_rx_buffer[POS_LEN_PACKET]*256;
        len += net_rx_buffer[POS_LEN_PACKET+1];
    } else { // serial api packet
        switch (net_rx_buffer[0]) {
            case SOF:
            case CAN:
                len = net_rx_buffer[1];
                is_serial_api_packet = true;
                break;

            case ACK:
            case NAK:
                len = 1;
                is_serial_api_packet = true;
                break;

            default:
                break;
        }
    }
    if (len > 0 && len < 1530) {
        if ((net_rx_buffer[POS_COMMON_HEADER] == CUSTOM_ETHERTYPE>>8) && (net_rx_buffer[POS_COMMON_HEADER+1] == (uc)((CUSTOM_ETHERTYPE)&(0xFF))) && (net_rx_buffer[POS_MARK] == IS_CUSTOM_ETHERTYPE_PACKET)) {
            // received mac response.
            if (net_rx_buffer[POS_IP_TYPE] == SIOCS_CUSTOM_MAC>>8 && net_rx_buffer[POS_IP_TYPE+1] == (uc)(SIOCS_CUSTOM_MAC&0xFF) && net_rx_buffer[POS_DATA_REQ]==REPLY_INFO) {
                if (!mac_set) {
                    uint8_t mac[ETH_ALEN];
                    ether_addr_copy(mac, &net_rx_buffer[POS_DATA_MAC]);
                    eth_hw_addr_set(si917_netdev, mac);
                    netdev_info(si917_netdev, "MAC address set to %pM\n", mac);
                    mac_set = true;
                }
            } else {
                printk("Unknown command\n");
            }
        } else {
            if (is_serial_api_packet) 
                sysfs_notify(kobj, NULL, "event");
        }
        if (!is_serial_api_packet && mac_set == true) { // receive raw data packet.
            skb = netdev_alloc_skb(si917_netdev, len);
            skb_put(skb, len);
        
            for(i = 0 ; i < len ; i ++) {
                skb->data[i] = net_rx_buffer[i+POS_MAC_DST];
            }
        
            skb->protocol = eth_type_trans(skb, si917_netdev);			
            skb->ip_summed = CHECKSUM_UNNECESSARY;

            ret = netif_receive_skb(skb);
        }
    } else {
        pr_info("Discard the sdio packet\n");
    }
}

/**
 * @brief Subscribes to SDIO interrupts.
 *
 * Claims the SDIO host, sets the IRQ handler, and releases the host.
 *
 * @param func Pointer to the sdio_func structure.
 * @return Zero on success or a negative error code.
 */
static int si917_sdio_irq_subscribe(struct sdio_func *func)
{
    int ret;
    sdio_claim_host(func);
    ret = sdio_claim_irq(func, si917_sdio_irq_handler);
    sdio_release_host(func);
    
    return ret;
}

/**
 * @brief Unsubscribes from SDIO interrupts.
 *
 * Claims the SDIO host, releases the IRQ, and then releases the host.
 *
 * @param func Pointer to the sdio_func structure.
 * @return Zero on success.
 */
static int si917_sdio_irq_unsubscribe(struct sdio_func *func)
{
    int ret;
    sdio_claim_host(func);
    ret = sdio_release_irq(func);
    sdio_release_host(func);
    
    return ret;
}

static netdev_tx_t si917_start_xmit(struct sk_buff *skb, struct net_device *dev) {
    skb_queue_tail(&skb_tx_head, skb);
    
    // schedule workqueue for sending packet 
    if (!work_pending(&si917_work)) {
        schedule_work(&si917_work);
	}
    
    return NETDEV_TX_OK; // tells that the owner of skb is now transfered to driver.
}

static void si917_setup(struct net_device *dev) {
    ether_setup(dev);
    dev->flags |= IFF_NOARP;
    dev->netdev_ops = &si917_netdev_ops;
}

static int si917_probe(struct sdio_func *func, const struct sdio_device_id *id) {
    int err;

    // Allocate and initialize the net device
    si917_netdev = alloc_netdev(0, NET_DEV_NAME, NET_NAME_USER, si917_setup);
    if (!si917_netdev) 
        return -ENOMEM;

    err = register_netdev(si917_netdev);
    if (err) {
        free_netdev(si917_netdev);
        return err;
    }
    netdev_info(si917_netdev, "netdev registered\n");

    // Initialize the workqueue for processing SDIO events
    INIT_WORK(&si917_work, si917_sdio_process);
    netdev_info(si917_netdev, "created workqueue\n");
    
    // create tx and rx buffer
    net_tx_buffer = kzalloc(2048, GFP_KERNEL);
    net_rx_buffer = kzalloc(2048, GFP_KERNEL);
    if (!net_tx_buffer || !net_rx_buffer) {
        err = -ENOMEM;
        goto errror;
    }
    netdev_info(si917_netdev, "created tx and rx buffers\n");

    si917_sdio_func = func;
    atomic_set(&sdio_fault, 0);
    func->card->quirks |= MMC_QUIRK_LENIENT_FN0 | MMC_QUIRK_BLKSZ_FOR_BYTE_MODE | MMC_QUIRK_BROKEN_BYTE_MODE_512;
    
    // Get MAC address from SDIO function and set it to netdev
    sdio_claim_host(func);
    sdio_enable_func(func);
    
    // Block of 64 bytes is more efficient than 512B for frame sizes < 4k
    sdio_set_block_size(func, 256);
    
    sdio_release_host(func);
    err = si917_sdio_irq_subscribe(func);
    
    struct sk_buff *skb;
    struct ethhdr *eth;
    int min_payload_size = 46;  
    int data_len;
    char command[100];
    char mac[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
    command[0] = SIOCS_CUSTOM_MAC>>8;
    command[1] = SIOCS_CUSTOM_MAC&0xFF;
    command[2] = 1;//len
    command[3] = REQUEST_INFO;
    data_len = 4;
    
    int pad_size = (data_len < min_payload_size) ? (min_payload_size - data_len) : 0;
    int total_len = sizeof(struct ethhdr) + data_len + pad_size;
    
    netdev_info(si917_netdev, "send get MAC commnand\n");
    skb_queue_head_init(&skb_tx_head);
    skb = alloc_skb(total_len + NET_IP_ALIGN, GFP_ATOMIC);
    if (!skb) {
        return -1;
    }
    skb_reserve(skb, NET_IP_ALIGN);  

    eth = (struct ethhdr *)skb_put(skb, sizeof(struct ethhdr));
    memcpy(eth->h_dest, mac, ETH_ALEN);           
    memcpy(eth->h_source, mac, ETH_ALEN);   
    eth->h_proto = htons(CUSTOM_ETHERTYPE);            

    memcpy(skb_put(skb, data_len), command, data_len);

    if (pad_size > 0) {
        memset(skb_put(skb, pad_size), 0x00, pad_size);  
    }

    skb->dev = si917_netdev;
    skb->protocol = eth->h_proto;
    skb->pkt_type = PACKET_OUTGOING;  
    skb->ip_summed = CHECKSUM_NONE;   

    skb_reset_mac_header(skb);        
    skb_queue_tail(&skb_tx_head, skb);
    if (!work_pending(&si917_work)) schedule_work(&si917_work);
    
    if ((req_stop_queue == 0) && (skb_queue_len(&skb_tx_head) > 200)) {
        req_stop_queue = 1;
        netif_stop_queue(si917_netdev);
    }
    return 0;

errror:
    kfree(net_tx_buffer);
    kfree(net_rx_buffer);
    if (si917_netdev) {
        free_netdev(si917_netdev);
    }
    return err;
}

static void si917_remove(struct sdio_func *func) {
    struct sk_buff *skb;

    if (si917_sdio_func) 
        si917_sdio_irq_unsubscribe(si917_sdio_func);
    si917_sdio_func = NULL;
    
    cancel_work_sync(&si917_work);
    while ((skb = skb_dequeue(&skb_tx_head)) != NULL)
        dev_kfree_skb(skb);

    if (si917_netdev) {
        unregister_netdev(si917_netdev);
        free_netdev(si917_netdev);
        si917_netdev = NULL;
    }
    kfree(net_tx_buffer);
    net_tx_buffer = NULL;
    kfree(net_rx_buffer);
    net_rx_buffer = NULL;
}

static const struct sdio_device_id si917_sdio_ids[] = {
    { SDIO_DEVICE(SDIO_VENDOR_ID_SILABS, SDIO_DEVICE_ID_SILABS_SI917) },
    { },
};

MODULE_DEVICE_TABLE(sdio, si917_sdio_ids);

static struct sdio_driver si917_sdio_driver = {
    .name     = DEVICE_NAME,
    .id_table = si917_sdio_ids,
    .probe    = si917_probe,
    .remove   = si917_remove,
};

int si917_sysfs_init(void)
{
    int error = 0;

    kobj = kobject_create_and_add("si917_kobject", kernel_kobj);
    if (!kobj)
        return -ENOMEM;

    error = sysfs_create_file(kobj, &event_attribute.attr);
    if (error) {
        kobject_put(kobj);
    }

    return error;
}

void si917_sysfs_exit(void)
{
    kobject_put(kobj);
}

static int __init si917_init(void)
{
    int ret;
    
    /* Allocate major/minor */
    ret = alloc_chrdev_region(&si917_dev, 0, 1, DEVICE_NAME);
    if (ret < 0) 
        return -ENOMEM;

    /* Initialize cdev */
    cdev_init(&si917_cdev, &si917_ioctl);
    si917_cdev.owner = THIS_MODULE;
    ret = cdev_add(&si917_cdev, si917_dev, 1);
    if (ret < 0)
        goto error;

    /* Create class */
    si917_class = class_create("si917_class");
    if ((ret = IS_ERR(si917_class)) < 0) 
        goto error;

    /* Create device file in /dev */
    si917_device = device_create(si917_class, NULL, si917_dev, NULL, DEVICE_NAME);
    if ((ret = IS_ERR(si917_device)) < 0) {
        class_destroy(si917_class);
        goto error;
    }  
    dev_info(si917_device, "cdev created\n");  

    ret = sdio_register_driver(&si917_sdio_driver);
    if (ret) {
        device_destroy(si917_class, si917_dev);
        class_destroy(si917_class);
        goto error;
    }

    si917_sysfs_init();

    return 0;

error:
    cdev_del(&si917_cdev);
    unregister_chrdev_region(si917_dev, 1);
    return ret;
}

static void __exit si917_exit(void)
{
    si917_sysfs_exit();
    sdio_unregister_driver(&si917_sdio_driver);
    device_destroy(si917_class, si917_dev);
    class_destroy(si917_class);
    cdev_del(&si917_cdev);
    pr_info("si917: deleted\n");
    unregister_chrdev_region(si917_dev, 1);
    pr_info("wifi: si917 removed\n");
}

// Ensure these functions are exported if they are used by other modules
EXPORT_SYMBOL(si917_sysfs_init);
EXPORT_SYMBOL(si917_sysfs_exit);

module_init(si917_init);
module_exit(si917_exit);

MODULE_AUTHOR("TungDT53");
MODULE_DESCRIPTION("SDIO driver for SiLabs SI917");
MODULE_LICENSE("GPL");