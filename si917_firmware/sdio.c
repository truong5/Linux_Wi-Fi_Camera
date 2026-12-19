#include "sdio.h"
#include <stdio.h>
#include "cmsis_os2.h"
#include "ioctl_t31.h"
#include "wifi.h"
#include "serial_api/serial_api.h"

#define PACKET_DEBUG                0      
#define DEBUG                       0

//******************************************************************************
//                           EXTERN VARIABLES
//******************************************************************************
/** @brief Flag indicating if a Wi-Fi connect command has been triggered. */
bool is_trigger_wifi_connect = false;

uint8_t broadcast_mac[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };

extern osEventFlagsId_t sdio_free;
extern osSemaphoreId_t wifi_init_done_sem;
extern osSemaphoreId_t sdio_received_sem;
extern osSemaphoreId_t sdio_sent_sem;
extern osSemaphoreId_t downlink_control;
extern osSemaphoreId_t wifi_receive_done;
extern osMessageQueueId_t serial_log_queue;
extern bool serial_api_response_flag;
extern uint8_t *serial_api_buf_response;
extern uint8_t serial_api_buf_response_len;
//******************************************************************************
//                           LOCAL VARIABLES
//******************************************************************************

/// @brief Buffer for storing host command data.
uint8_t host_command_buffer[HOST_COMMAND_BUFFER_LEN][XFER_BUFFER_SIZE + 4];
/// @brief Write index for the host command buffer.
uint8_t host_response_buffer[HOST_RESPONSE_BUFFER_LEN][XFER_BUFFER_SIZE];
/// @brief Write index for the host command buffer.
static volatile uint8_t host_command_wr_index = 0;
/// @brief Read index for the host command buffer.
static volatile uint8_t host_command_rd_index = 0;

/// @brief Write index for the host response buffer.
volatile uint8_t host_response_wr_index = 0;
/// @brief Read index for the host response buffer.
volatile uint8_t host_response_rd_index = 0;
/** @brief Flag indicating whether the system is ready to receive downlink data. */
volatile bool ready_to_receive_downlink = false;

sl_mac_address_t mac;

/** @brief Holds the M4 host interrupt status requested by the host. */
volatile uint32_t m4_host_intr_status_req;
//******************************************************************************
//                           STATIC FUNCTION
//******************************************************************************
static void sdio_callback(uint8_t events);
static void sdio_gpdma_callback(uint8_t dma_ch);
static void sdio_process_siocs_custom_mac(void);
static void sdio_check_overflow_status(void);
// static void sdio_decode_raw_data_packet(const char *thread_name, const uint8_t *packet, uint16_t length);

//******************************************************************************
//                           PUBLIC FUNCTION
//******************************************************************************
void sdio_process_host_data(void *argument) {
    (void)argument;
    const char *thread_name = osThreadGetName(osThreadGetId());

    sl_si91x_sdio_secondary_init();
    sl_si91x_sdio_secondary_register_event_callback(sdio_callback, SL_SDIO_WR_INT_EN | SL_SDIO_RD_INT_EN | SL_SDIO_CMD52_INT_EN);
    sl_si91x_sdio_secondary_gpdma_register_event_callback(sdio_gpdma_callback);
    LOG("\r\n[%s]: Initialized SDIO and GPDMA callback", thread_name);
    osSemaphoreAcquire(wifi_init_done_sem, osWaitForever);
    LOG("\r\n[%s]: Started", thread_name);
    while (1) {
        uint8_t *downlink_buf = host_command_buffer[host_command_rd_index];
        sdio_check_overflow_status();
        if (downlink_buf[XFER_BUFFER_SIZE] != 0) { // when there is data send from linux host (downlink)
            // Custom MAC request packet
            if ((downlink_buf[POS_COMMON_HEADER] == (CUSTOM_ETHERTYPE >> 8))
                && (downlink_buf[POS_COMMON_HEADER + 1])
                && (downlink_buf[POS_MARK] == IS_CUSTOM_ETHERTYPE_PACKET)) {
                uint16_t custom_ioctl_cmd = ((uint16_t)downlink_buf[SI917_ETH_POS_IP_TYPE] << 8) | (uint16_t)downlink_buf[SI917_ETH_POS_IP_TYPE + 1];
                switch (custom_ioctl_cmd) {
                    case SIOCS_CUSTOM_MAC:
                        sdio_process_siocs_custom_mac();
                        break;
                    default:
                        LOG("\r\n[%s]: received unknown custom command 0x%04X from host", thread_name, custom_ioctl_cmd);
                }
            } else if (downlink_buf[POS_MARK] == IS_CUSTOM_ETHERTYPE_PACKET) { // Raw network packet
                uint16_t len = (uint16_t)(downlink_buf[POS_LEN_PACKET] << 8) + (uint16_t)(downlink_buf[POS_LEN_PACKET + 1]);
                sl_wifi_send_raw_data_frame(SL_WIFI_CLIENT_INTERFACE,
                                            &downlink_buf[POS_MAC_DST],
                                            len);
                // if (status_send_raw != SL_STATUS_OK) {
                //     LOG("\r\n[%s]: send_raw_data_frame failed for host packet, status: 0x%08lx",
                //         thread_name, status_send_raw);
                // }
            } else { // serial api packet
                serial_api_process_data(thread_name, downlink_buf);
            }

            downlink_buf[XFER_BUFFER_SIZE] = 0;
            host_command_rd_index++;

            if (host_command_rd_index >= HOST_COMMAND_BUFFER_LEN) {
                host_command_rd_index = 0;
            }
        } else { // no data received yet, check if wifi is connected.
            if (is_trigger_wifi_connect) {
                wifi_connect();
                is_trigger_wifi_connect = false;
            }
            osSemaphoreAcquire(sdio_received_sem, osWaitForever);
        }
    }
}

void sdio_response_thread(void *argument) {
    (void)argument;
    uint8_t *uplink_buf;
    const char *thread_name = osThreadGetName(osThreadGetId());
    osSemaphoreAcquire(wifi_init_done_sem, osWaitForever);
    LOG("\r\n[%s]: Started", thread_name);

    while (1) {
        osDelay(5);
        uplink_buf = &(host_response_buffer[host_response_rd_index][0]);     
        if (serial_api_response_flag) { //frame serial API
            osEventFlagsWait(sdio_free, 1, osFlagsWaitAll, osWaitForever);
#if DEBUG
            LOG("\r\n[%s]: Serial Buffer Response: ", thread_name);
            for (uint8_t i = 0; i < serial_api_buf_response_len; i++) {
                LOG("%02x ", serial_api_buf_response[i]);
            }
#endif
            sl_si91x_sdio_secondary_request_to_send();
            osSemaphoreAcquire(sdio_sent_sem, osWaitForever);
            serial_api_response_flag = false;
            free(serial_api_buf_response);
            serial_api_buf_response = NULL;
        } else if (uplink_buf[POS_MARK] != 0) { // not frame serial api, check if there is data need to send to host.
            osEventFlagsWait(sdio_free, 1, osFlagsWaitAll, osWaitForever);
#if DEBUG
            LOG("\r\n[%s]: Uplink Buffer: ", thread_name);
            for (uint8_t i = 0; i < (uplink_buf[LEN_POS] << 8 | uplink_buf[LEN_POS + 1]); i++) {
                LOG("%02x ", uplink_buf[i]);
            }
#endif
            sl_si91x_sdio_secondary_request_to_send();
            osSemaphoreAcquire(sdio_sent_sem, osWaitForever);

            // Mark the slot = EMPTY
            uplink_buf[POS_MARK] = 0;
            // Move to the next slot
            host_response_rd_index++;
            if (host_response_rd_index >= HOST_RESPONSE_BUFFER_LEN) {
                host_response_rd_index = 0;
            }
        } else {
            osSemaphoreAcquire(wifi_receive_done, osWaitForever);
        }
    }
}

//******************************************************************************
//                           STATIC FUNCTION
//******************************************************************************
static void sdio_check_overflow_status(void) {
    uint8_t num_free_uplink_wr_slot = 0;
    // Calculate number of free buffer slot for uplink
    for (int i = 0; i < HOST_COMMAND_BUFFER_LEN; i++) {
        if (host_command_buffer[i][XFER_BUFFER_SIZE] == 0) num_free_uplink_wr_slot++;
    }
    if(num_free_uplink_wr_slot < OVERFLOW_THRES) {
        SDIO_DEV_BUF_STATUS_REG = OVERFLOW_STAT;
    } else {
        SDIO_DEV_BUF_STATUS_REG = NORMAL_STAT;
    }
}

static void sdio_callback(uint8_t events) {
    if (events & HOST_INTR_RECEIVE_EVENT) {
        osEventFlagsClear(sdio_free, 1);
        // Save the HOST_INTR REQ
        m4_host_intr_status_req = M4_HOST_INTR_STATUS_REG;
        // Clear the HOST_INTR REQ
        M4_HOST_INTR_STATUS_REG = 0;

        sl_si91x_sdio_secondary_receive((host_command_buffer[host_command_wr_index]));
    } else if (events & HOST_INTR_SEND_EVENT) {
        osEventFlagsClear(sdio_free, 1);
        if (serial_api_response_flag) {
            sl_si91x_sdio_secondary_send(6, serial_api_buf_response);
        } else {
            sl_si91x_sdio_secondary_send(6, &(host_response_buffer[host_response_rd_index][0]));
        }
    }  else if (events & HOST_INTR_CMD52_EVENT) { // CMD52_EVENT
        sl_si91x_sdio_secondary_set_interrupts(SL_SDIO_WR_INT_UNMSK|SL_SDIO_RD_INT_UNMSK|SL_SDIO_CMD52_INT_UNMSK);
    } else {
        // Ignore this events
    }
}

static void sdio_gpdma_callback(uint8_t dma_ch) {
    if (dma_ch == GPDMA_CHNL0) { // transmit 
        osSemaphoreRelease(sdio_sent_sem);
    } else if (dma_ch == GPDMA_CHNL1) { // received.
        host_command_buffer[host_command_wr_index][XFER_BUFFER_SIZE] = 0xFF;
        sdio_check_overflow_status();
        osSemaphoreRelease(sdio_received_sem);
        
        uint8_t tmp_uplink_wr_index;
        tmp_uplink_wr_index = host_command_wr_index + 1;
        if (tmp_uplink_wr_index >= HOST_COMMAND_BUFFER_LEN) {
            tmp_uplink_wr_index = 0;
        }
        // Found an EMPTY slot
        if (host_command_buffer[tmp_uplink_wr_index][XFER_BUFFER_SIZE] == 0) {
            host_command_wr_index = tmp_uplink_wr_index;
        } else {

        }
        // Restore the HOST_INTR REQ
        M4_HOST_INTR_STATUS_REG = m4_host_intr_status_req;
    } else {
        
    }
    // Mark the SDIO = FREE
    osEventFlagsSet(sdio_free, 1);
}

static void sdio_process_siocs_custom_mac(void) {
    const char *thread_name = osThreadGetName(osThreadGetId());
    LOG("\r\n[%s]: Received SIOCS_CUSTOM_MAC command", thread_name);
    LOG("\r\n[%s]: Device MAC address: %02x:%02x:%02x:%02x:%02x:%02x", thread_name,
        mac.octet[0], mac.octet[1], mac.octet[2], 
        mac.octet[3], mac.octet[4], mac.octet[5]);
        
    osSemaphoreAcquire(downlink_control, osWaitForever);
    uint8_t *uplink_buf = &(host_response_buffer[host_response_wr_index][0]);
    if (uplink_buf[POS_MARK] != 0) {
        LOG("\r\nDownlink overflow");
        osSemaphoreRelease(wifi_receive_done);
        osSemaphoreRelease(downlink_control);
    } else {
        // uint16_t length = 0;
        memset(&uplink_buf[POS_MAC_DST], 0xFF, 6);
        memset(&uplink_buf[POS_MAC_SRC], 0xFF, 6);
        
        uplink_buf[POS_COMMON_HEADER] = CUSTOM_ETHERTYPE >> 8;
        uplink_buf[POS_COMMON_HEADER + 1] = CUSTOM_ETHERTYPE & 0xFF;
        uplink_buf[POS_IP_TYPE] = SIOCS_CUSTOM_MAC >> 8;
        uplink_buf[POS_IP_TYPE + 1] = SIOCS_CUSTOM_MAC & 0xFF;
        uplink_buf[POS_LEN_COMMAND] = 7;
        uplink_buf[POS_DATA_REQ] = REPLY_INFOR;
        memcpy(&uplink_buf[POS_DATA_MAC], mac.octet, 6);
        uplink_buf[POS_LEN_PACKET] = 0;
        uplink_buf[POS_LEN_PACKET + 1] = 24;
        uplink_buf[POS_MARK] = 0xFF;

        host_response_wr_index++;
        if (host_response_wr_index >= HOST_RESPONSE_BUFFER_LEN) {
            host_response_wr_index = 0;
        }
    }
    osSemaphoreRelease(wifi_receive_done);
    osSemaphoreRelease(downlink_control);
}

// process receive data from router.
sl_status_t sl_si91x_host_process_data_frame(sl_wifi_interface_t interface,
                                             sl_wifi_buffer_t *buffer) {
    UNUSED_PARAMETER(interface);
    void *packet;
    const sl_wifi_system_packet_t *rx_pkt;

    if (ready_to_receive_downlink) {
        packet = sl_si91x_host_get_buffer_data(buffer, 0, NULL);
        rx_pkt = (sl_wifi_system_packet_t *)packet;
        // LOG("\r\nReceived data frame of length: %d", rx_pkt->length);
#if PACKET_DEBUG
        wifi_packet_decode(rx_pkt->data, rx_pkt->length);
#endif
        osSemaphoreAcquire(downlink_control, osWaitForever);
        uint8_t *p_downlink_slot;
        p_downlink_slot = &(host_response_buffer[host_response_wr_index][0]);
        // Found an EMPTY slot
        if (p_downlink_slot[POS_MARK] == 0) {
            memcpy(&p_downlink_slot[POS_MAC_DST], rx_pkt->data, rx_pkt->length);
            p_downlink_slot[POS_LEN_PACKET] = rx_pkt->length >> 8;
            p_downlink_slot[POS_LEN_PACKET + 1] = (rx_pkt->length & 0xFF);
            // Mark the slot = DATA ready to send
            p_downlink_slot[POS_MARK] = 0xFF;

            // Move to the next slot
            host_response_wr_index++;
            if (host_response_wr_index >= HOST_RESPONSE_BUFFER_LEN) {
                host_response_wr_index = 0;
            }
        } else {
        // TBD: Drop this wifi downlink packet
        }
        osSemaphoreRelease(wifi_receive_done);
        osSemaphoreRelease(downlink_control);
    }

    return SL_STATUS_OK;
}
