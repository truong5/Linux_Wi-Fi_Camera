/*******************************************************************************
 * @file if_wifi_type.h
 * @brief Defines Wi-Fi types, enums, and structures.
 *
 * This file includes enumerations and typedefs required for the Wi-Fi
 * configuration and operation.
 *
********************************************************************************
* # License
* <b>Copyright 2025 Silicon Laboratories Inc. www.silabs.com</b>
********************************************************************************
*
* The licensor of this software is Silicon Laboratories Inc. Your use of this
* software is governed by the terms of Silicon Labs Master Software License
* Agreement (MSLA) available at
* www.silabs.com/about-us/legal/master-software-license-agreement. This
* software is distributed to you in Source Code format and is governed by the
* sections of the MSLA applicable to Source Code.
*
*******************************************************************************/

#ifndef IF_WIFI_TYPE_H
#define IF_WIFI_TYPE_H

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <stdbool.h>
#include <sys/socket.h>
#include <arpa/inet.h>  // for htons

/**************************************************************************/ /**
* @addtogroup generic_command_wifi_on_t31 Generic Command Wi-Fi on T31
* @{
*/

//******************************************************************************
//                                 DEFINES
//******************************************************************************

/// @brief Macro to set a specific bit in an unsigned integer.
/// @param bit The bit position to set.
/// @return An unsigned integer with the specified bit set.
/// @note Used for bitfield operations.
#ifndef BIT
#define BIT(bit) ((unsigned int)1U << bit)
#endif

/**
 * @brief Maximum length of a string to represent an IPv6 address.
 *
 * This macro defines the size of the buffer needed to store the printable
 * representation of an IPv6 address, including the terminating null byte.
 * According to standards, this value is set to 46.
 */
#define INET6_ADDRSTRLEN            46

/// @brief Maximum length for BSSID.
#define IF_BSSID_LEN                6
/// @brief IPv4 address length.
#define IF_IPV4_ADDRESS_LEN         4
/// @brief IPv6 address length.
#define IF_IPV6_ADDRESS_LEN         16
/// @brief SSID length for Wi-Fi networks.
#define IF_SI917_RSI_SSID_LEN       34
/// @brief Maximum Wi-Fi buffers length.
#define IF_WIFI_BUF_MAX_LENGTH      IF_GEN_COM_DATA_LEN_MAX

/** @def IF_WIFI_SSID_BUF_VALUE_LEN
 *  @brief Buffer size for storing Wi-Fi SSID values.
 */
#define IF_WIFI_SSID_BUF_VALUE_LEN  32

/** @def IF_NET_WIFI_PSK_CREDENTIAL_ENTRY_MAX_DATA_LEN
 *  @brief Maximum data length for a Wi-Fi PSK credential entry.
 */
#define IF_NET_WIFI_PSK_CREDENTIAL_ENTRY_MAX_DATA_LEN 196

//******************************************************************************
//                          TYPEDEF ENUMERATIONS
//******************************************************************************

/// @brief Wi-Fi client commands.
typedef enum {
    IF_WIFI_CMD_CLI_GET_WIFI_INFO,
    IF_WIFI_CMD_CLI_WIFI_SCAN,
    IF_WIFI_CMD_CLI_WIFI_CONNECT,
    IF_WIFI_CMD_CLI_WIFI_DISCONNECT,
    IF_WIFI_CMD_CLI_WIFI_CONNECT_PROFILE,
} if_wifi_command_t;

/**
  * @enum if_wifi_security_t
  * @brief Enumeration for Wi-Fi security types.
  *
  * @note WPA3 Transition security type is not currently supported while running as an Access Point (AP).
  * @note To enable any WPA3 mode on 917, the bit represented by the macro [SL_WIFI_EXT_FEAT_IEEE_80211W](../wiseconnect-api-reference-guide-si91x-driver/si91-x-extended-custom-feature-bitmap#sl-si91-x-ext-feat-ieee-80211-w) must be set in the [ext_custom_feature_bit_map](../wiseconnect-api-reference-guide-si91x-driver/sl-si91x-boot-configuration-t#ext-custom-feature-bit-map).
  */
#ifdef DOXYGEN

typedef enum {
  IF_WIFI_OPEN                       = 0,  ///< Wi-Fi Open security type
  IF_WIFI_WPA                        = 1,  ///< Wi-Fi WPA security type
  IF_WIFI_WPA2                       = 2,  ///< Wi-Fi WPA2 security type
  IF_WIFI_WEP                        = 3,  ///< Wi-Fi WEP security type
  IF_WIFI_WPA_ENTERPRISE             = 4,  ///< Wi-Fi WPA enterprise security type
  IF_WIFI_WPA2_ENTERPRISE            = 5,  ///< Wi-Fi WPA2 enterprise security type
  IF_WIFI_WPA_WPA2_MIXED             = 6,  ///< Wi-Fi WPA/WPA2 mixed security type that supports both WPA and WPA2
  IF_WIFI_WPA3                       = 7,  ///< Wi-Fi WPA3 security type
  IF_WIFI_WPA3_TRANSITION            = 8,  ///< Wi-Fi WPA3 Transition security type (not currently supported in AP mode)
  IF_WIFI_WPA3_ENTERPRISE            = 9,  ///< Wi-Fi WPA3 enterprise security type
  IF_WIFI_WPA3_TRANSITION_ENTERPRISE = 10, ///< Wi-Fi WPA3 Transition enterprise security type

  IF_WIFI_SECURITY_UNKNOWN = 0xFFFF, ///< Wi-Fi Unknown Security type
} if_wifi_security_t;

#else // DOXYGEN

typedef enum __attribute__((packed)){
  IF_WIFI_OPEN                       = 0,  ///< Wi-Fi Open security type
  IF_WIFI_WPA                        = 1,  ///< Wi-Fi WPA security type
  IF_WIFI_WPA2                       = 2,  ///< Wi-Fi WPA2 security type
  IF_WIFI_WEP                        = 3,  ///< Wi-Fi WEP security type
  IF_WIFI_WPA_WPA2_MIXED             = 6,  ///< Wi-Fi WPA/WPA2 mixed security type that supports both WPA and WPA2
  IF_WIFI_WPA3                       = 7,  ///< Wi-Fi WPA3 security type
  IF_WIFI_SECURITY_UNKNOWN = 0xFFFF, ///< Wi-Fi Unknown Security type
} if_wifi_security_t;

#endif //DOXYGEN

/**
 * @brief Enumeration of IP address types.
 *
 * This enumeration defines the supported IP address types within the Wi-Fi module.
 * It includes IPv4, various IPv6 sub-types (unspecified, link-local, site-local, and global),
 * as well as an invalid IP address type.
 *
 * @note The IPv6 types are defined relative to a base value (IF_IPV6).
 */
#ifdef DOXYGEN

typedef enum {
  IF_IPV4            = (1 << 2),    ///< IPv4 address
  IF_IPV6            = (1 << 3),    ///< IPv6, Unspecified sub-type
  IF_IPV6_LINK_LOCAL = IF_IPV6 + 1, ///< IPv6, Link local address
  IF_IPV6_SITE_LOCAL = IF_IPV6 + 2, ///< IPv6, Site local address
  IF_IPV6_GLOBAL     = IF_IPV6 + 3, ///< IPv6, Global address
  IF_INVALID_IP      = 0            ///< This enumeration value represents an invalid IP address.
} if_ip_address_type_t;

#else  //DOXYGEN

typedef enum __attribute__((packed)) {
  IF_IPV4            = (1 << 2),    ///< IPv4 address
  IF_IPV6            = (1 << 3),    ///< IPv6, Unspecified sub-type
  IF_IPV6_LINK_LOCAL = IF_IPV6 + 1, ///< IPv6, Link local address
  IF_IPV6_SITE_LOCAL = IF_IPV6 + 2, ///< IPv6, Site local address
  IF_IPV6_GLOBAL     = IF_IPV6 + 3, ///< IPv6, Global address
  IF_INVALID_IP      = 0            ///< This enumeration value represents an invalid IP address.
} if_ip_address_type_t;

#endif //DOXYGEN

/**
 * @brief A simple data structure.
 *
 * This structure holds two integer values:
 * - base: can be used as an offset or starting value.
 * - len: represents a length or size.
 */
typedef struct {
  int base;
  int len;
} data_t;

/// IPv4 address object
typedef union {
  unsigned int value;   ///< IPv4 address as a unsigned int
  unsigned char bytes[4]; ///< IPv4 address as unsigned char[4]
} if_ipv4_address_t;

/// IPv6 address object
typedef union {
  unsigned int value[4]; ///< IPv6 address as a unsigned int[4]
  unsigned char bytes[16]; ///< IPv6 address as unsigned char[16]
} if_ipv6_address_t;

/**
 * @brief IPv4 address settings for a network interface.
 *
 * @details
 * This structure configures the IPv4 parameters for a network interface.
 * It includes:
 * - ip_address: The IPv4 address assigned to the interface.
 * - gateway: The IPv4 default gateway address.
 * - netmask: The IPv4 network mask.
 */
typedef struct {
  if_ipv4_address_t ip_address; ///< IPv4 address.
  if_ipv4_address_t gateway;    ///< Default gateway address.
  if_ipv4_address_t netmask;    ///< IPv4 network mask.
} if_net_ipv4_setting_t;

/**
 * @brief IPv6 address settings for a network interface.
 *
 * @details
 * This structure configures the IPv6 parameters for a network interface. 
 * It includes:
 * - link_local_address: The IPv6 link-local address used for communication within the local network.
 * - global_address: The IPv6 global address used for routing traffic externally.
 * - gateway: The IPv6 address of the network gateway.
 */
typedef struct {
    if_ipv6_address_t link_local_address; ///< IPv6 link-local address.
    if_ipv6_address_t global_address;       ///< IPv6 global address.
    if_ipv6_address_t gateway;              ///< IPv6 gateway address.
} if_net_ipv6_setting_t;

/**
 * @brief Structure for storing Wi-Fi credentials.
 *
 * This structure holds the SSID and password information required for
 * establishing a Wi-Fi connection.
 *
 * Members:
 * - ssid_len: The length of the SSID string.
 * - ssid: Pointer to a null-terminated character array holding the SSID.
 * - psk_len: The length of the password string.
 * - psk: Pointer to a null-terminated character array holding the password.
 * - security: The security type of the Wi-Fi network, represented by the
 *             if_wifi_security_t enumeration.
 */
typedef struct {
    unsigned char ssid_len;
    char *ssid;
    unsigned char psk_len;
    char *psk;
    if_wifi_security_t security;
} if_wifi_credential_t;

/**
 * @brief Structure for storing Wi-Fi scan result data.
 *
 * This structure holds detailed scan results for a discovered Wi-Fi access point.
 * It contains information such as the radio channel, security mode, RSSI value, network type, SSID, and BSSID.
 */
typedef struct {
    unsigned char rf_channel;    ///< Channel number of the AP
    unsigned char security_mode; ///< Security mode of the AP
    unsigned char rssi_val;      ///< RSSI value of the AP
    unsigned char network_type;  ///< AP network type
    unsigned char ssid[34];      ///< SSID of the AP
    unsigned char bssid[6];      ///< BSSID of the AP
    unsigned char reserved[2];   ///< Reserved
} if_scan_info_t;           ///< Struct of scan result data

#ifdef DOXYGEN

/**
 * @brief Structure holding current Wi-Fi connection information.
 *
 * This structure contains details about the current Wi-Fi connection including:
 * - connection status
 * - remote SSID and BSSID
 * - IP configuration information based on a specified IP address type
 * - security type of the connected access point
 *
 * The IP configuration consists of:
 *   - type: indicates the IP address type (e.g. IPv4 or IPv6)
 *   - ip: a nested structure containing:
 *         - v4: IPv4 settings (contains IP address, gateway, and netmask)
 *         - v6: IPv6 settings (contains link-local address, global address, and gateway)
 */
typedef struct {
  unsigned char connection_status;                          ///< 0: disconnected, 1: connected
  unsigned char ssid[IF_SI917_RSI_SSID_LEN];                ///< Remote SSID
  unsigned char bssid[IF_BSSID_LEN];                        ///< Remote BSSID
  if_ip_address_type_t type;                                ///< IP Address Type
  struct {
      if_net_ipv4_setting_t v4;                             ///< IPv4 settings
      if_net_ipv6_setting_t v6;                             ///< IPv6 settings
  } ip;
  if_wifi_security_t security;                              ///< Security type of the connected AP
} if_wifi_info_t;
# else // DOXYGEN

/**
 * @brief Structure holding current Wi-Fi connection information.
 *
 * This structure contains details about the current Wi-Fi connection including:
 * - connection status
 * - remote SSID and BSSID
 * - IP configuration information based on a specified IP address type
 * - security type of the connected access point
 *
 * The IP configuration consists of:
 *   - type: indicates the IP address type (e.g. IPv4 or IPv6)
 *   - ip: a nested structure containing:
 *         - v4: IPv4 settings (contains IP address, gateway, and netmask)
 *         - v6: IPv6 settings (contains link-local address, global address, and gateway)
 */
typedef struct {
  unsigned char connection_status;                          ///< 0: disconnected, 1: connected
  unsigned char ssid[IF_SI917_RSI_SSID_LEN];                ///< Remote SSID
  unsigned char bssid[IF_BSSID_LEN];                        ///< Remote BSSID
  if_ip_address_type_t type;                                ///< IP Address Type
  struct {
      if_net_ipv4_setting_t v4;                             ///< IPv4 settings
      if_net_ipv6_setting_t v6;                             ///< IPv6 settings
  } ip;
  if_wifi_security_t security;                              ///< Security type of the connected AP
} __attribute__((packed, aligned(1))) if_wifi_info_t;

#endif // DOXYGEN

#endif // IF_WIFI_TYPE_H

/** @} (end addtogroup generic_command_wifi_on_t31 Generic Command Wi-Fi on T31) */