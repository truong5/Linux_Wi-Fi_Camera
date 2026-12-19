/*******************************************************************************
 * @file if_serial_api_interface.c
 * @brief Serial API interface for SI917 device.
 *
 * This file provides the API for serial interfacing, event
 * monitoring, and command handling for the SI917 device.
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

#include "if_generic_command.h"
#include "if_serial_framework.h"
#include <time.h>

/**************************************************************************/ /**
* @addtogroup generic_command_api_on_t31 Generic Command API on T31
* @{
*/

//******************************************************************************
//                           FUNCTION PROTOTYPES
//******************************************************************************

/// @brief Thread function for monitoring serial events.
void* ifi_event_thread(void* arg);
/// @brief Thread function for checking command timeouts.
void* ifi_check_timeout_callback_handler(void* arg);
/// @brief Initializes the SI917 serial process.
static if_command_ret_t ifi_serial_process_serial_init(void);

//******************************************************************************
//                           FUNCTION
//******************************************************************************

/**
 * @brief Event thread function for monitoring serial events using polling.
 *
 * Continuously polls for serial API events, sleeping 100 ms between polls.
 * Closes the event file descriptor upon exit.
 *
 * @param arg Unused thread argument.
 * @return Always returns NULL.
 */
void* ifi_event_thread(void* arg) // NOSONAR(c:S995) pthread_create requires this signature
{
    (void)arg; // Unused parameter
    struct timespec sleep_time;
    sleep_time.tv_sec = 0;
    sleep_time.tv_nsec = 100000000; // 100 ms in nanoseconds
    
    while (1) {
        ifi_serial_api_poll();
        nanosleep(&sleep_time, NULL); // 100 ms sleep
    }
    return NULL;
}

/**
 * @brief Initialize the SI917 serial process.
 *
 * Initializes the serial API interface and verifies connection by
 * obtaining the NCP version.
 *
 * @return if_command_ret_t IF_CMD_RET_OK on success, or
 *         EXIT_FAILURE on error.
 */
static if_command_ret_t ifi_serial_process_serial_init(void)
{
    bool serial_ok   = FALSE;  /**< Flag for serial API init success. */

    IF_GENERIC_COMMAND_LOG_PRINTF("Serial Process init\n");

    serial_ok = ifi_serial_api_init();
    if (!serial_ok) {
        IF_GENERIC_COMMAND_ERR_PRINTF(
          "Error opening serial API with NCP\n");
        return EXIT_FAILURE;
    }
    return IF_CMD_RET_OK;
}

/**
 * @brief Thread function for handling command timeout callbacks.
 *
 * Periodically checks for command timeouts and outputs debug
 * information when enabled.
 *
 * @param arg Unused thread argument.
 * @return Always returns NULL.
 */
void* ifi_check_timeout_callback_handler(void* arg) // NOSONAR(c:S995) pthread_create requires this signature
{
    (void)arg; // Unused parameter
    while (1) {
        ifi_check_timeout_callback();
        sleep(1);
    }
    return NULL;
}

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
if_command_ret_t if_generic_command_init(void)
{
    pthread_t si917_event_thread_id;
    pthread_t si917_timeout_callback_id;

    // Initialize the serial process.
    ifi_serial_process_serial_init();

    // Create event monitoring threwlp0s20f3ad.
    if (pthread_create(&si917_event_thread_id, NULL, ifi_event_thread,
                       NULL) != 0) {
        perror("Failed to create thread for event monitoring.");
        return IF_CMD_RET_INTERNAL_ERROR;
    }

    // Create thread for timeout callback handling.
    if (pthread_create(&si917_timeout_callback_id, NULL,
                       ifi_check_timeout_callback_handler, NULL) != 0) {
        perror("Failed to create thread for event monitoring.");
        return IF_CMD_RET_INTERNAL_ERROR;
    }

    IF_GENERIC_COMMAND_LOG_PRINTF(
      "Thread created for event monitoring.\n");

    // ...existing code (e.g., pthread_join is commented out)...
    return IF_CMD_RET_OK;
}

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
if_command_ret_t if_generic_command_deinit(void)
{
    if_unregister_event(); // Unregister events.
    ifi_serial_close(); // Close the serial interface.
    return IF_CMD_RET_OK;
}

/**
 * @brief Process a received frame and check if it matches the expected command.
 * @param cmd Expected command value.
 * @param response_buf Buffer to store the response (can be NULL).
 * @param response_len Pointer to store response length (can be NULL).
 * @return true if frame matches expected command, false otherwise.
 */
static bool ifi_process_received_frame(unsigned char cmd,
                                      unsigned char *response_buf,
                                      unsigned char *response_len)
{
    // Check if the frame is a queued request.
    if (g_if_serial_buf[IF_SERIAL_BUF_POS_TYPE] == IF_FRAME_TYPE_REQUEST) {
        ifi_queue_frame();
        return false;
    }
    
    // Check if frame matches expected command
    if (g_if_serial_buf[IF_SERIAL_BUF_POS_CMD] != cmd) {
        return false;
    }
    
    // Copy response data if buffers are provided
    if (response_buf) {
        memcpy(response_buf, g_if_serial_buf,
               IF_POS_SER_FRAME_LEN(g_if_serial_buf));
        if (response_len) {
            *response_len = IF_POS_SER_FRAME_LEN(g_if_serial_buf);
        }
    }
    
    return true;
}

/**
 * @brief Wait for response with retry mechanism.
 * @param cmd Expected command value.
 * @param response_buf Buffer to store the response (can be NULL).
 * @param response_len Pointer to store response length (can be NULL).
 * @return IF_CMD_RET_OK if successful, IF_CMD_RET_INTERNAL_ERROR otherwise.
 */
static if_command_ret_t ifi_wait_for_response_with_retry(unsigned char cmd,
                                                        unsigned char *response_buf,
                                                        unsigned char *response_len)
{
    if_connection_type_t ret = IF_CON_IDLE;

    for (unsigned char idx = 0; idx < IF_RETRY_WAIT_REPONSE; idx++) {
        ret = ifi_wait_response();
        if (ret != IF_CON_FRAME_RECEIVED) {
            continue;
        }
        
        if (ifi_process_received_frame(cmd, response_buf, response_len)) {
            return IF_CMD_RET_OK;
        }
    }
    
    return IF_CMD_RET_INTERNAL_ERROR;
}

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
                                      unsigned char *response_len)
{
    if_connection_type_t ret = IF_CON_IDLE;
    if_command_ret_t result = IF_CMD_RET_INTERNAL_ERROR;

    ifi_mutex_lock();
    
    ret = ifi_send_frame(cmd, param_buf, param_len);
    if (ret == IF_CON_FRAME_SENT) {
        result = ifi_wait_for_response_with_retry(cmd, response_buf, response_len);
    }
    
    ifi_mutex_unlock();
    
    if (result != IF_CMD_RET_OK) {
        IF_GENERIC_COMMAND_ERR_PRINTF(
          "if_send_sync_command() returning failure for cmd: 0x%X\n", cmd);
    }
    
    return result;
}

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
                                       int interval)
{
    if_command_ret_t ret = IF_CMD_RET_OK;
    const if_port_timer_t *ptimer = NULL;
    unsigned char res_buf[IF_SER_BUF_RESPONSE_STATUS_MAX];
    unsigned char res_len   = 0;

    if (interval == IF_WAIT_CALLBACK_FOREVER) {
        ptimer = NULL;
    } else {
        if_port_timer_t timer_timeout;
        IF_PORT_TIMER_INIT(timer_timeout, interval);
        ptimer = &timer_timeout;
    }
    ret = ifi_register_callback(cmd, callback, ptimer);
    if (ret != IF_CMD_RET_OK) {
        IF_GENERIC_COMMAND_ERR_PRINTF(
          "Failed to register callback for cmd: 0x%X\n", cmd);
        return ret;
    }
    
    ret = if_send_sync_command(cmd, param_buf, param_len, res_buf, &res_len);
    if (ret == IF_CMD_RET_OK) {
        ret = (*IF_POS_SER_FRAME_DATA(res_buf));
    }

    if (ret == IF_CMD_RET_OK) {
        IF_PRINT_DEBUG("if_send_async_command get response successful\n");
        return ret;
    }
    if (ptimer == NULL) {
        if_port_timer_t timer_timeout;
        IF_PORT_TIMER_INIT(timer_timeout, 0);
        ptimer = &timer_timeout;
        ifi_update_callback_and_timeout(cmd, NULL, ptimer);
    }
    ifi_unregister_callback(cmd);
    IF_GENERIC_COMMAND_ERR_PRINTF(
      "if_send_async_command() returning failure for cmd: 0x%X\n", cmd);

    return ret;
}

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
                                 if_async_cmd_callback_t callback)
{
    if_command_ret_t ret = IF_CMD_RET_OK;
    unsigned char enables_event = TRUE;

    ret = if_send_async_command(cmd, &enables_event,
                                sizeof(enables_event),
                                callback,
                                IF_WAIT_CALLBACK_FOREVER);
    if (ret == IF_CMD_RET_OK) {
        IF_PRINT_DEBUG("if_enable_event get response successful\n");
        return ret;
    }
    IF_GENERIC_COMMAND_ERR_PRINTF(
      "if_enable_event() returning failure for cmd: 0x%X\n", cmd);
    return ret;
}

/**
 * @brief Disable event notifications for a specific command.
 *
 * Sends a command to disable event reporting and cleans up any registered
 * callbacks.
 *
 * @param[in] cmd Serial command value for disabling event.
 * @return if_command_ret_t Returns IF_CMD_RET_OK on success, or the error
 *         code on failure.
 */
if_command_ret_t if_disable_event(unsigned char cmd)
{
    if_command_ret_t ret = IF_CMD_RET_OK;
    unsigned char enables_event = FALSE;
    unsigned char res_buf[IF_SER_BUF_RESPONSE_STATUS_MAX];
    unsigned char res_len   = 0;

    if_port_timer_t timer_timeout;
    IF_PORT_TIMER_INIT(timer_timeout, 0);
    ifi_update_callback_and_timeout(cmd, NULL, &timer_timeout);
    ifi_unregister_callback(cmd);

    ret = if_send_sync_command(cmd,
                               &enables_event,
                               sizeof(enables_event),
                               res_buf,
                               &res_len);
    if (ret == IF_CMD_RET_OK) {
        IF_PRINT_DEBUG("if_disable_event get response successful\n");
        return (*IF_POS_SER_FRAME_DATA(res_buf));
    }
    IF_GENERIC_COMMAND_ERR_PRINTF(
      "if_disable_event() returning failure for cmd: 0x%X\n", cmd);
    return ret;
}

/**
 * @brief Registers events.
 *
 * Enables events related to operations.
 *
 * @return if_command_ret_t Status code.
 */
__attribute__((weak)) if_command_ret_t if_register_event(void) {
    // This function is weakly defined to allow
    return IF_CMD_RET_OK;
}

/**
 * @brief Unregisters events.
 *
 * Disables events related to operations.
 *
 * @return if_command_ret_t Status code.
 */
__attribute__((weak)) if_command_ret_t if_unregister_event(void) {
    // This function is weakly defined to allow
    return IF_CMD_RET_OK;
}

/** @} (end addtogroup generic_command_api_on_t31 Generic Command API on T31 */

