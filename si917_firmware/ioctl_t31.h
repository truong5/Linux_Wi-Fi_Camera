#ifndef IOCTL_T31_H_
#define IOCTL_T31_H_

/**************************************************************************/ /**
 * @addtogroup ingenic_smart_camera_app Wifi Application
 * @{
 */

//*****************************************************************************
//                                 DEFINES
//*****************************************************************************

/*! \def RSI_SSID_LEN
 *  \brief Maximum length of the SSID string.
 */
#define IS_CUSTOM_ETHERTYPE_PACKET      0XFF

/*! \def RSI_SSID_LEN
 *  \brief Maximum length of the SSID string.
 */
#define RSI_SSID_LEN                    34
/*! \def CUSTOM_ETHERTYPE
 *  \brief Custom Ethertype value.
 */
#define CUSTOM_ETHERTYPE                0x8386
/*! \def SIOCSIWESSID
 *  \brief IOCTL command to set the Wireless ESSID.
 */
#define SIOCSIWESSID                    0x8B1A
/*! \def SIOCSIWENCODE
 *  \brief IOCTL command to set the Wireless Encryption.
 */
#define SIOCSIWENCODE                   0x8B2A
/*! \def SIOCS_CUSTOM_MAC
 *  \brief IOCTL command to set a custom MAC address.
 */
#define SIOCS_CUSTOM_MAC                0xAA11
/*! \def SIOCS_CUSTOM_IP
 *  \brief IOCTL command to set a custom IP address.
 */
#define SIOCS_CUSTOM_IP                 0xAA22
/*! \def SIOCS_CUSTOM_SCAN_WIFI
 *  \brief IOCTL command to scan for WiFi networks.
 */
#define SIOCS_CUSTOM_SCAN_WIFI          0xAA33
/*! \def SIOCS_CUSTOM_GET_SSID
 *  \brief IOCTL command to retrieve the SSID.
 */
#define SIOCS_CUSTOM_GET_SSID           0xAA44

/*! \def POS_MARK
 *  \brief Position of the packet marker.
 */
#define POS_MARK                        0
/*! \def POS_LEN_PACKET
 *  \brief Position of the packet length field.
 */
#define POS_LEN_PACKET                  1
/*! \def POS_MAC_DST
 *  \brief Position of the destination MAC address.
 */
#define POS_MAC_DST                     3
/*! \def POS_MAC_SRC
 *  \brief Position of the source MAC address.
 */
#define POS_MAC_SRC                     9
/*! \def POS_COMMON_HEADER
 *  \brief Position of the common header in the packet.
 */
#define POS_COMMON_HEADER               15
/*! \def POS_IP_TYPE
 *  \brief Position of the IP type field.
 */
#define POS_IP_TYPE                     17
/*! \def POS_LEN_COMMAND
 *  \brief Position of the command length field.
 */
#define POS_LEN_COMMAND                 19
/*! \def POS_DATA_COMMAND
 *  \brief Position where the command data begins.
 */
#define POS_DATA_COMMAND                20

/*! \def POS_DATA_REQ
 *  \brief Position of the request data.
 */
#define POS_DATA_REQ                    20
/*! \def POS_DATA_IPV4
 *  \brief Position of the IPv4 address in the packet.
 */
#define POS_DATA_IPV4                   21
/*! \def POS_DATA_MAC
 *  \brief Position of the MAC address in the packet.
 */
#define POS_DATA_MAC                    21
/*! \def POS_DATA_SCAN_COUNT_WIFI
 *  \brief Position for the WiFi scan count value.
 */
#define POS_DATA_SCAN_COUNT_WIFI        21
/*! \def POS_DATA_LEN_SSID
 *  \brief Position of the SSID length data.
 */
#define POS_DATA_LEN_SSID               21
/*! \def POS_DATA_SSID_NAME
 *  \brief Position where the SSID name starts.
 */
#define POS_DATA_SSID_NAME              22
/*! \def PADDING_INDEX_BUF_TO_LEN
 *  \brief Padding index value from buffer to length.
 */
#define PADDING_INDEX_BUF_TO_LEN        2

/*! \def REQUEST_INFOR
 *  \brief Command identifier for requesting information.
 */
#define REQUEST_INFOR                   1
/*! \def REPLY_INFOR
 *  \brief Command identifier for replying with information.
 */
#define REPLY_INFOR                     2

//***************************************************************************/
//                          TYPEDEF ENUMERATIONS
//***************************************************************************/

/**
 * @brief Enumeration for T31 command types.
 *
 * This enumeration defines the command types for T31 operations:
 * - REQUEST_INFO: Command used to request module information.
 * - REPLY_INFO: Command used to reply with the requested information.
 * - UNKNOWN_INFO: Represents an unrecognized or unsupported command.
 */
typedef enum {
    REQUEST_INFO    = 1,
    REPLY_INFO      = 2,
    UNKNOWN_INFO    = 0XFF,
} si917_type_command_t;

/**
 * @brief Enumeration for positions in the Ethernet packet.
 *
 * This enumeration defines constant offsets for various fields in an Ethernet packet,
 * such as the marker, packet length, MAC addresses, command fields, and more.
 * These positions are used when parsing or constructing Ethernet packets for IOCTL operations.
 */
typedef enum {
    SI917_ETH_POS_MARK                  = 0,
    SI917_ETH_POS_LEN_PACKET            = 1,
    SI917_ETH_POS_MAC_DST               = 3,
    SI917_ETH_POS_MAC_SRC               = 9,
    SI917_ETH_POS_COMMON_HEADER         = 15,
    SI917_ETH_POS_IOCTL_CMD             = 17,
    SI917_ETH_POS_TYPE_CMD              = 21,
    SI917_ETH_POS_LEN_DATA              = 22,
    SI917_ETH_POS_DATA                  = 24,

    SI917_ETH_POS_IP_TYPE               = 17,
    SI917_ETH_POS_LEN_DATA_COMMAND      = 19,
    SI917_ETH_POS_DATA_COMMAND          = 20,
    SI917_ETH_POS_DATA_REQ              = 20,
    SI917_ETH_POS_DATA_IPV4             = 21,
    SI917_ETH_POS_DATA_MAC              = 21,
    SI917_ETH_POS_DATA_SCAN_COUNT_WIFI  = 21,
    SI917_ETH_POS_DATA_LEN_SSID         = 21,
    SI917_ETH_POS_DATA_SSID_NAME        = 22
} si917_eth_packet_position_t;

#endif /* IOCTL_T31_H_ */