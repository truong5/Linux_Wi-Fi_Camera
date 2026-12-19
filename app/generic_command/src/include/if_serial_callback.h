/*******************************************************************************
 * @file if_serial_callback.h
 * @brief Header for linked list register callback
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

#ifndef IF_SERIAL_API_CALLBACKS_H
#define IF_SERIAL_API_CALLBACKS_H


#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>
#include "if_generic_command.h"

/**************************************************************************/ /**
* @addtogroup generic_command_api_on_t31 Generic Command API on T31
* @{
*/

//******************************************************************************
//                          TYPEDEF ENUMERATIONS
//******************************************************************************

/**
 * @struct callback_node
 * @brief Structure representing a node in the callback linked list.
 *
 * This structure holds the command ID, a pointer to the callback function,
 * an optional timeout, and a flag indicating whether to check for timeout.
 * It also contains a pointer to the next node in the linked list.
 */
typedef struct callback_node {
    unsigned char cmd_id; /**< Command ID associated with the callback */
    if_async_cmd_callback_t callback; /**< Pointer to the callback function */
    if_port_timer_t timeout; /**< Get timeout of the callback */
    bool check_timeout;   /**< Indicates if timeout should be checked */
    struct callback_node *next; /**< Pointer to the next node in the list */
} if_callback_node_t;

//***************************************************************************/
//                          GLOBAL VARIABLES
//***************************************************************************/

//***************************************************************************/
//                          FUNCTION PROTOTYPES
//***************************************************************************/

/**
 * @brief Registers a callback for a given command ID.
 *
 * Associates a callback function and an optional timeout with the specified command ID.
 * If a callback for the command already exists, consider using ifi_update_callback_and_timeout.
 *
 * @param cmd_id Command ID for which to register the callback.
 * @param callback Pointer to the callback function.
 * @param timeout Optional pointer to a timer structure for the callback timeout.
 * @return if_command_ret_t Returns IF_CMD_RET_OK on success, or an error code on failure.
 */
if_command_ret_t ifi_register_callback(if_cmd_id_t cmd_id,
                                       if_async_cmd_callback_t callback,
                                       const if_port_timer_t *timeout);

/**
 * @brief Unregisters the callback associated with a command ID.
 *
 * Removes the callback for the specified command from the callback linked list.
 *
 * @param cmd_id Command ID whose callback is to be unregistered.
 * @return if_command_ret_t Returns IF_CMD_RET_OK on success.
 */
if_command_ret_t ifi_unregister_callback(if_cmd_id_t cmd_id);

/**
 * @brief Frees the memory allocated for the callback linked list.
 *
 * Iteratively frees each node in the callback list starting from the provided head pointer.
 *
 * @param head Pointer to the head of the callback linked list.
 */
void ifi_free_list_callback(if_callback_node_t* head);

/**
 * @brief Checks for expired callbacks and unregisters them.
 *
 * Iterates over the global callback list and, if a callback's timer has expired,
 * unregisters the corresponding callback.
 */
void ifi_check_timeout_callback(void);

/**
 * @brief Executes the callback associated with a given command ID.
 *
 * Searches for the callback node corresponding to the specified command ID and
 * invokes its callback function with the provided data.
 *
 * @param cmd_id Command ID whose callback should be executed.
 * @param pdata Pointer to the data to pass to the callback.
 * @param len Length of the data in bytes.
 */
void ifi_execute_callback(if_cmd_id_t cmd_id, const unsigned char *pdata, int len);

/**
 * @brief Updates the callback function and timeout for a given command ID.
 *
 * Finds an existing callback node for the specified command ID and updates its callback
 * function pointer and optional timeout parameters.
 *
 * @param cmd_id Command ID whose callback is to be updated.
 * @param callback New callback function.
 * @param timeout Optional pointer to the new timeout timer.
 * @return if_command_ret_t Returns IF_CMD_RET_OK on success, or an error code if the node does not exist.
 */
if_command_ret_t ifi_update_callback_and_timeout(unsigned char cmd_id,
                                                 if_async_cmd_callback_t callback,
                                                 const if_port_timer_t *timeout);

#endif // IF_SERIAL_API_CALLBACKS_H

/** @} (end addtogroup generic_command_api_on_t31 Generic Command API on T31 */
