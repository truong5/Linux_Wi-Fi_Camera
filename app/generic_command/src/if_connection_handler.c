/*******************************************************************************
 * @file if_connection_handler.c
 * @brief Handles SI917 connection and framing for serial communication.
 *
 * This file handles connection and frame processing for the serial interface.
 * It provides services for transmitting frames, receiving data, and managing
 * timeouts as well as initialization and destruction.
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

#include <string.h>
#include <stdio.h>
#include "if_generic_command.h"
#include "if_connection_handler.h"
#include "if_serial_framework.h"
#include "if_port_timer.h"
#include "if_ioctl_id.h"

/**************************************************************************/ /**
* @addtogroup generic_command_api_on_t31 Generic Command API on T31
* @{
*/

//******************************************************************************
//                           GLOBAL VARIABLES
//******************************************************************************

/// @brief Serial buffer for incoming and outgoing frames.
unsigned char g_if_serial_buf[IF_SER_BUF_MAX];

/// @brief Length of the serial buffer, updated during frame reception.
unsigned char g_if_serial_buf_len;

//******************************************************************************
//                           LOCAL VARIABLES
//******************************************************************************

/// @brief Current state of the connection handler.
static if_state_connect_update_t s_ifi_con_state = 0;
/// @brief Serial checksum value for received frames.
static unsigned char s_checksum_rx;
/// @brief Timer for frame acknowledgment timeout.
static if_port_timer_t s_timeout_ack;
/// @brief Timer for frame reception timeout.
static if_port_timer_t s_timeout_rx;
/// @biref Serial RX active flag.
static int s_rx_active = FALSE;
/// @brief Flag indicating if an ACK or NAK is needed after sending a frame.
static char s_ack_nak_needed = FALSE;

//******************************************************************************
//                           FUNCTION
//******************************************************************************

/**
 * @brief Transmit a frame via the serial port.
 *
 * Prepares and transmits a frame consisting of:
 * - Start-of-frame (SOF)
 * - Length (LEN_FROM_SOF_TO_CMD(len))
 * - Frame type (Response or Request)
 * - Command byte
 * - Data payload
 * - XOR checksum computed over (len + 3) bytes starting from the length field.
 *
 * @param cmd  Command byte.
 * @param type Frame type (Response or Request).
 * @param pbuf Pointer to the data payload.
 * @param len  Length of the data payload.
 */
void ifi_connection_tx_frame(unsigned char cmd,
                             unsigned char type,
                             const unsigned char *pbuf,
                             unsigned char len)
{
    unsigned char tx_buffer[IF_SER_BUF_MAX];
    unsigned char *c; 
    unsigned char b_checksum;
    c = tx_buffer;

    *c++ = SOF;
    *c++ = LEN_FROM_SOF_TO_CMD(len);
    *c++ = type;
    *c++ = cmd;

    memcpy(c, pbuf, len);
    c += len;

    b_checksum = CHECKSUM_VALUE;
    for (unsigned char i = 0; i < len + 3; i++) {
        b_checksum ^= tx_buffer[i + 1];
    }
    *c++ = b_checksum;

    ifi_serial_put_buffer(tx_buffer,
        LEN_FROM_SOF_TO_CHECKSUM(len));
    s_ack_nak_needed = TRUE;  // Now we need an ACK...
    IF_PORT_TIMER_RESTART(s_timeout_ack);
}

/**
 * @brief Handle ACK/NAK/CAN responses when expecting acknowledgment.
 * @param c Current byte received.
 * @return Connection status.
 */
static if_connection_type_t ifi_handle_ack_nak_can(unsigned char c)
{
    if (s_ack_nak_needed) {
        if (c == ACK) {
            s_ack_nak_needed = FALSE;
            IF_GENERIC_COMMAND_LOG_PRINTF("ACK received.\n");
            return IF_CON_FRAME_SENT;
        } else if (c == NAK) {
            s_ack_nak_needed = FALSE;
            IF_GENERIC_COMMAND_LOG_PRINTF("NAK received.\n");
            return IF_CON_TX_ERR;
        } else if (c == CAN) {
            s_ack_nak_needed = FALSE;
            IF_GENERIC_COMMAND_LOG_PRINTF("CAN received.\n");
            return IF_CON_TX_WAIT;
        } else {
            IF_GENERIC_COMMAND_WRN_PRINTF("Bogus character received: 0x%02X\n", c);
        }
    } else {
        if (c == ACK || c == NAK || c == CAN) {
            ifi_serial_reset_sysfs_fd();
        }
    }
    return IF_CON_IDLE;
}

/**
 * @brief Handle SOF (Start of Frame) detection and ACK/NAK processing.
 * @param c Current byte received.
 * @return Connection status.
 */
static if_connection_type_t ifi_handle_sof_state(unsigned char c)
{
    if (c == SOF) {
        s_checksum_rx = CHECKSUM_VALUE;
        g_if_serial_buf_len = 0;
        s_rx_active = TRUE;
        s_ifi_con_state++;
        IF_PORT_TIMER_RESTART(s_timeout_rx);
        IF_GENERIC_COMMAND_LOG_PRINTF("SOF detected, starting frame reception.\n");
        return IF_CON_IDLE;
    }
    
    return ifi_handle_ack_nak_can(c);
}

/**
 * @brief Send appropriate acknowledgment based on checksum validation.
 * @param acknowledge Whether to acknowledge the frame.
 * @return Connection status.
 */
static if_connection_type_t ifi_send_acknowledgment(unsigned char acknowledge)
{
    if (acknowledge) {
        if (s_checksum_rx == 0) {
            ifi_serial_put_byte(ACK);
            IF_GENERIC_COMMAND_LOG_PRINTF("Frame received successfully. ACK sent.\n");
            return IF_CON_FRAME_RECEIVED;
        } else {
            ifi_serial_put_byte(NAK);
            IF_GENERIC_COMMAND_ERR_PRINTF("CRC ERROR: Checksum mismatch.\n");
            return IF_CON_FRAME_ERR;
        }
    } else {
        ifi_serial_put_byte(CAN);
        IF_GENERIC_COMMAND_LOG_PRINTF("Frame dropped. CAN sent.\n");
        return IF_CON_IDLE;
    }
}

/**
 * @brief Handle frame length validation and complete frame reception.
 * @param c Frame length byte.
 * @param acknowledge Whether to acknowledge the frame.
 * @return Connection status.
 */
static if_connection_type_t ifi_handle_frame_length(unsigned char c, unsigned char acknowledge)
{
    if ((c < IF_FRAME_LENGTH_MIN) || (c > IF_FRAME_LENGTH_MAX)) {
        s_ifi_con_state = IF_STATE_SOF_FIND;
        s_rx_active = FALSE;
        IF_GENERIC_COMMAND_WRN_PRINTF("Invalid frame length: %d. Restarting SOF hunt.\n", c);
        return IF_CON_IDLE;
    }
    
    // Set length in serial buffer and receive complete frame
    g_if_serial_buf[IF_SERIAL_BUF_POS_LEN] = c;
    g_if_serial_buf_len = c;
    ifi_serial_get_buffer(g_if_serial_buf + IF_SERIAL_BUF_POS_TYPE, g_if_serial_buf_len);
    
    // Calculate checksum
    s_checksum_rx = CHECKSUM_VALUE;
    for (int idx = 0; idx < g_if_serial_buf_len + 1; idx++) {
        s_checksum_rx ^= g_if_serial_buf[idx];
    }
    
    if_connection_type_t ret_val = ifi_send_acknowledgment(acknowledge);
    
    s_ifi_con_state = IF_STATE_SOF_FIND;
    s_rx_active = FALSE;
    return ret_val;
}

/**
 * @brief Check for timeout conditions.
 * @return Connection status if timeout occurred, IF_CON_IDLE otherwise.
 */
static if_connection_type_t ifi_check_timeouts(void)
{
    if (s_rx_active && IF_PORT_TIMER_EXPIRED(s_timeout_rx)) {
        s_ifi_con_state = IF_STATE_SOF_FIND;
        s_rx_active = FALSE;
        IF_GENERIC_COMMAND_WRN_PRINTF("RX timeout occurred.\n");
        return IF_CON_RX_TIMEOUT;
    }
    
    if (s_ack_nak_needed && IF_PORT_TIMER_EXPIRED(s_timeout_ack)) {
        s_ack_nak_needed = FALSE;
        IF_GENERIC_COMMAND_WRN_PRINTF("TX timeout occurred.\n");
        return IF_CON_TX_TIMEOUT;
    }
    
    return IF_CON_IDLE;
}

/**
 * @brief Update the connection state based on incoming serial data.
 *
 * This function processes incoming serial data, manages the connection state,
 * Reads serial data, updates the connection state, and handles frame
 * reception, acknowledgments, and timeout conditions.
 *
 * @param acknowledge Non-zero value to acknowledge received frames.
 * @return if_connection_type_t Current connection status.
 *
 * @note Resets the sysfs file offset if new data is available.
 */
if_connection_type_t ifi_connection_update(unsigned char acknowledge)
{
    unsigned char c = 0;
    if_connection_type_t ret_val = IF_CON_IDLE;

    if (ifi_serial_check()) {
        // Reset file offset.
        ifi_serial_reset_sysfs_fd();

        do {
            c = (unsigned char)ifi_serial_get_byte();
            IF_PRINT_DEBUG("ifi_serial_get_byte: %d\n", c);

            switch (s_ifi_con_state) {
                case IF_STATE_SOF_FIND:
                    ret_val = ifi_handle_sof_state(c);
                    break;

                case IF_STATE_GET_LEN:
                    ret_val = ifi_handle_frame_length(c, acknowledge);
                    break;

                default:
                    s_ifi_con_state = IF_STATE_SOF_FIND;
                    s_rx_active = FALSE;
                    IF_GENERIC_COMMAND_WRN_PRINTF("Unexpected state. Restarting SOF hunt.\n");
                    break;
            }
        } while ((ret_val == IF_CON_IDLE) && (c != IF_INVALID_COM));
    }

    if (c == IF_INVALID_COM) {
        ret_val = IF_CON_FRAME_RECEIVED;
        g_if_serial_buf[IF_SERIAL_BUF_POS_TYPE] = IF_INVALID_COM;
    }

    // Check for timeouts only if no other status was set
    if (ret_val == IF_CON_IDLE) {
        ret_val = ifi_check_timeouts();
    }

    return ret_val;
}

/**
 * @brief Initialize the SI917 connection.
 *
 * Sets up timers and initializes the serial interface.
 *
 * @return int 0 on success, non-zero if initialization fails.
 */
int ifi_connection_init(void)
{
    int rc = 0;
    g_if_serial_buf_len = 0;
    s_ifi_con_state = IF_STATE_SOF_FIND;

    IF_PORT_TIMER_INIT(s_timeout_ack,
                       IF_RX_ACK_TIMEOUT_DEFAULT * 10);
    IF_PORT_TIMER_INIT(s_timeout_rx,
                       IF_RX_BYTE_TIMEOUT_DEFAULT * 10);
    rc = ifi_serial_init();
    if (rc) {
        /* Send ACK in case the target expects one. */
        ifi_serial_put_byte(ACK);
    }
    return rc;
}

/**
 * @brief Destroy the SI917 connection.
 *
 * Closes the serial interface and frees allocated resources.
 *
 * @note No further serial communication should occur after this call.
 */
void ifi_connection_destroy(void)
{
    ifi_serial_close();
}

/**
 * @brief Convert connection type to its string representation.
 *
 * Converts an enumeration defining the connection state into a human-readable
 * string.
 *
 * @param type Connection type enumeration value.
 * @return const char* String representation of the connection type, or NULL if
 *         unknown.
 */
const char* ifi_connection_type_to_str(if_connection_type_t type)
{
    switch (type) {
        case IF_CON_IDLE:
            return "IF_CON_IDLE";
        case IF_CON_FRAME_RECEIVED:
            return "IF_CON_FRAME_RECEIVED";
        case IF_CON_FRAME_SENT:
            return "IF_CON_FRAME_SENT";
        case IF_CON_FRAME_ERR:
            return "IF_CON_FRAME_ERR";
        case IF_CON_RX_TIMEOUT:
            return "IF_CON_RX_TIMEOUT";
        case IF_CON_TX_TIMEOUT:
            return "IF_CON_TX_TIMEOUT";
        case IF_CON_TX_ERR:
            return "IF_CON_TX_ERR";
        case IF_CON_TX_WAIT:
            return "IF_CON_TX_WAIT";
        default:
            return NULL;
    }
}

/** @} (end addtogroup generic_command_api_on_t31 Generic Command API on T31 */
