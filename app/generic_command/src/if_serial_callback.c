/*******************************************************************************
 * @file if_serial_callback.c
 * @brief Implementation for registering callback support for async and event
 *        commands.
 *
 * This file provides APIs to register, update, execute, and unregister
 * callbacks for serial communication.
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
#include "if_serial_callback.h"

/**************************************************************************/ /**
* @addtogroup generic_command_api_on_t31 Generic Command API on T31
* @{
*/

//******************************************************************************
//                           LOCAL VARIABLES
//******************************************************************************

/// @brief Head of the linked list for registered callbacks.
static if_callback_node_t *s_if_head_list_callback = NULL;

//******************************************************************************
//                           FUNCTION
//******************************************************************************

/**
 * @brief Find a callback node by command ID.
 *
 * Searches the global callback list for a node matching the given command ID.
 *
 * @param cmd_id Command ID to search for.
 * @return if_callback_node_t* Pointer to the matching node, or NULL if not found.
 */
if_callback_node_t* ifi_find_callback_node(unsigned char cmd_id)
{
    if_callback_node_t* current_node = s_if_head_list_callback;

    while (current_node != NULL) {
        if (current_node->cmd_id == cmd_id) {
            IF_PRINT_DEBUG("Callback for cmd_id 0x%X is already registered\n",
                             cmd_id);
            return current_node;
        }
        current_node = current_node->next;
    }
    return NULL;
}

/**
 * @brief Register a callback for a specific command ID.
 *
 * Adds a new callback node to the global callback list. If a callback for the
 * given command already exists, use ifi_update_callback_and_timeout instead.
 *
 * @param cmd_id   Command ID to associate.
 * @param callback Pointer to the callback function.
 * @param timeout  Pointer to a timer structure for callback timeout; may be NULL.
 * @return if_command_ret_t IF_CMD_RET_OK on success, or
 *                          IF_CMD_RET_INTERNAL_ERROR on failure.
 */
if_command_ret_t ifi_register_callback(if_cmd_id_t cmd_id,
                                       if_async_cmd_callback_t callback,
                                       const if_port_timer_t *timeout)
{

    // Find the existing callback node
    const if_callback_node_t* existing_node = ifi_find_callback_node((unsigned char)cmd_id);

    if (existing_node != NULL) {
        IF_PRINT_DEBUG(
          "Using ifi_update_callback_and_timeout API for updating callback\n");
        return IF_CMD_RET_OK;
    }
    if_callback_node_t* new_node = (if_callback_node_t*)
                                  malloc(sizeof(if_callback_node_t));
    if (new_node == NULL) {
        IF_GENERIC_COMMAND_ERR_PRINTF(
          "Malloc failed for new callback node for cmd id 0x%X\n", cmd_id);
        return IF_CMD_RET_INTERNAL_ERROR;
    }
    new_node->cmd_id = (unsigned char)cmd_id;
    new_node->callback = callback;
    if (timeout != NULL) {
        new_node->timeout = *timeout;
        new_node->check_timeout = true;
    } else {
        new_node->timeout = (if_port_timer_t){0};
        new_node->check_timeout = false;
    }
    new_node->next = s_if_head_list_callback;
    s_if_head_list_callback = new_node;
    IF_GENERIC_COMMAND_LOG_PRINTF("cmd id 0x%X is registered\n", cmd_id);
    return IF_CMD_RET_OK;
}

/**
 * @brief Unregister a callback for a specified command.
 *
 * Removes the callback associated with the provided command ID from the global
 * callback list. If found, frees the associated memory.
 *
 * @param cmd_id Command ID whose callback is to be unregistered.
 * @return if_command_ret_t IF_CMD_RET_OK if found and removed,
 *                          IF_CMD_RET_INTERNAL_ERROR if not found.
 */
if_command_ret_t ifi_unregister_callback(if_cmd_id_t cmd_id)
{
    if_callback_node_t* current = s_if_head_list_callback;
    if_callback_node_t* prev = NULL;

    while (current) {
        if (current->cmd_id != cmd_id) {
            prev = current;
            current = current->next;
            continue;
        }
        
        // Found the node to remove
        if (current->check_timeout) {
            if (prev) {
                prev->next = current->next;
            } else {
                s_if_head_list_callback = current->next;
            }
            
            free(current);
            IF_GENERIC_COMMAND_LOG_PRINTF(
              "Removed cmd id 0x%X from callback list\n", cmd_id);
        }
        return IF_CMD_RET_OK;
    }
    
    IF_GENERIC_COMMAND_LOG_PRINTF(
      "cmd id 0x%X not found in callback list\n", cmd_id);
    return IF_CMD_RET_INTERNAL_ERROR;
}

/**
 * @brief Free the memory allocated for the callback linked list.
 *
 * Iteratively frees all nodes starting from the specified head.
 *
 * @param head Pointer to the head node of the callback list.
 */
void ifi_free_list_callback(if_callback_node_t* head)
{
    if_callback_node_t* current = head;
    while (current != NULL) {
        if_callback_node_t* next = current->next;
        free(current);
        current = next;
    }
    IF_GENERIC_COMMAND_LOG_PRINTF("Freed all callback nodes\n");
}

/**
 * @brief Check and handle timed-out callbacks.
 *
 * Iterates through the global callback list and unregisters any callback
 * whose timer has expired.
 */
void ifi_check_timeout_callback(void)
{
    if_callback_node_t* current = s_if_head_list_callback;

    while (current) {
        if (current->check_timeout &&
            IF_PORT_TIMER_EXPIRED(current->timeout)) {
            IF_GENERIC_COMMAND_LOG_PRINTF(
              "Timeout for callback of cmd id: 0x%X\n", current->cmd_id);
            ifi_unregister_callback(current->cmd_id);
        }
        current = current->next;
    }
}

/**
 * @brief Execute the callback associated with a given command.
 *
 * Searches for the registered callback for the specified command ID and,
 * if found, invokes it with the provided data.
 *
 * @param cmd_id Command ID whose callback is to be executed.
 * @param pdata  Pointer to data passed to the callback.
 * @param len    Length of the data in bytes.
 */
void ifi_execute_callback(if_cmd_id_t cmd_id,
                          const unsigned char *pdata,
                          int len)
{
    if_callback_node_t* current = s_if_head_list_callback;

    while (current) {
        if (current->cmd_id == cmd_id) {
            IF_GENERIC_COMMAND_LOG_PRINTF(
              "Executing callback for cmd id %d\n", cmd_id);
            current->callback(pdata, len);
            return;
        }
        current = current->next;
    }
    IF_GENERIC_COMMAND_LOG_PRINTF(
      "Callback for cmd id %d not found\n", cmd_id);
}

/**
 * @brief Update the callback function and timeout for a given command.
 *
 * Updates the callback and optionally the timeout for a registered callback.
 *
 * @param cmd_id   Command ID to update.
 * @param callback New callback function.
 * @param timeout  Pointer to new timeout timer; may be NULL.
 * @return if_command_ret_t IF_CMD_RET_OK on success, or
 *                          IF_CMD_RET_INTERNAL_ERROR if the node is not found.
 */
if_command_ret_t ifi_update_callback_and_timeout(unsigned char cmd_id,
                                                 if_async_cmd_callback_t callback,
                                                 const if_port_timer_t *timeout)
{
    if_callback_node_t* existing_node = ifi_find_callback_node(cmd_id);

    if (existing_node != NULL) {
        existing_node->callback = callback;
        if (timeout != NULL) {
            existing_node->timeout = *timeout;
            existing_node->check_timeout = true;
        } else {
            existing_node->timeout = (if_port_timer_t){0};
            existing_node->check_timeout = false;
        }
        IF_PRINT_DEBUG("Updated callback for cmd id %d\n", cmd_id);
    } else {
        IF_PRINT_DEBUG("cmd id %d not registered\n", cmd_id);
        return IF_CMD_RET_INTERNAL_ERROR;
    }
    return IF_CMD_RET_OK;
}

/** @} (end addtogroup generic_command_api_on_t31 Generic Command API on T31 */


