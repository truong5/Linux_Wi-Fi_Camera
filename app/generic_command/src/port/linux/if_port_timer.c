/*******************************************************************************
 * @file if_port_timer_linux.c
 * @brief Timer and Clock functions for SI917 Port on Linux.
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
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <limits.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/time.h>
#include <sys/ioctl.h>
#include <ctype.h>
#include <termios.h>
#include <time.h>
#include "if_port_timer.h"

/**************************************************************************/ /**
 * @addtogroup generic_command_api_on_t31 Generic Command API on T31
 * @{
 */

//*****************************************************************************
//                              FUNCTION
//*****************************************************************************

/**
 * @brief Set the timer interval and restart the timer.
 *
 * Sets the timer interval (in milliseconds) for the specified timer and
 * immediately restarts the timer by updating its timeout value.
 *
 * @param timer Pointer to the port_timer structure.
 * @param interval Timer interval in milliseconds.
 * @note Internally calls ifi_port_timer_restart to update the timer.
 */
void ifi_port_timer_set(struct port_timer *timer, int interval)
{
    timer->interval = interval;
    ifi_port_timer_restart(timer);
}

/**
 * @brief Restart the timer.
 *
 * Updates the timer's timeout based on the current system time by adding the 
 * timer interval (converted to seconds and microseconds) to the current time.
 *
 * @param timer Pointer to the port_timer structure.
 * @details Uses gettimeofday() and timeradd() to compute the new timeout.
 */
void ifi_port_timer_restart(struct port_timer *timer)
{
    struct timeval now;
    struct timeval delta; // renamed from 'd' to 'delta'

    gettimeofday(&now, NULL);
    delta.tv_sec = (timer->interval / 1000);
    delta.tv_usec = (timer->interval % 1000) * 1000;
    timeradd(&delta, &now, &(timer->timeout));
}

/**
 * @brief Check if the timer has expired.
 *
 * Determines if the current system time has passed the timer's timeout.
 *
 * @param timer Pointer to the port_timer structure.
 * @return true if the timer has expired, false otherwise.
 * @note Compares the timer's timeout with the current time using timercmp().
 */
bool ifi_port_timer_expired(const struct port_timer *timer)
{
    struct timeval now;

    gettimeofday(&now, NULL);
    return (timercmp(&timer->timeout, &now, <));
}

/**
 * @brief Get the current clock time in milliseconds.
 *
 * Retrieves the current time and converts it to milliseconds.
 *
 * @return if_clock_time_t Current clock time in milliseconds.
 */
if_clock_time_t ifi_clock_time(void)
{
    struct timeval time_val; // renamed from 'tv'

    gettimeofday(&time_val, NULL);
    return (if_clock_time_t)time_val.tv_sec * 1000 + (if_clock_time_t)time_val.tv_usec / 1000;
}

/**
 * @brief Get the current clock time in seconds.
 *
 * Retrieves the current system time and returns the seconds component.
 *
 * @return unsigned long Current clock time in seconds.
 */
unsigned long ifi_clock_seconds(void)
{
    struct timeval time_val; // renamed from 'tv'

    gettimeofday(&time_val, NULL);
    return (unsigned long)time_val.tv_sec;
}

/** @} (end addtogroup generic_command_api_on_t31 Generic Command API on T31 */