/*******************************************************************************
 * @file if_ioctl_id.h
 * @brief SI917 IOCTL definitions, structures, and macros.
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

#ifndef IF_IOCTL_ID
#define IF_IOCTL_ID

/**************************************************************************/ /**
* @addtogroup generic_command_api_on_t31 Generic Command API on T31
* @{
*/

// *****************************************************************************
//                                DEFINES
// *****************************************************************************

/** @def IF_RSI_SSID_LEN
 *  @brief Maximum length of the SSID for the interface.
 */
#define IF_RSI_SSID_LEN           34

/** @def IF_CUSTOM_ETHERTYPE
 *  @brief Custom Ethernet type for the interface.
 */
#define IF_CUSTOM_ETHERTYPE       0x8386

/** @def IF_EVENT_FILE
 *  @brief Sysfs event file path for SI917 events.
 */
#define IF_EVENT_FILE          "/sys/kernel/si917_kobject/event"
/** @def IF_DEV_CHARACTER_FILE
 *  @brief Character device file path for SI917.
 */
#define IF_DEV_CHARACTER_FILE  "/dev/si917"

/** @def IF_MAX_RXQUEUE_LEN
 *  @brief Maximum length of the RX queue.
 */
#define IF_MAX_RXQUEUE_LEN     20

/** @def IF_DEBUG
 *  @brief Debug flag (0=disabled, 1=enabled).
 */
#define IF_DEBUG               0

#if IF_DEBUG

/** @def IF_PRINT_DEBUG
 *  @brief Macro to print debug messages.
 */
#define IF_PRINT_DEBUG(fmt, ...) printf("[DEBUG] " fmt, ##__VA_ARGS__)

#else //IF_DEBUG

/** @def IF_PRINT_DEBUG
 *  @brief No-op macro when debug is disabled.
 */
#define IF_PRINT_DEBUG(fmt, ...)

#endif //IF_DEBUG

//******************************************************************************
//                          TYPEDEF ENUMERATIONS
//******************************************************************************

/**
 * @struct if_buffer_info_t
 * @brief Buffer information structure.
 */
typedef struct buffer_info {
    unsigned short length;     /**< Length of the buffer */
    unsigned char *buffer;     /**< Pointer to the buffer */
} if_buffer_info_t;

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

#endif // IF_IOCTL_ID

/** @} (end addtogroup generic_command_api_on_t31 Generic Command API on T31 */