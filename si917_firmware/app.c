/***************************************************************************/ /**
 * @file
 * @brief Top level application functions
 *******************************************************************************
 * # License
 * <b>Copyright 2020 Silicon Laboratories Inc. www.silabs.com</b>
 *******************************************************************************
 *
 * The licensor of this software is Silicon Laboratories Inc. Your use of this
 * software is governed by the terms of Silicon Labs Master Software License
 * Agreement (MSLA) available at
 * www.silabs.com/about-us/legal/master-software-license-agreement. This
 * software is distributed to you in Source Code format and is governed by the
 * sections of the MSLA applicable to Source Code.
 *
 ******************************************************************************/
#include <stdio.h>
#include "sdio.h"
#include "assert.h"
#include "cmsis_os2.h"
#include "app.h"
#include "wifi.h"
#include "sl_core.h"
#include "serial_api/serial_api.h"

#define MAX_LOG_MSG_NUM 128

//******************************************************************************
//                           LOCAL VARIABLES
//******************************************************************************
static const osThreadAttr_t wifi_init_thread_attr = {
  .name       = "WIFI INIT    ",
  .attr_bits  = 0,
  .cb_mem     = 0,
  .cb_size    = 0,
  .stack_mem  = 0,
  .stack_size = 2048,
  .priority   = osPriorityHigh,
  .tz_module  = 0,
  .reserved   = 0,
};

const osThreadAttr_t sdio_process_host_data_attr = {
  .name       = "PROC HOST CMD",
  .attr_bits  = 0,
  .cb_mem     = 0,
  .cb_size    = 0,
  .stack_mem  = 0,
  .stack_size = 3072,
  .priority   = osPriorityLow1,
  .tz_module  = 0,
  .reserved   = 0,
};

const osThreadAttr_t sdio_response_thread_attr = {
  .name       = "SDIO RESPONSE",
  .attr_bits  = 0,
  .cb_mem     = 0,
  .cb_size    = 0,
  .stack_mem  = 0,
  .stack_size = 3072,
  .priority   = osPriorityLow3,
  .tz_module  = 0,
  .reserved   = 0,
};

const osThreadAttr_t serial_api_thread_attr = {
  .name       = "SERIAL API   ",
  .attr_bits  = 0,
  .cb_mem     = 0,
  .cb_size    = 0,
  .stack_mem  = 0,
  .stack_size = 2048,
  .priority   = osPriorityLow,
  .tz_module  = 0,
  .reserved   = 0,
};

const osThreadAttr_t serial_log_thread_attr = {
  .name       = "SERIAL LOG   ",
  .attr_bits  = 0,
  .cb_mem     = 0,
  .cb_size    = 0,
  .stack_mem  = 0,
  .stack_size = 1024,
  .priority   = osPriorityLow,
  .tz_module  = 0,
  .reserved   = 0,
};

// Event flag representing the SDIO free status (1 = FREE, 0 = BUSY).
osEventFlagsId_t sdio_free;
// Startup gate semaphore: each waiting startup thread acquires one token.
osSemaphoreId_t wifi_init_done_sem;
osSemaphoreId_t sdio_received_sem;
osSemaphoreId_t sdio_sent_sem;
osSemaphoreId_t downlink_control;
osSemaphoreId_t wifi_receive_done;

osEventFlagsId_t reconnect_wifi;

osThreadId_t serial_api_thread_id;
osMessageQueueId_t serial_log_queue;
//******************************************************************************
//                           LOCAL FUNCTIONS
//******************************************************************************
void serial_log_thread(void *argument) {
  (void)argument;
  char log_msg[128];
  while (1) {
    if (osMessageQueueGet(serial_log_queue, log_msg, NULL, osWaitForever) == osOK) {
      printf("%s", log_msg);
      fflush(stdout);
    }
  }
}

void serial_api_thread(void *argument) {
  (void)argument;
  osSemaphoreAcquire(wifi_init_done_sem, osWaitForever);
  const char *thread_name = osThreadGetName(osThreadGetId());
  LOG("\r\n[%s]: Started", thread_name);
  serial_api_init();
  while(1) {
    serial_api_handler(thread_name);
    cmd_handler();
    osDelay(5);
  }
}

/***************************************************************************/ /**
* Initialize application.
******************************************************************************/
void app_init(void) {
  sdio_received_sem = osSemaphoreNew(1, 0, NULL);
  sdio_sent_sem = osSemaphoreNew(1, 0, NULL);
  downlink_control = osSemaphoreNew(1, 1, NULL);
  wifi_receive_done = osSemaphoreNew(1, 0, NULL);
  wifi_init_done_sem = osSemaphoreNew(3, 0, NULL);

  sdio_free = osEventFlagsNew(NULL);
  reconnect_wifi = osEventFlagsNew(NULL);
  serial_log_queue = osMessageQueueNew(MAX_LOG_MSG_NUM, sizeof(char[128]), NULL);

  osThreadNew(serial_log_thread, NULL, &serial_log_thread_attr);
  osThreadNew(wifi_init, NULL, &wifi_init_thread_attr);
  osThreadNew(sdio_process_host_data, NULL, &sdio_process_host_data_attr);
  osThreadNew(sdio_response_thread, NULL, &sdio_response_thread_attr);
  serial_api_thread_id = osThreadNew(serial_api_thread, NULL, &serial_api_thread_attr);
}
/***************************************************************************/ /**
 * App ticking function.
 ******************************************************************************/
void app_process_action(void)
{
}
