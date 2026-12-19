/*******************************************************************************
 *  @file if_generic_command.h
 *  @brief Interface for SI917 serial API initialization and communication.
 *
 *  Detailed description and licensing information is provided above.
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

#ifndef IF_SERIAL_API_INTERFACE_H
#define IF_SERIAL_API_INTERFACE_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <sys/types.h>
#include <fcntl.h>
#include <unistd.h>
#include <poll.h>
#include <pthread.h>

/**************************************************************************//**
 * @defgroup Linux_App Linux App APIs
 * This is the parent group for all Linux-related APIs.
 * @{
 *****************************************************************************/

/**************************************************************************/ /**
* @defgroup Application_T31 Application on T31
* @ingroup Linux_App
* @brief This group contains the application for T31.
* @{
*/

/**************************************************************************//**
 * @defgroup T31_Generic_Command_APIs T31 Generic Command APIs
 * @ingroup Application_T31
 * This is the parent group for all T31-related generic command APIs.
 * @{
 *****************************************************************************/

/**************************************************************************//**
 * @defgroup generic_command_api_on_t31 Generic Command API on T31
 * @ingroup T31_Generic_Command_APIs
 * @brief This group contains the generic command APIs specific to T31.
 * @{
 *****************************************************************************/


//******************************************************************************
//                                 DEFINES
//******************************************************************************

/**
 * @brief Debug flag for the generic command interface.
 *
 * Set to 1 to enable debugging logs, or 0 to disable them.
 */
#define IF_GENERIC_COMMAND_DEBUG 0

#if IF_GENERIC_COMMAND_DEBUG
/// @def IF_GENERIC_COMMAND_LOG_PRINTF
/// @brief Print log information messages when debugging is enabled.
#define IF_GENERIC_COMMAND_LOG_PRINTF(fmt, ...)           \
    printf("\n[GC_INFO] " fmt, ##__VA_ARGS__)
#else // IF_GENERIC_COMMAND_DEBUG
/// @def IF_GENERIC_COMMAND_LOG_PRINTF
/// @brief No-op macro when debugging is disabled.
#define IF_GENERIC_COMMAND_LOG_PRINTF(fmt, ...)
#endif // IF_GENERIC_COMMAND_DEBUG

/// @def IF_GENERIC_COMMAND_ERR_PRINTF
/// @brief Macro to print error messages.
#define IF_GENERIC_COMMAND_ERR_PRINTF(fmt, ...)           \
    fprintf(stderr, "\n[GC_ERR] " fmt, ##__VA_ARGS__)

/// @def IF_GENERIC_COMMAND_WRN_PRINTF
/// @brief Macro to print warning messages.
#define IF_GENERIC_COMMAND_WRN_PRINTF(fmt, ...)           \
    fprintf(stderr, "\n[GC_WARN] " fmt, ##__VA_ARGS__)

#undef ASSERT // NOSONAR(c:S959)
/// @def ASSERT
/// @brief Assertion macro: prints error and halts on failure.
#define ASSERT(a) {                                       \
    if (!(a)) {                                          \
        IF_GENERIC_COMMAND_ERR_PRINTF(                  \
            "Assertion failed at %s:%i\n", __FILE__,      \
            __LINE__);                                   \
        while (1) {}                                     \
    }                                                    \
}

#define IF_GEN_COM_BUF_LEN_MAX 0xFF ///< Maximum buffer length

/// @def IF_GEN_COM_DATA_LEN_MAX
/// @brief Maximum data length calculated from buffer and header lengths.
#define IF_GEN_COM_DATA_LEN_MAX (IF_GEN_COM_BUF_LEN_MAX -              \
                                 IF_GEN_COM_FRAME_IF_GEN_COM_HEADER_LEN)

/// @def IF_GEN_COM_SOF_LEN
/// @brief Start-of-Frame length.
#define IF_GEN_COM_SOF_LEN      1

/// @def IF_GEN_COM_HEADER_LEN
/// @brief Header length.
#define IF_GEN_COM_HEADER_LEN   3

/// @def IF_GEN_COM_CHECKSUM_LEN
/// @brief Checksum length.
#define IF_GEN_COM_CHECKSUM_LEN 1

/// @def IF_GEN_COM_FRAME_IF_GEN_COM_HEADER_LEN
/// @brief Total header length in the frame.
#define IF_GEN_COM_FRAME_IF_GEN_COM_HEADER_LEN (IF_GEN_COM_SOF_LEN +          \
                                                IF_GEN_COM_HEADER_LEN +       \
                                                IF_GEN_COM_CHECKSUM_LEN)

/// @def IF_POS_SER_FRAME_LEN
/// @brief Macro to access serial frame length from a pointer.
#define IF_POS_SER_FRAME_LEN(ptr)   (*ptr)

/// @def IF_POS_SER_FRAME_TYPE
/// @brief Macro to access serial frame type.
#define IF_POS_SER_FRAME_TYPE(ptr)  (*(ptr + 1))

/// @def IF_POS_SER_FRAME_CMD
/// @brief Macro to access serial frame command.
#define IF_POS_SER_FRAME_CMD(ptr)   (*(ptr + 2))

/// @def IF_POS_SER_FRAME_DATA
/// @brief Macro to get pointer to serial frame data.
#define IF_POS_SER_FRAME_DATA(ptr)  (ptr + 3)

/// @def IF_SER_LENGTH_DATA
/// @brief Macro to compute length of the serial data segment.
#define IF_SER_LENGTH_DATA(length)  (length - 3)

/// @def IF_WAIT_CALLBACK_FOREVER
/// @brief Interval value indicating an infinite wait.
#define IF_WAIT_CALLBACK_FOREVER    0xFFFFFFFF

//******************************************************************************
//                          TYPEDEF ENUMERATIONS
//******************************************************************************

// ------------------------------
// Asynchronous Command Callback
// ------------------------------
/**
 * @typedef if_async_cmd_callback_t
 * @brief Callback function type for asynchronous command responses.
 *
 * This callback receives the response data and its length.
 *
 * @param buffer Pointer to response data.
 * @param length Length of the response data in bytes.
 */
typedef void (*if_async_cmd_callback_t)(const unsigned char *buffer,
                                        int length);

// ------------------------------
// Command IDs Enumeration
// ------------------------------
/**
 * @enum if_cmd_id_t
 * @brief Enumerates command IDs for the SI917 serial API.
 *
 * Each command corresponds to a distinct operation.
 */
typedef enum {
    IF_CMD_ID_INIT_NCP                          = 0x01, /**< Initialize NCP */
    IF_CMD_ID_917_GET_WIFI_STATUS               = 0x03, /**< Get Wi-Fi status */
    IF_CMD_ID_917_REG_NET_ST_EVT                = 0x04, /**< Register network state event */
    IF_CMD_ID_GET_WIFI_INFO                     = 0x16, /**< Get Wifi info */
    IF_CMD_ID_REG_WIFI_CB_EVT                   = 0x17, /**< Register Wifi callback events */
    IF_CMD_ID_SET_WIFI_SCAN_EVT                 = 0x18, /**< Scan Wifi callback */
    IF_CMD_ID_REG_NET_CONN_EVT                  = 0x19, /**< Connection events callback */
    IF_CMD_ID_REG_NET_IP_EVT                    = 0x1A, /**< IP changed events callback */
    IF_CMD_ID_WIFI_CONNECT                      = 0X1B, /**< Wifi connect */
    IF_CMD_ID_WIFI_DISCONNECT                   = 0X1C, /**< Wifi disconnect */
    IF_CMD_ID_WIFI_CONNECT_PROFILE              = 0X1D, /**< Wifi connect profile */
    IF_CMD_ID_PORT_FILTER                       = 0x1E, /**< Add/Remove port number for filter */
    
    /* Illegal function ID */
    IF_CMD_ID_UNKNOWN                           = 0xFF /**< Unknown command ID */
} if_cmd_id_t;

// ------------------------------
// Status Return Enumeration
// ------------------------------
/**
 * @enum if_command_ret_t
 * @brief Enumerates return status codes for SI917 serial API commands.
 *
 * The status indicates the success or type of failure.
 */
typedef enum {
    IF_CMD_RET_OK,                      /**< Command executed successfully */
    IF_CMD_RET_INTERNAL_ERROR,          /**< Internal error occurred */
    IF_CMD_RET_TIMEOUT,                 /**< Command timed out */
    IF_CMD_RET_UNSUPPORTED,             /**< Command not supported */
    IF_CMD_RET_EVENT_NOT_ACTIVE,        /**< Event not active */
    IF_CMD_RET_PACKETS_STATE_ERROR,     /**< Packet state error */
    IF_CMD_RET_PACKETS_SEQ_NUM_ERROR,   /**< Packet sequence number error */
    IF_CMD_RET_PACKETS_CHECKSUM_ERROR,  /**< Packet checksum error */
    IF_COMMAND_RET_INVALID_PARAM,       /**< Invalid parameter*/
} if_command_ret_t;

//******************************************************************************
//                           FUNCTION PROTOTYPES
//******************************************************************************

/**
 * @brief Initializes the SI917 serial interface and event system.
 *
 * This function sets up the serial communication event handling system:
 * - Initializes the serial process.
 * - Creates threads for serial event monitoring and timeout callback
 *   handling.
 *
 * @return if_command_ret_t IF_CMD_RET_OK on success, or
 *         IF_CMD_RET_INTERNAL_ERROR on error.
 *
 * @note Critical for serial communication; ensure proper error handling.
 */
if_command_ret_t if_generic_command_init(void);

/**
 * @brief Deinitialize the generic command interface.
 *
 * Unregisters events and deinitializes the CLI interface.
 *
 * @return if_command_ret_t IF_CMD_RET_OK on success, or
 *         IF_CMD_RET_INTERNAL_ERROR on failure.
 *
 * @note This function should be called before exiting the application to
 *       ensure proper cleanup of resources.
 */
if_command_ret_t if_generic_command_deinit(void);

/**
 * @brief Send a synchronous command and wait for its response.
 *
 * Sends a command frame over the serial interface and polls for a
 * corresponding response. The function locks the sysfs resource during
 * communication.
 *
 * @param[in]  cmd          Serial command value.
 * @param[in]  param_buf    Pointer to the parameter buffer.
 * @param[in]  param_len    Length in bytes of the parameter buffer.
 * @param[out] response_buf Buffer to store the received response.
 * @param[out] response_len Pointer to receive the length of the
 *                          response.
 * @return if_command_ret_t IF_CMD_RET_OK on success, or
 *         IF_CMD_RET_INTERNAL_ERROR on failure.
 *
 * @warning Ensure that response_buf has sufficient memory allocated.
 */
if_command_ret_t if_send_sync_command(unsigned char cmd,
                                      const unsigned char *param_buf,
                                      unsigned char param_len,
                                      unsigned char *response_buf,
                                      unsigned char *response_len);

/**
 * @brief Send an asynchronous command with callback support.
 *
 * Sends a command asynchronously and registers a callback to receive the
 * response. Manages timer configurations and unregisters the callback on
 * failure.
 *
 * @param[in]  cmd        Serial command value.
 * @param[in]  param_buf  Pointer to the parameter buffer.
 * @param[in]  param_len  Length in bytes of the parameter buffer.
 * @param[in]  callback   Callback for processing the response.
 * @param[in]  interval   Timeout interval.
 * @return if_command_ret_t IF_CMD_RET_OK on success, or
 *         IF_CMD_RET_INTERNAL_ERROR on failure.
 *
 * @warning Ensure the callback and parameter buffer are valid.
 */
if_command_ret_t if_send_async_command(unsigned char cmd,
                                       const unsigned char *param_buf,
                                       unsigned char param_len,
                                       if_async_cmd_callback_t callback,
                                       int interval);

/**
 * @brief Enable event notifications for a specific command.
 *
 * Sends an asynchronous command to enable event reporting and registers
 * a callback to process the event response.
 *
 * @param[in] cmd      Serial command value for event enablement.
 * @param[in] callback Callback function to process the event response.
 * @return if_command_ret_t IF_CMD_RET_OK on success, or
 *         IF_CMD_RET_INTERNAL_ERROR on failure.
 *
 * @warning Ensure that the callback provided is valid.
 */
if_command_ret_t if_enable_event(unsigned char cmd,
                                 if_async_cmd_callback_t callback);

/**
 * @brief Disable event notifications.
 *
 * Disables event notifications for a given command.
 *
 * @param cmd Serial API command.
 * @return if_command_ret_t Returns a status code indicating success or failure.
 */
if_command_ret_t if_disable_event(unsigned char cmd);

/**
 * @brief Registers events.
 *
 * Enables events related to operations.
 *
 * @return if_command_ret_t Status code.
 */
if_command_ret_t if_register_event(void);

/**
 * @brief Unregisters events.
 *
 * Disables events related to operations.
 *
 * @return if_command_ret_t Status code.
 */
if_command_ret_t if_unregister_event(void);

#endif // IF_SERIAL_API_INTERFACE_H

/** @} */ // end of generic_command_api_on_t31
/** @} */ // end of T31_Generic_Command_APIs
/** @} */ // end of Application_T31
/** @} */ // end of Linux_App
