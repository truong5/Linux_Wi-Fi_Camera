#ifndef _SERIAL_API_H_
#define _SERIAL_API_H_

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "assert.h"
#include "cmsis_os2.h"
#include "cmd_handlers.h"
#include "circular_queue.h"
#include "wifi.h"

//******************************************************************************
//                          DEFINES
//******************************************************************************
#define BR_BUF_LEN_MAX                        0xFF
#define BR_CMD_DEMO_EN                        1
#define SL_SI917_SERIAL_API_NCP_VERSION       "1.0.0"
#define SL_SI917_SERIAL_API_MAX_RXQUEUE_LEN   10
#define SOF 0x01  /**< Start Of Frame */
#define ACK 0x06  /**< Acknowledge successful frame reception */
#define NAK 0x15  /**< Not Acknowledge successful frame reception - please retransmit */
#define CAN 0x18  /**< Frame received (from host) was dropped - waiting for ACK */

// Frame types
/*! \def SL_SI917_FRAME_TYPE_REQUEST
 *  \brief Identifies a Request frame.
 */
#define SL_SI917_FRAME_TYPE_REQUEST  0x00  /**< Request frame */
/*! \def SL_SI917_FRAME_TYPE_RESPONSE
 *  \brief Identifies a Response frame.
 */
#define SL_SI917_FRAME_TYPE_RESPONSE 0x01  /**< Response frame */

// Comm interface buffer size
/*! \def RECEIVE_BUFFER_SIZE
 *  \brief Buffer size for receiving data.
 */
#define RECEIVE_BUFFER_SIZE     (BR_BUF_LEN_MAX - LEN_POS - CHECKSUM_LEN)

// Maximum Tx buffer size for temp buffer
/*! \def TRANSMIT_BUFFER_MAX
 *  \brief Buffer size for temp Tx data.
 */
#define TRANSMIT_BUFFER_MAX     180

/*! \def ACK_POS
 *  \brief Position of Acknowledgement in the frame.
 */
#define ACK_POS   0

/*! \def SOF_POS
 *  \brief Position of the Start Of Frame marker.
 */
#define SOF_POS   0
/*! \def LEN_POS
 *  \brief Position of the length field.
 */
#define LEN_POS   1
/*! \def TYP_POS
 *  \brief Position of the frame type.
 */
#define TYP_POS   2
/*! \def CMD_POS
 *  \brief Position of the command identifier.
 */
#define CMD_POS   3
/*! \def DAT_POS
 *  \brief Position where the payload data begins.
 */
#define DAT_POS   4

/*! \def HEADER_LEN
 *  \brief Length of the header in the frame.
 */
#define SOF_LEN           1
#define HEADER_LEN        3
/*! \def CHECKSUM_OFFSET
 *  \brief Offset used for checksum calculation.
 */
#define CHECKSUM_LEN      1
#define CHECKSUM_OFFSET   1
/*! \def CHECKSUM_INIT_VAL
 *  \brief Initial value for checksum computation.
 */
#define CHECKSUM_INIT_VAL 0xFF
/*! \def BUFFER_PADDING
 *  \brief Padding size for the buffer.
 */
#define BUFFER_PADDING    0
/*! \def BR_SERIAL_API_ACK_TIMEOUT_MS
 *  \brief Acknowledgement timeout in milliseconds.
 */
#define BR_SERIAL_API_ACK_TIMEOUT_MS  1000//300

/*! \def FRAME_HEADER_LEN
 *  \brief Header lenght + checksum lenght.
 */
#define FRAME_HEADER_LEN              (SOF_LEN + HEADER_LEN + CHECKSUM_LEN)

/*! \def BR_GEN_COM_DATA_LEN_MAX
 *  \brief Maximum data lenght in a frame.
 */
#define BR_GEN_COM_DATA_LEN_MAX       (BR_BUF_LEN_MAX - FRAME_HEADER_LEN)

/*! \def CALC_FRAME_LEN
 *  \brief Calculate actual frame lenght.
 */
#define CALC_FRAME_LEN(payload_len)   (payload_len + FRAME_HEADER_LEN)

/*! \def GET_FRAME_LEN
 *  \brief Calculate frame lenght from a pointer to a frame.
 */
#define GET_FRAME_LEN(framePtr)       (framePtr[LEN_POS] + SOF_LEN + CHECKSUM_LEN)

/*! \def GET_PAYLOAD_LEN
 *  \brief Calculate payload lenght from a pointer to a frame.
 */
#define GET_PAYLOAD_LEN(framePtr)     (framePtr[LEN_POS] > HEADER_LEN ? (framePtr[LEN_POS] - HEADER_LEN) : 0)

/*! \def IS_VALID_FRAME
 *  \brief Check for a valid frame.
 */
#define IS_VALID_FRAME(framePtr)      (framePtr[SOF_POS] == SOF)

/*! \def TX_RETRY_NUMB
 *  \brief Number of data re-transmitting.
 */
#define TX_RETRY_NUMB                  3

#define SERIAL_API_PROCESS_ACTIVATION_FLAG                          0x01
//******************************************************************************
//                          TYPEDEF ENUMERATIONS
//******************************************************************************
/**
 * @struct br_interface_frame_t
 * @brief Structure representing a serial interface frame.
 *
 * This frame includes the start-of-frame marker, length, type, command, and payload.
 *
 *  \var br_interface_frame_t::sof
 *  Start Of Frame marker.
 *  \var br_interface_frame_t::len
 *  Total length of the frame.
 *  \var br_interface_frame_t::type
 *  Frame type identifier.
 *  \var br_interface_frame_t::cmd
 *  Command identifier.
 *  \var br_interface_frame_t::payload
 *  Frame payload.
 */
// typedef struct __packed {
//   uint8_t sof;
//   uint8_t len;
//   uint8_t type;
//   uint8_t cmd;
//   uint8_t payload[RECEIVE_BUFFER_SIZE];
// } br_interface_frame_t;

/*! \enum br_serial_api_comm_state_t
 *  \brief Enumerates the possible communication states of the Serial API.
 *
 * These states include startup, idle, transmission, frame parsing, and command-related states.
 */
typedef enum {
  stateStartup,          /**< Startup state */
  stateIdle,             /**< Idle state */
  stateACK,              /**< Acknowledgement state */
  stateTxSerial,         /**< Transmitting over serial */
  stateFrameParse,       /**< Frame parsing state */
  stateCallbackTxSerial, /**< Callback transmission state */
  stateCommandTxSerial,  /**< Command transmission state */
  stateAppSuspend        /**< Application suspend state */
} serial_api_comm_state_t;

//******************************************************************************
//                          TYPEDEF ENUMERATIONS
//******************************************************************************
typedef struct {
	bool ack_timeout;
	uint32_t ack_timeout_ms;
	bool ack_needed;
	uint8_t cmd;
	uint8_t type;
	uint8_t recv_len;
	uint8_t buffer[RECEIVE_BUFFER_SIZE];
	bool received;
	bool tx_done;
	uint8_t *tx_framePtr;
	uint8_t tx_retry;
} serial_api_comm_struct_t;

typedef enum {
  CMD_ID_INIT_NCP                          = 0x01, /**< Initialize NCP */
  CMD_ID_917_GET_VERSION                   = 0x02, /**< Get version of SI917 */
  CMD_ID_917_GET_WIFI_STATUS               = 0x03, /**< Get Wi-Fi status */
  CMD_ID_917_REG_NET_ST_EVT                = 0x04, /**< Register network state event */
  CMD_ID_GET_MQTT_INFO                     = 0x05, /**< Get MQTT client information */
  CMD_ID_SET_MQTT_CLIENT_CONFIG            = 0x06, /**< Set MQTT client configuration */
  CMD_ID_SET_MQTT_BROKER_CONFIG            = 0x07, /**< Set MQTT broker configuration */
  CMD_ID_SET_MQTT_CLIENT_LAST_WILL_MESSAGE = 0x08, /**< Set MQTT client last will */
  CMD_ID_SET_MQTT_CLIENT_CREDENTIALS       = 0x09, /**< Set MQTT client credentials */
  CMD_ID_SET_MQTT_CLIENT_ENCRYPTED         = 0x0A, /**< Set encrypted MQTT client */
  CMD_BR_SET_SLEEP_TOPIC                   = 0x0B, /**< Set MQTT sleep topic */
  CMD_ID_MQTT_CONNECT                      = 0x0C, /**< Connect to MQTT broker */
  CMD_ID_MQTT_DISCONNECT                   = 0x0D, /**< Disconnect from MQTT broker */
  CMD_ID_MQTT_PUBLISH                      = 0x0E, /**< Publish MQTT message */
  CMD_ID_MQTT_SUBSCRIBE                    = 0x0F, /**< Subscribe to MQTT topic */
  CMD_ID_MQTT_SUBSCRIBE_EVENT              = 0x10, /**< Subscribe to MQTT event */
  CMD_ID_MQTT_UNSUBSCRIBE                  = 0x11, /**< Unsubscribe from MQTT topic */
  CMD_ID_MQTT_CONNECT_EVENT                = 0x12, /**< MQTT connect event */
  CMD_ID_MQTT_DISCONNECT_EVENT             = 0x13, /**< MQTT disconnect event */
  CMD_ID_MQTT_DNS_RESOLVE_EVENT            = 0x14, /**< MQTT DNS resolve event */
  CMD_ID_MQTT_ERROR_EVENT                  = 0x15, /**< MQTT error event */
  CMD_ID_GET_WIFI_INFO                     = 0x16, /**< Get Wifi info */
  CMD_ID_REG_WIFI_CB_EVT                   = 0x17, /**< Register Wifi callback events */
  CMD_ID_SET_WIFI_SCAN_EVT                 = 0x18, /**< Scan Wifi callback */
  CMD_ID_REG_NET_CONN_EVT                  = 0x19, /**< Connection events callback */
  CMD_ID_REG_NET_IP_EVT                    = 0x1A, /**< IP changed events callback */
  CMD_ID_WIFI_CONNECT                      = 0X1B, /**< Wifi connect */
  CMD_ID_WIFI_DISCONNECT                   = 0X1C, /**< Wifi disconnect */
  CMD_ID_WIFI_CONNECT_PROFILE              = 0X1D, /**< Wifi connect profile */
  CMD_ID_PORT_FILTER                       = 0x1E, /**< Add/Remove port number for filter */
  CMD_ID_SET_DNS                           = 0x1F, /**< Set DNS */
  CMD_ID_GET_DNS                           = 0x20, /**< Get DNS */
  CMD_ID_MDNS_CONFIG_SET                   = 0x21, /**< Set mDNS configuration */
  CMD_ID_MDNS_CONFIG_GET                   = 0x22, /**< Get mDNS configuration */
  CMD_ID_MDNS_SERVICE_SET                  = 0x23, /**< Set mDNS service */
  CMD_ID_MDNS_SERVICE_GET                  = 0x24, /**< Get mDNS service */
  CMD_ID_MDNS_SERVICE_QUERY_SET            = 0x25, /**< Set mDNS service query */
  CMD_ID_MDNS_SERVICE_QUERY_GET            = 0x26, /**< Get mDNS service query */
  CMD_ID_MDNS_INIT                         = 0x27, /**< Initialize mDNS */
  CMD_ID_MDNS_REGISTER_SERVICE             = 0x28, /**< Register mDNS service */
  CMD_ID_MDNS_DISCOVERY_START              = 0x29, /**< Start mDNS service discovery */
  CMD_ID_MDNS_DISCOVERY_STOP               = 0x2A, /**< Stop mDNS service discovery */
  CMD_ID_MDNS_DEINIT                       = 0x2B, /**< Deinitialize mDNS */
  CMD_ID_MDNS_UPDATE_SERVICE_MESSAGE       = 0x2C, /**< Update mDNS service message */
  CMD_ID_MDNS_UNREGISTER_SERVICE           = 0x2D, /**< Unregister mDNS service */
  CMD_ID_FRAGMENT_DATA                     = 0xF0, /**< Fragmented data packet */
  CMD_ID_FRAGMENT_DATA_NCP                 = 0xF1, /**< Fragmented data packet for NCP */
  CMD_ID_REASSEMBLY_COMPLETE               = 0xF2, /**< Reassembly complete notification */
  CMD_ID_UNKNOWN                           = 0xFF /**< Unknown command ID */
} serial_api_cmd_id_t;

static inline char* CMD_NAME(serial_api_cmd_id_t cmd) { 
  switch (cmd) {
    case CMD_ID_INIT_NCP:
      return "INIT NCP";
    case CMD_ID_917_GET_VERSION:
      return "GET NCP VERSION";
    case CMD_ID_917_GET_WIFI_STATUS:
      return "GET WIFI STATUS";
    case CMD_ID_917_REG_NET_ST_EVT: 
      return "REGISTER NET STATUS EVENT";
    case CMD_ID_GET_MQTT_INFO:
      return "GET MQTT INFO";
    case CMD_ID_SET_MQTT_CLIENT_CONFIG:
      return "SET MQTT CLIENT CONFIG";
    case CMD_ID_SET_MQTT_BROKER_CONFIG:
      return "SET MQTT BROKER CONFIG";
    case CMD_ID_SET_MQTT_CLIENT_LAST_WILL_MESSAGE:
      return "SET MQTT CLIENT LAST WILL MESSAGE";
    case CMD_ID_SET_MQTT_CLIENT_CREDENTIALS:
      return "SET MQTT CLIENT CREDENTIALS";
    case CMD_ID_SET_MQTT_CLIENT_ENCRYPTED:
      return "SET MQTT CLIENT ENCRYPTED";
    case CMD_BR_SET_SLEEP_TOPIC:
      return "SET SLEEP TOPIC";
    case CMD_ID_MQTT_CONNECT:
      return "MQTT CONNECT";
    case CMD_ID_MQTT_DISCONNECT:
      return "MQTT DISCONNECT";
    case CMD_ID_MQTT_PUBLISH:
      return "MQTT PUBLISH";
    case CMD_ID_MQTT_SUBSCRIBE:
      return "MQTT SUBSCRIBE";
    case CMD_ID_MQTT_SUBSCRIBE_EVENT:
      return "MQTT SUBSCRIBE EVENT";
    case CMD_ID_MQTT_UNSUBSCRIBE:
      return "MQTT UNSUBSCRIBE";
    case CMD_ID_MQTT_CONNECT_EVENT:
      return "MQTT CONNECT EVENT";
    case CMD_ID_MQTT_DISCONNECT_EVENT:
      return "MQTT DISCONNECT EVENT";
    case CMD_ID_MQTT_DNS_RESOLVE_EVENT:
      return "MQTT DNS RESOLVE EVENT";
    case CMD_ID_MQTT_ERROR_EVENT:
      return "MQTT ERROR EVENT";
    case CMD_ID_GET_WIFI_INFO:
      return "GET WIFI INFO";
    case CMD_ID_REG_WIFI_CB_EVT:
      return "REGISTER WIFI CALLBACK EVENT";
    case CMD_ID_SET_WIFI_SCAN_EVT:
      return "SET WIFI SCAN EVENT";
    case CMD_ID_REG_NET_CONN_EVT:
      return "REGISTER NETWORK CONNECTION EVENT";
    case CMD_ID_REG_NET_IP_EVT:
      return "REGISTER NETWORK IP EVENT";
    case CMD_ID_WIFI_CONNECT:
      return "WIFI CONNECT";
    case CMD_ID_WIFI_DISCONNECT:
      return "WIFI DISCONNECT";
    case CMD_ID_WIFI_CONNECT_PROFILE:
      return "WIFI CONNECT PROFILE";
    case CMD_ID_PORT_FILTER:
      return "PORT FILTER";
    case CMD_ID_SET_DNS:
      return "SET DNS";
    case CMD_ID_GET_DNS:
      return "GET DNS";
    case CMD_ID_MDNS_CONFIG_SET:
      return "MDNS CONFIG SET";
    case CMD_ID_MDNS_CONFIG_GET:
      return "MDNS CONFIG GET";
    case CMD_ID_MDNS_SERVICE_SET:
      return "MDNS SERVICE SET";
    case CMD_ID_MDNS_SERVICE_GET:
      return "MDNS SERVICE GET";
    case CMD_ID_MDNS_SERVICE_QUERY_SET:
      return "MDNS SERVICE QUERY SET";
    case CMD_ID_MDNS_SERVICE_QUERY_GET:
      return "MDNS SERVICE QUERY GET";
    case CMD_ID_MDNS_INIT:
      return "MDNS INIT";
    case CMD_ID_MDNS_REGISTER_SERVICE:
      return "MDNS REGISTER SERVICE";
    case CMD_ID_MDNS_DISCOVERY_START:
      return "MDNS DISCOVERY START";
    case CMD_ID_MDNS_DISCOVERY_STOP:
      return "MDNS DISCOVERY STOP";
    case CMD_ID_MDNS_DEINIT:  
      return "MDNS DEINIT";
    case CMD_ID_MDNS_UPDATE_SERVICE_MESSAGE:
      return "MDNS UPDATE SERVICE MESSAGE";
    case CMD_ID_MDNS_UNREGISTER_SERVICE:  
      return "MDNS UNREGISTER SERVICE";
    case CMD_ID_FRAGMENT_DATA:
      return "FRAGMENT DATA";
    case CMD_ID_FRAGMENT_DATA_NCP:
      return "FRAGMENT DATA NCP";
    case CMD_ID_REASSEMBLY_COMPLETE:
      return "REASSEMBLY COMPLETE";
    default: 
      return "UNKNOWN_CMD";
  }
}

void serial_api_process_data(const char *thread_name, const uint8_t *buf);
void serial_api_init(void);
void serial_api_handler(const char* thread_name);
void serial_api_respone(uint8_t cmd, uint8_t *pData, uint8_t len);
void serial_api_request(uint8_t cmd, uint8_t *pData, uint8_t len);
bool serial_api_queue_send(uint8_t cmd, uint8_t type, uint8_t *pbuf, uint8_t len);
void serial_api_respone_st(uint8_t ret);
cmd_ret_t serial_api_send_callback(uint8_t cmd, uint8_t *pData, uint8_t len);
uint8_t serial_api_process_command(uint8_t cmd_id, const uint8_t *buffer, uint8_t buffer_size, const void *data_convert);

#endif // SERIAL_API_H
