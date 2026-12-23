#include "wifi.h"
#include "serial_api.h"
#include "cmd_handlers.h"
#include "sdio.h"
#include "sl_sleeptimer.h"

extern osMessageQueueId_t serial_log_queue;
extern bool is_wifi_connected;

cmd_ret_t cmd_activate_callback(const uint8_t cmd, bool en);

DEFINE_CMD(CMD_ID_SET_WIFI_SCAN_EVT) {
    sl_status_t st;

    if (len != 0) {
        // First element of data determines callback activated or deactivated
        if (CMD_CB_REGISTERED(cmd_data)) {
            // Activate cmd callback
            cmd_activate_callback(CMD_ID_SET_WIFI_SCAN_EVT, true);
            st = wifi_scan_callback_register();
            if ((SL_STATUS_OK == st) || (SL_STATUS_IN_PROGRESS == st)) {
            } else {
                serial_api_respone_st(CMD_RET_ERROR);
            }
        } else {
            cmd_activate_callback(CMD_ID_SET_WIFI_SCAN_EVT, false);
            st = wifi_scan_callback_unregister();
            if (SL_STATUS_OK == st) {
                serial_api_respone_st(CMD_RET_OK);
            } else {
                serial_api_respone_st(CMD_RET_ERROR);
            }
        }
    } else {
        serial_api_respone_st(CMD_RET_ERROR);
    }
}

DEFINE_CMD(CMD_ID_REG_NET_CONN_EVT) {
    if (len != 0) {
        // First element of data determines callback activated or deactivated
        if (CMD_CB_REGISTERED(cmd_data)) {

            if (CMD_RET_OK == cmd_activate_callback(CMD_ID_REG_NET_CONN_EVT, true)) {
                serial_api_respone_st(CMD_RET_OK);
                if (is_wifi_connected) {
                    LOG(WIFI_PREFIX " Current status: Connected");
                } else {
                    LOG(WIFI_PREFIX " Current status: Disconnected");
                }
            } else {
                serial_api_respone_st(CMD_RET_ERROR);
            }
        } else {
            // De-Activate cmd callback
            cmd_activate_callback(CMD_ID_REG_NET_CONN_EVT, false);
            if (CMD_RET_OK == cmd_activate_callback(CMD_ID_REG_NET_CONN_EVT, false))
                serial_api_respone_st(CMD_RET_OK);
            else 
                serial_api_respone_st(CMD_RET_ERROR);
        }
    } else {
        serial_api_respone_st(CMD_RET_ERROR);
    }
}

DEFINE_CMD(CMD_ID_REG_NET_IP_EVT) {
    if (len != 0) {
        if (CMD_CB_REGISTERED(cmd_data)) {
            if (CMD_RET_OK == cmd_activate_callback(CMD_ID_REG_NET_IP_EVT, true))
                serial_api_respone_st(CMD_RET_OK);
            else 
                serial_api_respone_st(CMD_RET_ERROR);
        } else {
            if (CMD_RET_OK == cmd_activate_callback(CMD_ID_REG_NET_IP_EVT, false))
                serial_api_respone_st(CMD_RET_OK);
            else
                serial_api_respone_st(CMD_RET_ERROR);
        }
    } else {
        serial_api_respone_st(CMD_RET_ERROR);
    }
}

DEFINE_CMD(CMD_ID_WIFI_CONNECT) {
    wifi_connect_handler(cmd_data, len);
}

DEFINE_CMD(CMD_ID_WIFI_DISCONNECT) {
    wifi_disconnect_handler();
}

BEGIN_CMD
ADD_CMD(CMD_ID_SET_WIFI_SCAN_EVT)
ADD_CMD(CMD_ID_REG_NET_CONN_EVT)
ADD_CMD(CMD_ID_REG_NET_IP_EVT)
ADD_CMD(CMD_ID_WIFI_CONNECT)
ADD_CMD(CMD_ID_WIFI_DISCONNECT)
END_CMD

cmd_ret_t cmd_dispatch(const uint8_t cmd, const uint8_t *data, const uint8_t len) {
    for (uint8_t iter = 0; iter < SIZEOF_CMD; iter++) {
        if (cmd == cmd_handler_map[iter].cmd) {
            cmd_handler_map[iter].pHandler(data, len);
            return CMD_RET_OK;
        }
    }
    return CMD_RET_UNSUPPORTED;
}

cmd_ret_t cmd_activate_callback(const uint8_t cmd, bool en) {
    for (uint8_t iter = 0; iter < SIZEOF_CMD; iter++) {
        if (cmd == cmd_handler_map[iter].cmd) {
            *cmd_handler_map[iter].pCb_act = en;
            return CMD_RET_OK;
        }
    }
    return CMD_RET_UNSUPPORTED;
}

cmd_ret_t cmd_callback_activated(const uint8_t cmd, bool *en) {
    for (uint8_t iter = 0; iter < SIZEOF_CMD; iter++) {
        if (cmd == cmd_handler_map[iter].cmd) {
            *en = *cmd_handler_map[iter].pCb_act;
            return CMD_RET_OK;
        }
    }

    return CMD_RET_UNSUPPORTED;
}

cmd_ret_t cmd_set_cmd_mainFunc(const uint8_t cmd, cmd_main_func_t pMain) {
    for (uint8_t iter = 0; iter < SIZEOF_CMD; iter++) {
        if (cmd == cmd_handler_map[iter].cmd) {
            *cmd_handler_map[iter].pMain_ptr = pMain;
            return CMD_RET_OK;
        }
    }
    return CMD_RET_UNSUPPORTED;
}

void cmd_handler(void) {
    for (uint8_t iter = 0; iter < SIZEOF_CMD; iter++) {
        if (*cmd_handler_map[iter].pMain_ptr != NULL) {
            (*cmd_handler_map[iter].pMain_ptr)();
        }
    }
}