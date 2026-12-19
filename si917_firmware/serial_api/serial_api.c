#include "serial_api.h"
#include "cmsis_os2.h"
#include "sl_core.h"
#include "sl_sleeptimer.h"
#include "circular_queue.h"
#include "cmd_handlers.h"
#include "sdio.h"

#define SERIAL_API_DEBUG                      0
//******************************************************************************
//                          EXXTERN VARIABLES
//******************************************************************************
extern osSemaphoreId_t downlink_control;
extern osSemaphoreId_t serial_api;
extern osMessageQueueId_t serial_log_queue;
extern osThreadId_t serial_api_thread_id;
extern osSemaphoreId_t wifi_receive_done;
//******************************************************************************
//                          LOCAL VARIABLES
//******************************************************************************
static serial_api_comm_struct_t comm_struct = {
    .recv_len = 0,
	.ack_timeout = false,
	.received = false,
	.ack_needed = false,
	.tx_done = true,
	.ack_timeout_ms = BR_SERIAL_API_ACK_TIMEOUT_MS,
};

static volatile serial_api_comm_state_t serial_api_comm_state = stateIdle;
static sl_sleeptimer_timer_handle_t ack_timer_handle;
static Queue_t tx_queue;

volatile bool serial_api_response_flag = false;
uint8_t *serial_api_buf_response = NULL;
volatile uint8_t serial_api_buf_response_len = 0;

/**
 * @brief Flag indicating if the request NCP command has been initialized.
 *
 * This flag is used to track whether the NCP initialization request has been received.
 */
static bool get_request_ncp_cmd_init = false;

//******************************************************************************
//                           STATIC FUNCTION
//******************************************************************************
static void ack_timer_cb(sl_sleeptimer_timer_handle_t *handle, void *data)
{
	(void)handle;
	(void)data;

	// If ACK is not received, set ack_timeout flag
	if (comm_struct.tx_done == false) 
        comm_struct.ack_timeout = true;
	LOG("Command 0x%x wait ACK timeout\n",comm_struct.cmd);
}

static void serial_api_sdio_response(const uint8_t* buf, uint8_t len) {
    if (buf == NULL || len == 0) return;

    if (!serial_api_buf_response) {
        serial_api_buf_response = (uint8_t*)malloc(len * sizeof(uint8_t));
    } else {
        free(serial_api_buf_response);
        serial_api_buf_response = (uint8_t*)malloc(len * sizeof(uint8_t));
    }
    if (serial_api_buf_response == NULL) return;
    // osDelay(10); // Ensure the buffer is ready before copying data
    memcpy(serial_api_buf_response, buf, len);
    serial_api_buf_response_len = len;
    serial_api_response_flag = true;
}

static inline uint8_t xor_checksum(uint8_t init, const uint8_t *data, uint8_t len) {
	uint8_t checksum = init;
	for (uint8_t i = 0; i < len; i++) 
		checksum ^= data[i];
	return checksum;
}

static inline void serial_api_send_ack(uint8_t ack) {
    serial_api_sdio_response(&ack,sizeof(ack));
}

static void serial_api_tx_frame(const uint8_t *frame) {
    if (IS_VALID_FRAME(frame)) {
        // LOG("\r\nvalid frame, send response");
		sl_sleeptimer_stop_timer(&ack_timer_handle);
		comm_struct.ack_timeout = false;
		comm_struct.cmd = frame[CMD_POS];
		serial_api_sdio_response(frame, GET_FRAME_LEN(frame));
        sl_sleeptimer_start_timer(&ack_timer_handle, comm_struct.ack_timeout_ms, ack_timer_cb, NULL, 0, 0);
		comm_struct.ack_needed = true;
	}
}

static inline void serial_api_set_comm_state(serial_api_comm_state_t st) {
    CORE_DECLARE_IRQ_STATE;
	CORE_ENTER_CRITICAL();
	serial_api_comm_state = st;
	CORE_EXIT_CRITICAL();
    osThreadFlagsSet(serial_api_thread_id, SERIAL_API_PROCESS_ACTIVATION_FLAG);
}

static inline uint8_t *serial_api_queue_get(void) {
	uint8_t *ret_ptr;

	ret_ptr = (uint8_t *)queueRemove(&tx_queue);

	if (!queueIsEmpty(&tx_queue)) 
        osThreadFlagsSet(serial_api_thread_id, SERIAL_API_PROCESS_ACTIVATION_FLAG);
	return ret_ptr;
}

bool serial_api_queue_send(uint8_t cmd, uint8_t type, uint8_t *pbuf, uint8_t len) {
    bool ret;

	if (NULL == pbuf) return false;

	ret = queueIsFull(&tx_queue);
	if (!ret) {
		uint8_t *tx_buffer = (uint8_t *)malloc(CALC_FRAME_LEN(len));
		EFM_ASSERT(NULL != tx_buffer);
		uint8_t *c = tx_buffer;

		*c++ = SOF;
		*c++ = len + HEADER_LEN;
		*c++ = type;
		*c++ = cmd;

		memcpy(c, pbuf, len);
		c += len;

		*c++ = xor_checksum(CHECKSUM_INIT_VAL, &tx_buffer[CHECKSUM_OFFSET], len + HEADER_LEN);

		ret = queueAdd(&tx_queue, (void *)tx_buffer);
		if (!ret)
            free(tx_buffer);
		else 
            osThreadFlagsSet(serial_api_thread_id, SERIAL_API_PROCESS_ACTIVATION_FLAG);
	}

	return ret;
}

void serial_api_init(void) {
    assert(queueInit(&tx_queue, CIRCULAR_QUEUE_LEN_MAX));
}

// Process SDIO Serial API packet received from host
void serial_api_process_data(const char *thread_name, const uint8_t *buf) {
#if !SERIAL_API_DEBUG
    (void)thread_name;
#endif
    osSemaphoreAcquire(downlink_control, osWaitForever);
    //osMutexAcquire(downlink_control, osWaitForever);
    if (SOF == buf[SOF_POS]) {
        uint8_t len = buf[LEN_POS];
        uint8_t checksum = xor_checksum(CHECKSUM_INIT_VAL, &buf[LEN_POS], len);
        if (checksum == buf[len + CHECKSUM_OFFSET]) {
            if ((len >= HEADER_LEN) && (len - HEADER_LEN <= RECEIVE_BUFFER_SIZE)) {
                if ((comm_struct.cmd == buf[CMD_POS]) && (comm_struct.ack_needed)) {
                    // Drop this frame. CMD is busy (waiting ACK).
                    comm_struct.tx_done = true;
                    comm_struct.ack_needed = false;
                    comm_struct.ack_timeout = false;
                    comm_struct.received = false;
                    serial_api_send_ack(CAN);
                    goto SERIAL_API_RECEIVE_DATA_DONE;
                }

                comm_struct.recv_len = len - HEADER_LEN;
                comm_struct.cmd = buf[CMD_POS];
                comm_struct.type = buf[TYP_POS];
                memcpy((void *)comm_struct.buffer, (const void *)&buf[DAT_POS], comm_struct.recv_len);
                comm_struct.received = true;

                if(!get_request_ncp_cmd_init) {
                    if((comm_struct.cmd == CMD_ID_INIT_NCP) && (comm_struct.type == SL_SI917_FRAME_TYPE_REQUEST)) {
#if SERIAL_API_DEBUG
                        LOG("\r\n[%s]: Receive INIT NCP cmd", thread_name);
#endif
                        get_request_ncp_cmd_init = true;
                        comm_struct.received = false;
                        serial_api_set_comm_state(stateACK);
                    } else {
#if SERIAL_API_DEBUG
                        LOG("\r\n[%s]: Serial api did not receive expected cmd: INIT NCP", thread_name);
#endif
                        serial_api_send_ack(NAK);
                    }
                } else {
                    if((comm_struct.cmd == CMD_ID_INIT_NCP) && (comm_struct.type == SL_SI917_FRAME_TYPE_REQUEST)) {
#if SERIAL_API_DEBUG
                        LOG("\r\n[%s]: Receive INIT NCP cmd", thread_name);
#endif
                        get_request_ncp_cmd_init = true;
                        comm_struct.received = false;
                    }
#if SERIAL_API_DEBUG
                    LOG("\r\n[%s]: Receive %s cmd", thread_name, CMD_NAME((serial_api_cmd_id_t)comm_struct.cmd));
#endif
                    serial_api_set_comm_state(stateACK);
                    osThreadFlagsSet(serial_api_thread_id, SERIAL_API_PROCESS_ACTIVATION_FLAG);
                }
            } else {
                serial_api_send_ack(NAK);
            }
        } else {
            serial_api_send_ack(NAK);
        }
    } else {
        if (comm_struct.ack_needed) {
            if ((ACK == buf[ACK_POS])  && !(comm_struct.ack_timeout)) {
                sl_sleeptimer_stop_timer(&ack_timer_handle);
                CORE_DECLARE_IRQ_STATE;
            	CORE_ENTER_CRITICAL();
                comm_struct.tx_done = true;
                comm_struct.ack_needed = false;
                comm_struct.ack_timeout = false;
                comm_struct.received = false;
                CORE_EXIT_CRITICAL();
                osThreadFlagsSet(serial_api_thread_id, SERIAL_API_PROCESS_ACTIVATION_FLAG);
            }
        }
    }
SERIAL_API_RECEIVE_DATA_DONE:
	// Release the semaphore for the next command processing
    osSemaphoreRelease(wifi_receive_done);
    osSemaphoreRelease(downlink_control);
}

void serial_api_handler(const char* thread_name) {
#if !SERIAL_API_DEBUG
    UNUSED_PARAMETER(thread_name);
#endif
    osThreadFlagsWait(SERIAL_API_PROCESS_ACTIVATION_FLAG, osFlagsWaitAny, osWaitForever);
    osThreadFlagsClear(SERIAL_API_PROCESS_ACTIVATION_FLAG);
    
    while (!get_request_ncp_cmd_init) {
        osDelay(100);
    }

    osSemaphoreAcquire(downlink_control, osWaitForever);
    switch (serial_api_comm_state)  {
        case stateIdle: {
            uint8_t *framePtr;
            framePtr = serial_api_queue_get();
            if (NULL != framePtr) {
                    comm_struct.tx_done = false;
                    comm_struct.tx_framePtr = framePtr;
                    comm_struct.tx_retry = TX_RETRY_NUMB;
                    serial_api_set_comm_state(stateTxSerial);
                    serial_api_tx_frame(comm_struct.tx_framePtr);
            }
            if (comm_struct.received) {
                cmd_ret_t ret = cmd_dispatch(comm_struct.cmd, comm_struct.buffer, comm_struct.recv_len);
                comm_struct.received = false;
                // CMD dis-path fail
                if (ret != CMD_RET_OK) {
                    // Ignore this packet
                    // LOG("\r\n[%s]: CMD %s unsupported", thread_name, CMD_NAME((serial_api_cmd_id_t)comm_struct.cmd));
                    // Need check on TYP_POS field to set status
                    serial_api_respone_st((uint8_t)ret);
                }
            }
            break;
        }

        case stateTxSerial: {
            // Timeout. No Ack received.
            if (comm_struct.ack_needed && comm_struct.ack_timeout) {
#if SERIAL_API_DEBUG
                    LOG("\r\n[%s]: Timeout. No Ack received.", thread_name);
#endif
                    if (comm_struct.tx_retry > 0) {
#if SERIAL_API_DEBUG
                        LOG("\r\n[%s]: Try to re-transmit: %d", thread_name, comm_struct.tx_retry);
#endif
                        comm_struct.tx_retry--;
                        serial_api_tx_frame(comm_struct.tx_framePtr);
                    } else {
#if SERIAL_API_DEBUG
                        LOG("\r\n[%s]: Tx failed.", thread_name);
#endif
                        comm_struct.ack_needed = false;
                        comm_struct.ack_timeout = false;
                        comm_struct.tx_done = true;
                    }
            }

            if (comm_struct.tx_done) {
                free(comm_struct.tx_framePtr);
                comm_struct.tx_done = false;
                serial_api_set_comm_state(stateIdle);
            }
            break;
        }
        case stateACK: {
#if SERIAL_API_DEBUG
            LOG("\r\n[%s]: Send ACK for %s cmd", thread_name, CMD_NAME((serial_api_cmd_id_t)comm_struct.cmd));
#endif
            serial_api_send_ack(ACK);
            serial_api_set_comm_state(stateIdle);
            break;
        }
        default:
            break;
    }
    osSemaphoreRelease(wifi_receive_done);
    osSemaphoreRelease(downlink_control);
}

void serial_api_request(uint8_t cmd, uint8_t *pData, uint8_t len) {
	if (NULL != pData) {
        serial_api_queue_send(cmd, SL_SI917_FRAME_TYPE_REQUEST, pData, len);
	}
}

void serial_api_respone(uint8_t cmd, uint8_t *pData, uint8_t len) {
	if (NULL != pData) {
        serial_api_queue_send(cmd, SL_SI917_FRAME_TYPE_RESPONSE, pData, len);
	}
}

void serial_api_respone_st(uint8_t ret) {
	serial_api_respone(comm_struct.cmd, &ret, sizeof(ret));
}

cmd_ret_t serial_api_send_callback(uint8_t cmd, uint8_t *pData, uint8_t len) {
	if (NULL != pData) {
		if (serial_api_queue_send(cmd, SL_SI917_FRAME_TYPE_REQUEST, pData, len)) {
            return CMD_RET_OK;
		}
	}
	return CMD_RET_ERROR;
}

uint8_t serial_api_process_command(uint8_t cmd_id, const uint8_t *buffer, uint8_t buffer_size, const void *data_convert) {
    uint8_t converted_len = 0;
    switch(cmd_id) {
        case CMD_ID_WIFI_CONNECT:
        case CMD_ID_WIFI_CONNECT_PROFILE:
            converted_len = wifi_convert_buffer_to_wifi_credential(buffer, buffer_size, (wifi_credential_t *)data_convert);
            break;

        default:
            break;
    }
    return converted_len;
}