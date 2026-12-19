/*******************************************************************************
 * @file if_port_timer.h
 * @brief Header serial port timer operations.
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

#ifndef IF_PORT_TIMER_LINUX_H
#define IF_PORT_TIMER_LINUX_H

#include <sys/time.h>
#include <stdlib.h>
#include <stdbool.h>

/**************************************************************************/ /**
* @addtogroup generic_command_api_on_t31 Generic Command API on T31
* @{
*/

//******************************************************************************
//                                 DEFINES
//******************************************************************************

/** @def IF_PORT_TIMER_RESTART
 *  @brief Macro to restart the port timer.
 *  @param t Timer variable.
 */
#define IF_PORT_TIMER_RESTART(t) ifi_port_timer_restart(&t)

/** @def IF_PORT_TIMER_EXPIRED
 *  @brief Macro to check if the port timer has expired.
 *  @param t Timer variable.
 */
#define IF_PORT_TIMER_EXPIRED(t) ifi_port_timer_expired(&t)

/** @def IF_PORT_TIMER_INIT
 *  @brief Macro to initialize the port timer with a time interval.
 *  @param t Timer variable.
 *  @param msec Timer interval in milliseconds.
 */
#define IF_PORT_TIMER_INIT(t, msec) ifi_port_timer_set(&t, (if_clock_time_t)msec)

/** @def PORT_RANDOM
 *  @brief Macro for generating a random number.
 */
#define PORT_RANDOM rand

//******************************************************************************
//                          TYPEDEF ENUMERATIONS
//******************************************************************************

/**
 * @struct port_timer
 * @brief  Structure representing a timer for port operations.
 */
struct port_timer {
    int interval;           // Timer interval in milliseconds
    struct timeval timeout; // Timeout value
};

/// @brief Type definition for port timer structure.
typedef struct port_timer if_port_timer_t;


/// @brief Type definition for clock time used in port timers.
typedef unsigned long if_clock_time_t;

//******************************************************************************
//                           FUNCTION PROTOTYPES
//******************************************************************************

/**
 * @brief Set the timer interval and restart the timer.
 *
 * Sets the timer interval (in milliseconds) for the given timer and immediately
 * restarts it by calculating a new timeout based on the current system time.
 *
 * @param t Pointer to the port_timer structure.
 * @param interval Timer interval in milliseconds.
 * @details Uses gettimeofday() to obtain the current time and computes the timeout
 *          by adding the specified interval (converted to seconds and microseconds).
 * @note This operation restarts the timer.
 */
void ifi_port_timer_set(if_port_timer_t *t, int interval);

/**
 * @brief Restart the timer.
 *
 * Resets the timer's timeout value by calculating the new expiration time using
 * the current system time and the timer's interval.
 *
 * @param t Pointer to the port_timer structure.
 * @details Retrieves the current time via gettimeofday() and uses timeradd() to compute
 *          the new timeout based on the interval already set in the timer.
 * @note The timer interval remains unchanged.
 */
void ifi_port_timer_restart(if_port_timer_t *t);

/**
 * @brief Check if the timer has expired.
 *
 * Determines whether the timer's timeout has been reached by comparing it
 * with the current system time.
 *
 * @param t Pointer to the port_timer structure.
 * @return true if the timer has expired, false otherwise.
 * @details Uses gettimeofday() to get the current time and timercmp() to compare it
 *          with the timer's timeout.
 */
bool ifi_port_timer_expired(const if_port_timer_t *t);

#endif /* IF_PORT_TIMER_LINUX_H */

/** @} (end addtogroup generic_command_api_on_t31 Generic Command API on T31 */