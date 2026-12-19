#ifndef _SDIO_H_
#define _SDIO_H_

#include <stdint.h>
#include <stdio.h>
#include "cmsis_os2.h"
#include "sl_si91x_sdio_secondary.h"
#include "sl_si91x_peripheral_sdio_secondary.h"
#include "rsi_gpdma.h"

//******************************************************************************
//                                 DEFINES
//******************************************************************************

#define LOG_ENABLE 

#define HOST_COMMAND_BUFFER_LEN     30
#define HOST_RESPONSE_BUFFER_LEN    30
#define XFER_BUFFER_SIZE            (1520)

/** @brief Access the SDIO device buffer status register. */
#define SDIO_DEV_BUF_STATUS_REG     *(volatile uint16_t *)((SDIO_BASE + 0x246))
/** @brief Threshold value for detecting buffer overflow. */
#define OVERFLOW_THRES   6
/** @brief Indicator for normal status. */
#define NORMAL_STAT      0
/** @brief Indicator for overflow status. */
#define OVERFLOW_STAT    1

#ifdef LOG_ENABLE
#define LOG(fmt, ...) do { \
        char log_msg[128]; \
        int written = snprintf(log_msg, sizeof(log_msg), fmt, ##__VA_ARGS__); \
        if (written > 0) { \
            uint32_t timeout = (osThreadGetId() != NULL) ? 10U : 0U; \
            (void)osMessageQueuePut(serial_log_queue, log_msg, 0, timeout); \
        } \
} while (0);

#else
#define LOG(fmt, ...) do { if (0) printf(fmt, ##__VA_ARGS__); } while (0)
#endif

void sdio_process_host_data(void *argument);
void sdio_response_thread(void *argument);

#endif /* _SDIO_H_ */