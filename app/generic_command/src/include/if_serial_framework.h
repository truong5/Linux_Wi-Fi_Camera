/*******************************************************************************
 * @file if_serial_framework.h
 * @brief Header for Serial API framework.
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

#ifndef IF_SERIAL_API_FRAMEWORK
#define IF_SERIAL_API_FRAMEWORK

#include "if_ioctl_id.h"
#include "if_connection_handler.h"
#include "if_port_timer.h"
#include "if_serial_callback.h"

/**************************************************************************/ /**
* @addtogroup generic_command_api_on_t31 Generic Command API on T31
* @{
*/

//******************************************************************************
//                                 DEFINES
//******************************************************************************

/**
* @def TRUE
* @brief Boolean true.
*/
#define TRUE  1

/**
* @def FALSE
* @brief Boolean false.
*/
#define FALSE 0

// ====================================
// Defines: Communication Codes
// ====================================
#define SOF 0x01  /**< Start Of Frame */
#define ACK 0x06  /**< Acknowledge successful frame reception */
#define NAK 0x15  /**< Not Acknowledge successful frame reception - please retransmit */
#define CAN 0x18  /**< Frame received (from host) was dropped - waiting for ACK */

#define IF_INVALID_COM  0xFF /**< No data in sys_fs file */

#define IF_SOF_POS   0 /**< Start of Frame position */
#define IF_LEN_POS   1 /**< Length position in the frame */
#define IF_TYP_POS   2 /**< Type position in the frame */
#define IF_CMD_POS   3 /**< Command position in the frame */
#define IF_DATA_POS  4 /**< Data position in the frame */

// ====================================
// Defines: Frame Types
// ====================================
#define IF_FRAME_TYPE_REQUEST      0x00  /**< Request frame */
#define IF_FRAME_TYPE_RESPONSE     0x01  /**< Response frame */

// #define IF_MAX_SERIAL_RETRY        3     /**< Maximum serial retry count */
// #define IF_TIMEOUT_TIME            1600  /**< Timeout period in ms */
#define IF_MAX_SERIAL_RETRY        5     /**< Maximum serial retry count */
#define IF_TIMEOUT_TIME            2000  /**< Timeout period in ms */

#define IF_STATUS_RX_TIMEOUT       1        /**< Receive timeout status */
#define IF_STATUS_FRAME_SENT       2        /**< Frame sent status */
#define IF_STATUS_FRAME_ERROR      3       /**< Frame error status */
#define IF_STATUS_FRAME_RECEIVED   4    /**< Frame received status */

/**
* @def IF_SUPPORTS_COMMAND
* @brief Macro to check if a command is supported.
* @param cmd Command to check.
*/
#define IF_SUPPORTS_COMMAND(cmd) is_ifi_supports_command(cmd)

/**
* @def IF_RETRY_SEND_FRAME
* @brief Macro to determine number of retry send frame.
*/
#define IF_RETRY_SEND_FRAME       20
#define IF_RETRY_WAIT_REPONSE     3
//***************************************************************************/
//                          TYPEDEF ENUMERATIONS
//***************************************************************************/

// Linked list structure for RX frames
typedef struct list {
    void *data;
    struct list *next;
    unsigned char len;
} if_list_t;

//***************************************************************************/
//                          GLOBAL VARIABLES
//***************************************************************************/
extern unsigned char buffer[IF_GEN_COM_DATA_LEN_MAX];

//*****************************************************************************
//                           FUNCTION PROTOTYPES
//*****************************************************************************

/**
 * @brief Lock the mutex for thread-safe access to shared resources.
 *
 * This function locks the mutex to ensure that only one thread can access
 * the shared resources at a time, preventing
*/
void ifi_mutex_lock(void);

 /**
 * @brief Unlock the mutex to allow other threads access to shared resources.
 *
 * This function unlocks the mutex, allowing other threads to access
 * the shared resources.
*/
void ifi_mutex_unlock(void);

/**
 * @brief Checks if a given Serial API command is supported.
 *
 * Evaluates whether the provided command identifier is among the supported commands.
 *
 * @param cmd Command identifier to check.
 * @return bool Returns true if the command is supported, otherwise false.
 */
bool is_ifi_supports_command(unsigned char cmd);

/**
 * @brief Prints the contents of a buffer in hexadecimal format.
 *
 * Displays each byte of the provided buffer as hexadecimal numbers.
 *
 * @param buffer Pointer to the buffer.
 * @param length Number of bytes in the buffer.
 */
void ifi_print_buffer(const unsigned char *buffer, int length);

/**
 * @brief Polls for incoming Serial API messages.
 *
 * This function locks the RX queue, processes any queued frames, and then drains the RX buffer.
 *
 * @return unsigned char Returns a non-zero value if at least one frame was processed, zero otherwise.
 */
int ifi_serial_api_poll(void);

/**
 * @brief Initializes the Serial API framework.
 *
 * Sets up the transmission parameters and prepares the serial connection for communication.
 *
 * @return int Returns TRUE if initialization is successful; otherwise, returns FALSE.
 */
bool ifi_serial_api_init(void);

/**
 * @brief Retrieves the NCP version from the device.
 *
 * Sends a request to the SI917 chip to obtain the NCP version and copies the response
 * into the provided buffer.
 *
 * @param pbuf Pointer to a buffer where the version information will be stored.
 * @return if_command_ret_t Returns IF_CMD_RET_OK on success, or an error code on failure.
 */
if_command_ret_t ifi_ncp_version(unsigned char *pbuf);

/**
 * @brief Initializes the serial device.
 *
 * Opens the serial device and configures it for communication.
 *
 * @return int Returns the file descriptor of the device on success, or -1 on failure.
 */
int ifi_serial_init(void);

/**
 * @brief Resets the sysfs file descriptor.
 *
 * Closes and reopens the sysfs file descriptor to reset its state.
 */
void ifi_serial_reset_sysfs_fd(void);

/**
 * @brief Reads a single byte from the serial device.
 *
 * Obtains one byte from the serial input.
 *
 * @return int Returns the byte read as an integer, or -1 on failure.
 */
int ifi_serial_get_byte(void);

/**
 * @brief Sends a single byte to the serial device.
 *
 * Transmits the provided byte over the serial connection.
 *
 * @param c The byte to send.
 */
void ifi_serial_put_byte(unsigned char c);

/**
 * @brief Checks for available data on the serial device.
 *
 * Determines whether there is data waiting to be read from the serial interface.
 *
 * @return int Returns 1 if data is available; otherwise, returns 0.
 */
int ifi_serial_check(void);

/**
 * @brief Closes the serial device.
 *
 * Terminates the serial connection and releases associated resources.
 */
void ifi_serial_close(void);

/**
 * @brief Restarts the serial device.
 *
 * Closes and then reopens the serial device to reset its state.
 *
 * @return int Returns the file descriptor of the device on success, or -1 on failure.
 */
int if_serial_restart(void);

/**
 * @brief Reads data from the serial device into a buffer.
 *
 * Retrieves a specified number of bytes and stores them in the provided buffer.
 *
 * @param[out] data Pointer to the buffer where the data will be stored.
 * @param len Number of bytes to read.
 * @return int Returns the number of bytes read, or -1 on failure.
 */
int ifi_serial_get_buffer(unsigned char *data, int len);

/**
 * @brief Sends a buffer of data to the serial device.
 *
 * Transmits the specified data buffer over the serial connection.
 *
 * @param data Pointer to the data buffer.
 * @param len Number of bytes in the data buffer.
 */
void ifi_serial_put_buffer(const unsigned char *data, int len);

/**
 * @brief Sends a data frame via the Serial API.
 *
 * Transmits a frame to the SI917 chip and waits for an acknowledgement.
 *
 * @param cmd Serial API command identifier.
 * @param param_buf Pointer to the parameter buffer.
 * @param param_len Length of the parameter buffer.
 * @return if_connection_type_t Returns a response type indicating success or an error code.
 */
if_connection_type_t ifi_send_frame(unsigned char cmd, const unsigned char *param_buf, unsigned char param_len);

/**
 * @brief Waits for a response from the Serial API.
 *
 * Blocks until a frame is received or a timeout occurs.
 *
 * @return if_connection_type_t Returns the response type upon receiving a frame, or an error code.
 */
if_connection_type_t ifi_wait_response(void);

/**
 * @brief Queues a received frame for processing.
 *
 * Adds the most recently received frame to the RX queue for later handling.
 */
void ifi_queue_frame(void);

#endif /* IF_SERIAL_API_FRAMEWORK */

/** @} (end addtogroup generic_command_api_on_t31 Generic Command API on T31 */
