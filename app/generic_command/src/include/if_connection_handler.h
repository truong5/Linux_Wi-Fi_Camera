/*******************************************************************************
 * @file if_connection_handler.h
 * @brief Handles connection protocols for SI917.
 *
 * Detailed description and licensing information is provided above.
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

#ifndef IF_CONNECTION_HANDLER_H
#define IF_CONNECTION_HANDLER_H

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdbool.h>
#include <pthread.h>

/**************************************************************************/ /**
* @addtogroup generic_command_api_on_t31 Generic Command API on T31
* @{
*/

//******************************************************************************
//                                 DEFINES
//******************************************************************************

/// @brief Maximum response status codes in the serial buffer.
#define IF_SER_BUF_RESPONSE_STATUS_MAX      0x04

/// @brief Maximum size of the serial buffer.
#define IF_SER_BUF_MAX                      0xFF

/// @brief Minimum size of the serial buffer for a frame.
#define IF_FRAME_LENGTH_MIN        3

/// @brief Maximum size of the serial buffer for a frame.
#define IF_FRAME_LENGTH_MAX        (IF_SER_BUF_MAX - IF_SOF_LEN -            \
                                    IF_CHECKSUM_LEN)

/// @brief Start-of-frame (SOF) length.
#define IF_SOF_LEN           1

/// @brief Header length, includes length, type, and command.
#define IF_HEADER_LEN        3

/// @brief Checksum length.
#define IF_CHECKSUM_LEN      1

/// @brief Maximum data length in a frame.
#define IF_FRAME_DATA_LEN_MAX       (IF_SER_BUF_MAX - IF_SOF_LEN -         \
                                     IF_HEADER_LEN - IF_CHECKSUM_LEN)

/// @brief RX ACK timeout in milliseconds.
#define IF_RX_ACK_TIMEOUT_DEFAULT  250

/// @brief RX response timeout in milliseconds.
#define IF_RX_BYTE_TIMEOUT_DEFAULT 250

/// @brief Checksum value initialization.
#define CHECKSUM_VALUE             0xFF

/// @brief Compute length from SOF to CMD.
#define LEN_FROM_SOF_TO_CMD(len)        (len + 3)

/// @brief Compute length from SOF to checksum.
#define LEN_FROM_SOF_TO_CHECKSUM(len)   (len + 5)

/// @brief Position of length in the serial buffer.
#define IF_SERIAL_BUF_POS_LEN           0

/// @brief Position of type in the serial buffer.
#define IF_SERIAL_BUF_POS_TYPE          1

/// @brief Position of cmd in the serial buffer.
#define IF_SERIAL_BUF_POS_CMD           2

/// @brief Position of data in the serial buffer.
#define IF_SERIAL_BUF_POS_DATA          3

//******************************************************************************
//                          TYPEDEF ENUMERATIONS
//******************************************************************************

/**
 * @enum if_state_connect_update_t
 * @brief States for connection update.
 */
typedef enum
{
    IF_STATE_SOF_FIND       = 0,   /**< Start of frame search */
    IF_STATE_GET_LEN        = 1,   /**< Get length of the frame */
    IF_STATE_GET_TYPE       = 2,   /**< Get frame type */
    IF_STATE_GET_CMD        = 3,   /**< Get command */
    IF_STATE_GET_DATA       = 4,   /**< Get data */
    IF_STATE_GET_CHECKSUM   = 5/**< Get checksum */
} if_state_connect_update_t;

/**
 * @enum if_connection_type_t
 * @brief Return types for connection update.
 */
typedef enum {
    IF_CON_IDLE,           /**< No special event */
    IF_CON_FRAME_RECEIVED, /**< Valid frame received */
    IF_CON_FRAME_SENT,     /**< Frame was ACKed */
    IF_CON_FRAME_ERR,      /**< Frame checksum error */
    IF_CON_RX_TIMEOUT,     /**< Receive timeout occurred */
    IF_CON_TX_TIMEOUT,     /**< Transmit timeout occurred */
    IF_CON_TX_ERR,         /**< NAK received after sending */
    IF_CON_TX_WAIT         /**< CAN received while sending */
} if_connection_type_t;

//******************************************************************************
//                          GLOBAL VARIABLES
//******************************************************************************

/// @brief Serial buffer for incoming and outgoing frames.
extern unsigned char g_if_serial_buf[IF_SER_BUF_MAX];

/// @brief Length of the serial buffer, updated during frame reception.
extern unsigned char g_if_serial_buf_len;

//******************************************************************************
//                           FUNCTION PROTOTYPES
//******************************************************************************

/**
 * @brief Transmit a frame via serial port.
 *
 * Prepares and sends a serial frame consisting of:
 *  - Start-of-frame (SOF) byte,
 *  - Length field (computed as Len+3),
 *  - Frame type (Response or Request),
 *  - Command byte,
 *  - Data payload,
 *  - XOR checksum generated over transmitted bytes.
 *
 * @param cmd  Command byte.
 * @param type Frame type (Response or Request).
 * @param pbuf Pointer to the data payload buffer.
 * @param len  Data payload length.
 */
void ifi_connection_tx_frame(
    unsigned char cmd,
    unsigned char type,
    const unsigned char *pbuf,
    unsigned char len
);

/**
 * @brief Update the connection state by receiving incoming data.
 *
 * Processes incoming serial data to update the connection state,
 * manage frame reception, acknowledgements, and handle timeouts.
 *
 * @param acknowledge Non-zero enables acknowledgement sending.
 * @return if_connection_type_t Updated connection status.
 */
if_connection_type_t ifi_connection_update(unsigned char acknowledge);

/**
 * @brief Initialize the SI917 connection.
 *
 * Configures timers and initializes the serial interface required for
 * communication with the SI917 device.
 *
 * @return int Returns 0 on success, non-zero on failure.
 */
int ifi_connection_init(void);

/**
 * @brief Destroy the SI917 connection.
 *
 * Closes the serial connection and releases all associated resources.
 */
void ifi_connection_destroy(void);

/**
 * @brief Convert connection type to a string.
 *
 * Converts the given connection status code to a human-readable string.
 *
 * @param type Connection type enumeration value.
 * @return const char* Pointer to a descriptive string,
 * or NULL if type is unknown.
 */
const char* ifi_connection_type_to_str(if_connection_type_t type);

#endif /* IF_CONNECTION_HANDLER_H */

/** @} (end addtogroup generic_command_api_on_t31 Generic Command API on T31 */
