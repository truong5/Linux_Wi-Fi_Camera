/*******************************************************************************
 * @file if_serial_api_framework.c
 * @brief Implementation of the Serial API framework for the SI917 device.
 *
 * This file provides functions to initialize the serial API, send frames,
 * receive responses, and manage RX queues.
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <arpa/inet.h>
#include <pthread.h>
#include "if_generic_command.h"
#include "if_serial_framework.h"

/**************************************************************************/ /**
* @addtogroup generic_command_api_on_t31 Generic Command API on T31
* @{
*/

//******************************************************************************
//                           LOCAL VARIABLES
//******************************************************************************

/// @brief Mutex for thread-safe access to sysfs resources.
static pthread_mutex_t s_ifi_sysfs_lock_mutex;

/// @brief Head of the RX queue linked list for incoming frames.
static if_list_t* s_ifi_rx_queue = NULL;

//******************************************************************************
//                           FUNCTION PROTOTYPES
//******************************************************************************

static void ifi_dispatch(const unsigned char *pdata, int len);
static int ifi_rx_queue_len(void);
static void ifi_drain_rx(void);

//******************************************************************************
//                           FUNCTION
//******************************************************************************

/**
 * @brief Lock the mutex for thread-safe access to shared resources.
 */
void ifi_mutex_lock(void)
{
    pthread_mutex_lock(&s_ifi_sysfs_lock_mutex);
}

/**
 * @brief Unlock the mutex to allow other threads access to shared resources.
 */
void ifi_mutex_unlock(void)
{
    pthread_mutex_unlock(&s_ifi_sysfs_lock_mutex);
}

/**
 * @brief Check if a command is in the basic NCP command range.
 * @param cmd Command identifier.
 * @return bool TRUE if it's a basic NCP command, FALSE otherwise.
 */
static bool ifi_is_basic_ncp_command(unsigned char cmd)
{
    switch (cmd) {
        case IF_CMD_ID_INIT_NCP:
        case IF_CMD_ID_917_GET_WIFI_STATUS:
        case IF_CMD_ID_917_REG_NET_ST_EVT:
            return TRUE;
        default:
            return FALSE;
    }
}

/**
 * @brief Check if a command is in the WiFi command range.
 * @param cmd Command identifier.
 * @return bool TRUE if it's a WiFi command, FALSE otherwise.
 */
static bool ifi_is_wifi_command(unsigned char cmd)
{
    switch (cmd) {
        case IF_CMD_ID_GET_WIFI_INFO:
        case IF_CMD_ID_REG_WIFI_CB_EVT:
        case IF_CMD_ID_SET_WIFI_SCAN_EVT:
        case IF_CMD_ID_REG_NET_CONN_EVT:
        case IF_CMD_ID_REG_NET_IP_EVT:
        case IF_CMD_ID_WIFI_CONNECT:
        case IF_CMD_ID_WIFI_DISCONNECT:
        case IF_CMD_ID_WIFI_CONNECT_PROFILE:
            return TRUE;
        default:
            return FALSE;
    }
}

/**
 * @brief Check if a command is in the network command range.
 * @param cmd Command identifier.
 * @return bool TRUE if it's a network command, FALSE otherwise.
 */
static bool ifi_is_network_command(unsigned char cmd)
{
    switch (cmd) {
        case IF_CMD_ID_PORT_FILTER:
            return TRUE;
        default:
            return FALSE;
    }
}

/**
 * @brief Check if a Serial API command is supported.
 *
 * @param cmd Command identifier.
 * @return bool TRUE if supported, otherwise FALSE.
 */
bool is_ifi_supports_command(unsigned char cmd)
{
    // Check command groups
    if (ifi_is_basic_ncp_command(cmd)) {
        return TRUE;
    }
    
    if (ifi_is_wifi_command(cmd)) {
        return TRUE;
    }
    
    if (ifi_is_network_command(cmd)) {
        return TRUE;
    }
    
    return FALSE;
}

/**
 * @brief Initialize the Serial API framework.
 *
 * Sets up the serial connection and initializes the API by opening the mutex,
 * establishing connection, and sending the initialization frame.
 *
 * @return bool TRUE if initialization is successful, otherwise FALSE.
 */
bool ifi_serial_api_init(void)
{
    pthread_mutexattr_t if_sysfs_lock_mutex_attr;
    pthread_mutexattr_init(&if_sysfs_lock_mutex_attr);
    pthread_mutexattr_settype(&if_sysfs_lock_mutex_attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&s_ifi_sysfs_lock_mutex, &if_sysfs_lock_mutex_attr);

    if (!ifi_connection_init()) return FALSE;

    IF_PRINT_DEBUG("ifi_connection_init successful\n");
    if (ifi_send_frame(IF_CMD_ID_INIT_NCP, 0, 0) != IF_CON_FRAME_SENT) {
        IF_GENERIC_COMMAND_ERR_PRINTF("if_send_sync_command(IF_CMD_ID_INIT_NCP,...) failed in ifi_serial_api_init()\n");
        ASSERT(0);
        return FALSE;
    }
    IF_GENERIC_COMMAND_LOG_PRINTF("ifi_serial_api_init successful\n");
    return TRUE;
}

/**
 * @brief Wait for a serial API response.
 *
 * Polls for a response until one is received or a timeout occurs.
 *
 * @return if_connection_type_t Response type, or timeout/error code.
 */
if_connection_type_t ifi_wait_response(void)
{
    if_connection_type_t ret = IF_CON_IDLE;
    if_port_timer_t timer;
    bool should_continue = true;
    
    IF_PORT_TIMER_INIT(timer, IF_TIMEOUT_TIME);

    while (should_continue) {
        ret = ifi_connection_update(TRUE);
        if (ret != IF_CON_IDLE) {
            should_continue = false;
        } else if (IF_PORT_TIMER_EXPIRED(timer)) {
            IF_GENERIC_COMMAND_ERR_PRINTF("ifi_wait_response Timeout\n");
            ret = IF_CON_RX_TIMEOUT;
            should_continue = false;
        }
    }

    return ret;
}

/**
 * @brief Send a data frame over the Serial API.
 *
 * Transmits a command frame and waits for an acknowledgement by polling for a response.
 *
 * @param[in]  cmd        Serial API command identifier.
 * @param[in]  param_buf  Pointer to the parameter buffer.
 * @param[in]  param_len  Length of the parameter buffer.
 * @return if_connection_type_t Response type indicating success or error.
 */
if_connection_type_t ifi_send_frame(unsigned char cmd,
                                    const unsigned char *param_buf,
                                    unsigned char param_len)
{
    if_connection_type_t ret;
    if_port_timer_t timer;

    if (!IF_SUPPORTS_COMMAND(cmd)) {
        IF_GENERIC_COMMAND_ERR_PRINTF("Command: 0x%X is not supported by this SerialAPI\n", (unsigned)cmd);
        ASSERT(0);
    } else {
        IF_PRINT_DEBUG("Command: 0x%X is supported by this SerialAPI\n", (unsigned)cmd);
    }

    /* Drain any incoming frames */
    pthread_mutex_lock(&s_ifi_sysfs_lock_mutex);
    ifi_drain_rx();

    // Send the command frame
    ifi_connection_tx_frame(cmd, IF_FRAME_TYPE_REQUEST, param_buf, param_len);
    
    int attempt = 0;
    int failed_attempts = 0;
    
    while (attempt < IF_RETRY_SEND_FRAME) {
        ret = ifi_wait_response();
        switch (ret) {
            case IF_CON_FRAME_SENT:
            {
                pthread_mutex_unlock(&s_ifi_sysfs_lock_mutex);
                goto IFI_SEND_FRAME_DONE;
            }

            case IF_CON_FRAME_RECEIVED:
            {
                // Do not count queued frame as failed attempt.
                if (g_if_serial_buf[1] == IF_FRAME_TYPE_REQUEST) {
                    ifi_queue_frame();
                }
                continue;
            }

            case IF_CON_TX_WAIT:
                break;

            default:
                break;
        }

        // If we reach here, it means we need to retry sending the frame
        IF_PORT_TIMER_INIT(timer, 10 + failed_attempts * 100);
        while (!IF_PORT_TIMER_EXPIRED(timer)) {
            ifi_drain_rx();
        }
        ifi_connection_tx_frame(cmd, IF_FRAME_TYPE_REQUEST, param_buf, param_len);
        
        failed_attempts++;
        attempt++;
    }

    if (ret != IF_CON_FRAME_SENT) {
        IF_GENERIC_COMMAND_ERR_PRINTF("Unable to send frame!!!!!!\n");
    }

    pthread_mutex_unlock(&s_ifi_sysfs_lock_mutex);

IFI_SEND_FRAME_DONE:
    return ret;
}

/**
 * @brief Dispatch received data for further processing.
 *
 * Processes the received frame by dispatching it to the associated callback and
 * unregisters the callback.
 *
 * @param[in] pdata Pointer to received data.
 * @param[in] len   Length of received data.
 */
static void ifi_dispatch(const unsigned char *pdata, int len)
{
    unsigned char cmd_id = IF_POS_SER_FRAME_CMD(pdata);
    ifi_execute_callback(cmd_id, IF_POS_SER_FRAME_DATA(pdata), IF_SER_LENGTH_DATA(len));
    ifi_unregister_callback(cmd_id);
}

/**
 * @brief Get the number of queued received frames.
 *
 * @return int The number of frames in the RX queue.
 */
static int ifi_rx_queue_len(void)
{
    if_list_t *q = s_ifi_rx_queue;
    int len = 0;
    while (q) {
        q = q->next;
        len++;
    }
    return len;
}

/**
 * @brief Queue a received frame for later processing.
 *
 * Allocates a new node for the received frame and appends it to the RX queue.
 */
void ifi_queue_frame(void)
{
    if_list_t *l;
    if_list_t *q;
    if (ifi_rx_queue_len() >= IF_MAX_RXQUEUE_LEN) {
        IF_GENERIC_COMMAND_WRN_PRINTF("s_ifi_rx_queue is Full !!!\r\n");
        return;
    }
    l = (if_list_t*)malloc(sizeof(if_list_t));
    l->data = malloc(sizeof(g_if_serial_buf));
    l->next = 0;
    l->len = g_if_serial_buf_len;
    memcpy(l->data, g_if_serial_buf, g_if_serial_buf_len);
    if (s_ifi_rx_queue) {
        for (q = s_ifi_rx_queue; q->next; q = q->next);
        q->next = l;
    } else {
        s_ifi_rx_queue = l;
    }
}

/**
 * @brief Drain the Serial API RX buffer.
 *
 * Continuously calls the connection update function to process and queue 
 * any pending frames.
 */
static void ifi_drain_rx(void)
{
    while (1) {
        int ret = ifi_connection_update(TRUE);
        if (ret == IF_CON_FRAME_RECEIVED) {
            if (g_if_serial_buf[1] == IF_FRAME_TYPE_REQUEST) {
                ifi_queue_frame();
            }
        } else {
            break;
        }
    }
}

/**
 * @brief Poll and process incoming Serial API messages.
 *
 * Retrieves a frame from the RX queue if available, dispatches it, and drains
 * any additional frames.
 *
 * @return int Non-zero if a frame was processed, or zero otherwise.
 */
int ifi_serial_api_poll(void)
{
    if_list_t *l;
    pthread_mutex_lock(&s_ifi_sysfs_lock_mutex);
    if (s_ifi_rx_queue) {
        l = s_ifi_rx_queue;
        s_ifi_rx_queue = s_ifi_rx_queue->next;
        memcpy(g_if_serial_buf, l->data, l->len);
        ifi_dispatch(l->data, l->len);
        free(l->data);
        free(l);
    }
    ifi_drain_rx();
    pthread_mutex_unlock(&s_ifi_sysfs_lock_mutex);
    return s_ifi_rx_queue > 0;
}

/** @} (end addtogroup generic_command_api_on_t31 Generic Command API on T31 */

