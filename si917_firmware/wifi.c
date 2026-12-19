#include "wifi.h"
#include "sdio.h"
#include "sl_core.h"
#include "serial_api/serial_api.h"
#include "ioctl_t31.h"
// #define SL_SI91X_FW_FALLBACK
#include "sl_si91x_fw_fallback.h"

//******************************************************************************
//                                 DEFINES
//******************************************************************************
#define WIFI_ERROR_LOG                  1

#if WIFI_ERROR_LOG
#define WIFI_ERR_PREFIX                 "\r\n[WIFI ERROR   ]: "
#define WIFI_ERR_LOG(fmt, ...)          LOG(WIFI_ERR_PREFIX fmt, ##__VA_ARGS__)
#else 
#define WIFI_ERR_LOG(...)
#endif

/// Scanning macros
/** @brief WiFi disconnected state constant. */
#define SL_WLAN_STATE_DISCONNECTED      0
/** @brief WiFi connected state constant. */
#define SL_WLAN_STATE_CONNECTED         1
/** @brief Timeout for WiFi scan in milliseconds. */
#define WIFI_SCAN_TIMEOUT               50000
/** @brief Advanced scan threshold (RSSI value). */
#define ADV_SCAN_THRESHOLD              -40
/** @brief Advanced RSSI tolerance threshold. */
#define ADV_RSSI_TOLERANCE_THRESHOLD    5
/** @brief Duration of active scanning (in seconds). */
#define ADV_ACTIVE_SCAN_DURATION        30
/** @brief Duration of passive scanning (in seconds). */
#define ADV_PASSIVE_SCAN_DURATION       20
/** @brief Enables multiprobe scanning. */
#define ADV_MULTIPROBE                  1
/** @brief Periodicity for advanced scanning (in seconds). */
#define ADV_SCAN_PERIODICITY            10
/** @brief Broadcast drop threshold (in milliseconds). */
#define BROADCAST_DROP_THRESHOLD        5000
/** @brief Constant for broadcast in TIM. */
#define BROADCAST_IN_TIM                1
/** @brief Time until next broadcast command (in seconds). */
#define BROADCAST_TIM_TILL_NEXT_COMMAND 1
/** @brief Enable flag for instant scanning. */
#define ENABLE_INSTANT_SCAN             1
/** @brief Roaming signal threshold. */
#define ROAMING_THRESHOLD               -50
/** @brief Delta change trigger value for roaming. */
#define ROAMING_TRIGGER_DELTA_CHANGE    5
/** @brief Timeout for WiFi connection in milliseconds. */
#define SL_WIFI_CONNECT_TIMEOUT         25000//10000
/** @brief Number of WiFi connection retry attempts. */
#define SL_WIFI_RETRY_CONNECT           5

#define ETH_HEADER_LEN                  14
#define IP_HEADER_LEN                   20
#define ICMP_HEADER_LEN                 8
//******************************************************************************
//                                 GLOBAL VARIABLES
//******************************************************************************
static const sl_wifi_device_configuration_t config = {
  .boot_option = LOAD_NWP_FW,
  .mac_address = NULL,
  .band        = SL_SI91X_WIFI_BAND_2_4GHZ,
  .region_code = US,
  .boot_config = {  .oper_mode = SL_SI91X_CLIENT_MODE,
                    .coex_mode = SL_SI91X_WLAN_ONLY_MODE,
                    // .feature_bit_map            = RSI_FEATURE_BIT_MAP,
                    .feature_bit_map = (SL_WIFI_FEAT_SECURITY_OPEN | SL_WIFI_FEAT_AGGREGATION | SL_WIFI_FEAT_WPS_DISABLE),
                    // .tcp_ip_feature_bit_map = (SL_SI91X_TCP_IP_FEAT_BYPASS | SL_SI91X_TCP_IP_FEAT_EXTENSION_VALID),
                    .tcp_ip_feature_bit_map = (SL_SI91X_TCP_IP_FEAT_DNS_CLIENT
                                               | SL_SI91X_TCP_IP_FEAT_ICMP
                                               | SL_SI91X_TCP_IP_FEAT_EXTENSION_VALID
                                               | SL_SI91X_TCP_IP_FEAT_SSL
                                               | SL_SI91X_TCP_IP_FEAT_SINGLE_SSL_SOCKET
                                               | SL_SI91X_TCP_IP_FEAT_MDNSD
                                               | SL_SI91X_TCP_IP_FEAT_DHCPV4_CLIENT
                                               | SL_SI91X_TCP_IP_FEAT_BYPASS),
                    .custom_feature_bit_map = (SL_SI91X_CUSTOM_FEAT_EXTENTION_VALID
                                               | SL_SI91X_CUSTOM_FEAT_SOC_CLK_CONFIG_160MHZ),
                    .ext_custom_feature_bit_map = (SL_SI91X_EXT_FEAT_XTAL_CLK
                                                   | SL_SI91X_EXT_FEAT_FRONT_END_SWITCH_PINS_ULP_GPIO_4_5_0
                                                   | SL_SI91X_EXT_FEAT_BT_CUSTOM_FEAT_ENABLE
                                                   | SL_SI91X_EXT_FEAT_352K_M4SS_320K),
                    .bt_feature_bit_map = (SL_SI91X_BT_RF_TYPE | SL_SI91X_ENABLE_BLE_PROTOCOL),
                    .ext_tcp_ip_feature_bit_map = (SL_SI91X_CONFIG_FEAT_EXTENTION_VALID
                                                   | SL_SI91X_EXT_TCP_IP_WINDOW_DIV
                                                   | SL_SI91X_EXT_TCP_IP_WAIT_FOR_SOCKET_CLOSE
                                                   | SL_SI91X_EXT_TCP_IP_WINDOW_SCALING
                                                   | SL_SI91X_EXT_TCP_IP_TOTAL_SELECTS(10)
                                                   // | SL_SI91X_EXT_TCP_IP_FEAT_SSL_THREE_SOCKETS
                                                //    | SL_SI91X_EXT_TCP_IP_DUAL_MODE_ENABLE
                                                   | SL_SI91X_EXT_TCP_IP_FEAT_SSL_MEMORY_CLOUD
                                                   | SL_SI91X_EXT_EMB_MQTT_ENABLE),
                    .ble_feature_bit_map     = 0,
                    .ble_ext_feature_bit_map = 0,
                    .config_feature_bit_map = (SL_SI91X_FEAT_SLEEP_GPIO_SEL_BITMAP
                                                 | SL_SI91X_ENABLE_ENHANCED_MAX_PSP) }
};

static sl_wifi_scan_configuration_t scan_config = {0};

/** @brief Flag indicating if the Wi-Fi scan results have been completely processed. */
volatile bool scan_complete = false;
/** @brief Holds the status of the Wi-Fi scan callback. */
volatile sl_status_t wifi_scan_callback_status = SL_STATUS_OK;
/** @brief Flag indicating if Wi-Fi scan results are available. */
static bool wifi_scan_done = false;
/** @brief WiFi credential structure. Stores the WiFi credentials (SSID and PSK) for connecting to a network. */
static wifi_credential_t wifi_credential = {0};
/** @brief Variable storing the most recent Wi-Fi event. */
static sl_wifi_event_t s_event;
/** @brief Length of the data associated with the most recent Wi-Fi event. */
static uint32_t s_data_length;
/** @brief Pointer to the data associated with the most recent Wi-Fi event. */
static void *s_data;
/** @brief Flag indicating that a Wi-Fi callback event has been received. */
static bool wifi_callback_status = false;
/** @brief Pointer to the Wi-Fi scan results. */
sl_wifi_scan_result_t *scan_result = NULL;
/** @brief Flag indicating whether Wi-Fi is currently connected. */
volatile bool is_wifi_connected = false;

static wifi_info_t wifi_info_res = {0};
//******************************************************************************
//                                 EXTERN VARIABLES
//******************************************************************************
extern uint8_t host_response_buffer[2048];
extern osSemaphoreId_t wifi_init_done_sem;
extern osSemaphoreId_t uplink_sem;
extern sl_mac_address_t mac;
extern osMessageQueueId_t serial_log_queue;
extern osThreadId_t serial_api_thread_id;
extern osEventFlagsId_t reconnect_wifi;
extern bool is_trigger_wifi_connect;
extern bool ready_to_receive_downlink;
extern uint8_t broadcast_mac[6];
//******************************************************************************
//                                 STATIC FUNCTION
//******************************************************************************
static sl_status_t wifi_scan_callback(sl_wifi_event_t event,
                                      sl_status_t status_code,
                                      sl_wifi_scan_result_t *data,
                                      uint32_t data_length,
                                      void *optional_arg);
sl_status_t wifi_join_handler(sl_wifi_event_t event,
                              sl_status_t status_code,
                              void *data,
                              uint32_t data_length,
                              void *optional_arg);
static sl_status_t wifi_network_event_handler(sl_net_event_t event, 
                                              sl_status_t status, 
                                              void *data, 
                                              uint32_t data_length);                
static void cmd_wifi_scan_main(void);

static uint16_t compute_checksum(const uint8_t *data, uint16_t length);
//******************************************************************************
//                                 GLOBAL FUNCTION
//******************************************************************************
void wifi_init(void *argument) {
    (void)argument;

    sl_status_t status;
    sl_wifi_advanced_scan_configuration_t advanced_scan_configuration = { 0 };
    const char *thread_name = osThreadGetName(osThreadGetId());

    // Need when wifi_init failed and return 0x16056
    // status = sl_si91x_select_default_nwp_fw(0); // 0 = Slot-A
    // if (status != SL_STATUS_OK) {
    //     WIFI_ERR_LOG("\r\n Failed to select default NWP firmware: %d\r\n", (int16_t)status);
    //     osThreadExit();
    // }

    status = sl_net_init(SL_NET_WIFI_CLIENT_INTERFACE, &config, NULL, wifi_network_event_handler);
    if (status != SL_STATUS_OK) {
        WIFI_ERR_LOG("Wi-Fi Network Initialization Failed with status: 0x%lx", status);
        osThreadExit();
    }

    sl_wifi_advanced_client_configuration_t adv_config = {
        .max_retry_attempts      = 1,
        .scan_interval           = 0,
        .beacon_missed_count     = 10,
        .first_time_retry_enable = 0,
    };
    status = sl_wifi_set_advanced_client_configuration(SL_WIFI_CLIENT_INTERFACE, &adv_config);

    // Get MAC
    status = sl_wifi_get_mac_address(SL_WIFI_CLIENT_INTERFACE, &mac);
    if (status != SL_STATUS_OK) {
        WIFI_ERR_LOG("Failed to get MAC address, status: 0x%lx", status);
        osThreadExit();
    }

    advanced_scan_configuration.active_channel_time  = ADV_ACTIVE_SCAN_DURATION;
    advanced_scan_configuration.passive_channel_time = ADV_PASSIVE_SCAN_DURATION;
    advanced_scan_configuration.trigger_level        = ADV_SCAN_THRESHOLD;
    advanced_scan_configuration.trigger_level_change = ADV_RSSI_TOLERANCE_THRESHOLD;
    advanced_scan_configuration.enable_multi_probe   = ADV_MULTIPROBE;
    advanced_scan_configuration.enable_instant_scan  = ENABLE_INSTANT_SCAN;

    status = sl_wifi_set_advanced_scan_configuration(&advanced_scan_configuration);
    if (status != SL_STATUS_OK) {
        WIFI_ERR_LOG("sl_wifi_set_advanced_scan_configuration failed with status %lx", status);
        return;
    }

    scan_config.type = SL_WIFI_SCAN_TYPE_ADV_SCAN;
    scan_config.periodic_scan_interval = ADV_SCAN_PERIODICITY;
    if (sl_wifi_set_scan_callback_v2(wifi_scan_callback, NULL) != SL_STATUS_OK)
        goto error;

    if (sl_wifi_set_callback_v2(SL_WIFI_JOIN_EVENTS, wifi_join_handler, NULL) != SL_STATUS_OK)
        goto error;

    if (sl_wifi_set_callback_v2(SL_WIFI_CLIENT_DISCONNECTED_EVENTS, wifi_disconnect_callback, NULL) != SL_STATUS_OK)
        goto error;

    LOG("\r\n[%s]: Wi-Fi Callbacks Registered", thread_name);
    LOG("\r\n[%s]: Wi-Fi Initialization Successful", thread_name);
    osSemaphoreRelease(wifi_init_done_sem);
    osSemaphoreRelease(wifi_init_done_sem);
    osSemaphoreRelease(wifi_init_done_sem);
    osThreadExit();
    
error:
    WIFI_ERR_LOG("Wi-Fi Callback Registration Failed");
    osThreadExit();
}

sl_status_t wifi_scan_callback_register(void) {
    sl_status_t st;
    sl_wifi_interface_info_t wifi_info;

    st = sl_wifi_get_interface_info(SL_WIFI_CLIENT_INTERFACE, &wifi_info);
    if (SL_STATUS_OK != st) {
        return st;
    }

    if (CMD_RET_OK != cmd_set_cmd_mainFunc(CMD_ID_SET_WIFI_SCAN_EVT, cmd_wifi_scan_main)) {
        st = SL_STATUS_FAIL;
    }
    LOG(WIFI_PREFIX " WLAN State: %s", wifi_info.wlan_state ? "Up" : "Down");
    if (wifi_info.wlan_state)
        st = sl_wifi_start_scan(SL_WIFI_2_4GHZ_INTERFACE, NULL, &scan_config);
    else
        st = sl_wifi_start_scan(SL_WIFI_2_4GHZ_INTERFACE, NULL, &default_wifi_scan_configuration);

    if ((SL_STATUS_OK != st) && (SL_STATUS_IN_PROGRESS != st))
        return st;
    else
        serial_api_respone_st(CMD_RET_OK);

    if (SL_STATUS_IN_PROGRESS == st) 
        LOG(WIFI_PREFIX " Scanning...");

    return st;
}

sl_status_t wifi_scan_callback_unregister(void) {
    // Set to NULL to ignore this main process execution from cmd handler
    if (CMD_RET_OK == cmd_set_cmd_mainFunc(CMD_ID_SET_WIFI_SCAN_EVT, NULL)) {
        return SL_STATUS_OK;
    }
  return SL_STATUS_FAIL;
}

void wifi_connect_handler(const uint8_t* cmd_data, const uint8_t len) {
    cmd_ret_t ret_st = CMD_RET_ERROR;
    uint32_t converted_len = 0;

    memset(&wifi_credential, 0, sizeof(wifi_credential_t));
    if (len > 0) {
        converted_len = serial_api_process_command(CMD_ID_WIFI_CONNECT, cmd_data, len, (void *)&wifi_credential);
        if (converted_len != 0) {
            ret_st = CMD_RET_OK;
            LOG(WIFI_PREFIX " Get connect request to AP info: SSID: %s | PSK: %s", wifi_credential.ssid, wifi_credential.psk);
            is_trigger_wifi_connect = true;
        }
    }
    serial_api_respone_st((uint8_t)ret_st);
}

void wifi_connect(void) {
    cmd_ret_t ret_st = CMD_RET_ERROR;
    sl_status_t status;

    if (wifi_credential.ssid == NULL || wifi_credential.psk == NULL)
        return;

    LOG(WIFI_PREFIX " Connecting to SSID: %s | PSK : %s | Security type: %d", wifi_credential.ssid, wifi_credential.psk, wifi_credential.security);

    status = wifi_connect_with_network_info(&wifi_credential, true);
    if (status != SL_STATUS_OK)
        WIFI_ERR_LOG("Failed to connect to Wi-Fi network: 0x%lx", status);
    
    serial_api_send_callback(CMD_ID_WIFI_CONNECT, &ret_st, sizeof(ret_st));

    if ((wifi_credential.ssid != NULL) && (wifi_credential.psk != NULL)) {
        free(wifi_credential.ssid);
        free(wifi_credential.psk);
    }
}

sl_status_t wifi_connect_with_network_info(wifi_credential_t *credential, bool is_send_event_callback) {
    sl_status_t status = SL_STATUS_OK;
    bool cmd_act = false;

    if (is_wifi_connected) {
        // Disconnect current Wi‑Fi connection
        status = sl_wifi_disconnect(SL_WIFI_CLIENT_INTERFACE);
        LOG("\r\nsl_wifi_disconnect status %lx\n", status);
        if (status == SL_STATUS_OK) {
            LOG(WIFI_PREFIX " Disconnect to %s\n", wifi_credential.ssid);
        } else if (status == SL_STATUS_OK){
            WIFI_ERR_LOG("Failed to disconnect from current Wi-Fi network\n");
        }
    }
    // Check credential
    sl_wifi_credential_id_t id;
    sl_status_t cred_status = SL_STATUS_OK;

    if (credential->security == SL_WIFI_OPEN) {
        id = SL_NET_NO_CREDENTIAL_ID;
    } else {
        // Handle PSK-based security (WPA, WPA2, WPA3, etc.)
        id = SL_NET_DEFAULT_WIFI_CLIENT_CREDENTIAL_ID;
        cred_status = sl_net_set_credential(id, SL_NET_WIFI_PSK, credential->psk, strlen((char *)credential->psk));
    }

    if (credential->security == SL_WIFI_OPEN || cred_status == SL_STATUS_OK) {
        sl_net_wifi_client_profile_t profile;
        status = sl_net_get_profile(SL_NET_WIFI_CLIENT_INTERFACE, SL_NET_DEFAULT_WIFI_CLIENT_PROFILE_ID, &profile);

        // Set the SSID in the profile
        profile.config.ssid.length = (uint8_t)strlen((char *)credential->ssid);
        memcpy(profile.config.ssid.value, credential->ssid, profile.config.ssid.length);
        // Set the security type in the profile
        if ( profile.config.security != credential->security) {
            status = sl_wifi_clear_mfp_mode();
            profile.config.security = (sl_wifi_security_t)credential->security;
            profile.config.credential_id = id;
        }

        status = sl_net_set_profile(SL_NET_WIFI_CLIENT_INTERFACE, SL_NET_DEFAULT_WIFI_CLIENT_PROFILE_ID, &profile);
        // printf("sl_net_set_profile status %lx\n", status);

        sl_wifi_client_configuration_t access_point = { 0 };
        access_point.ssid.length                    = strlen((char *)credential->ssid);
        memcpy(access_point.ssid.value, credential->ssid, access_point.ssid.length);
        access_point.security      = credential->security;
        access_point.encryption    = 0;
        access_point.credential_id = id;
        // Start join
        status = SL_STATUS_FAIL;
        uint8_t retry_join_wifi = SL_WIFI_RETRY_CONNECT;
        while (status != SL_STATUS_OK && retry_join_wifi > 0) {
            retry_join_wifi--;
            status = sl_wifi_connect(SL_WIFI_CLIENT_2_4GHZ_INTERFACE, &access_point, SL_WIFI_CONNECT_TIMEOUT);
        }
        if (status == SL_STATUS_OK) {
                    // profile.ip.type      = SL_IPV4;
                    // profile.ip.mode      = SL_IP_MANAGEMENT_DHCP;
                    // profile.ip.host_name = NULL;
                    // status = sl_si91x_configure_ip_address(&profile.ip, SL_SI91X_WIFI_CLIENT_VAP_ID);

            status = sl_net_set_profile(SL_NET_WIFI_CLIENT_INTERFACE, SL_NET_DEFAULT_WIFI_CLIENT_PROFILE_ID, &profile);
            LOG(WIFI_PREFIX " Wi-Fi connected");
            is_wifi_connected = true;
            ready_to_receive_downlink = true;
        } else {
            is_wifi_connected = false;
        }

        cmd_callback_activated(CMD_ID_REG_NET_CONN_EVT, &cmd_act);
        if (cmd_act && is_send_event_callback) {
            serial_api_send_callback(CMD_ID_REG_NET_CONN_EVT, (uint8_t *)&is_wifi_connected, sizeof(is_wifi_connected));
        }
    }
    return status;
}

void wifi_info_handler(void) {
    sl_status_t status;
    sl_wifi_interface_info_t info = {0};
    sl_net_wifi_client_profile_t profile = {0};

    if (!is_wifi_connected) {
        LOG(WIFI_PREFIX " Not connected to any Wi-Fi network");
        memset(&wifi_info_res, 0, sizeof(wifi_info_t));
        serial_api_respone(CMD_ID_GET_WIFI_INFO, (uint8_t *)&wifi_info_res, sizeof(wifi_info_res));
        return;
    }

    if (sl_net_get_profile(SL_NET_WIFI_CLIENT_INTERFACE, SL_NET_DEFAULT_WIFI_CLIENT_PROFILE_ID, &profile) != SL_STATUS_OK) {
        WIFI_ERR_LOG("Failed to get AP information");
        memset(&wifi_info_res.ip, 0, sizeof(wifi_info_res.ip));
        wifi_info_res.security = SL_WIFI_SECURITY_UNKNOWN;
    } else {
        memcpy(&wifi_info_res.ip.ipv4, &profile.ip.ip.v4, sizeof(sl_net_ipv4_setting_t));
        memcpy(&wifi_info_res.ip.ipv6, &profile.ip.ip.v6, sizeof(sl_net_ipv6_setting_t));
        wifi_info_res.security = profile.config.security;
    }

    status = sl_wifi_get_interface_info(SL_WIFI_CLIENT_INTERFACE, &info);
    if (SL_STATUS_OK == status) {
        wifi_info_res.connection_status = (uint8_t)info.wlan_state;
        if (info.wlan_state) {
            memcpy(wifi_info_res.ssid, info.ssid, sizeof(wifi_info_res.ssid));
            memcpy(wifi_info_res.bssid, info.bssid, 6);
            memcpy(&wifi_info_res.ip.ipv4, &profile.ip.ip.v4, sizeof(sl_net_ipv4_setting_t));
            memcpy(&wifi_info_res.ip.ipv6, &profile.ip.ip.v6, sizeof(sl_net_ipv6_setting_t));
            wifi_info_res.type = profile.ip.type;
        } else {
            memset(wifi_info_res.bssid, 0, sizeof(wifi_info_res.bssid));
            memset(&wifi_info_res.ip, 0, sizeof(wifi_info_res.ip));
            wifi_info_res.type = SL_INVALID_IP;
            wifi_info_res.security = SL_WIFI_SECURITY_UNKNOWN;
        }
    }

#if WIFI_DEBUG
    LOG("\r\n" WIFI_PREFIX " ------------ Wi-Fi information ------------");
    LOG(WIFI_PREFIX " Network state: %s", info.wlan_state ? "Connected" : "Disconnected");
    LOG(WIFI_PREFIX " Gateway information ");
    LOG(WIFI_PREFIX " SSID: %s", wifi_info_res.ssid);
    LOG(WIFI_PREFIX " MAC: %02x:%02x:%02x:%02x:%02x:%02x", MAC_EXP(wifi_info_res.bssid));
    LOG(WIFI_PREFIX " IP address: %d.%d.%d.%d", ADDR_EXP(wifi_info_res.ip.ipv4.ip_address.bytes));
    LOG(WIFI_PREFIX " Gateway IP address: %d.%d.%d.%d", ADDR_EXP(wifi_info_res.ip.ipv4.gateway.bytes));
    LOG(WIFI_PREFIX " Subnet Mask: %d.%d.%d.%d", ADDR_EXP(wifi_info_res.ip.ipv4.netmask.bytes));
    LOG(WIFI_PREFIX " -------------------------------------------\r\n");
#endif
    serial_api_respone(CMD_ID_GET_WIFI_INFO, (uint8_t *)&wifi_info_res, sizeof(wifi_info_res));
}

void wifi_disconnect_handler(void) {
    sl_status_t status;

    status = sl_wifi_disconnect(SL_WIFI_CLIENT_INTERFACE);
    if (status == SL_STATUS_OK) {
        LOG(WIFI_PREFIX " Successfully disconnected from current Wi-Fi network.\n");
        serial_api_respone_st(CMD_RET_OK);
    } else {
        LOG(WIFI_PREFIX " Failed to disconnect from Wi-Fi network: %lx\n", status);
        serial_api_respone_st(CMD_RET_ERROR);
    }
}

sl_status_t wifi_disconnect_callback(sl_wifi_event_t event, sl_status_t status_code, void *data, uint32_t data_length, void *optional_arg) {
    (void)status_code;
    (void)optional_arg;
    sl_status_t st = SL_STATUS_OK;
    bool cmd_act;

    if (SL_WIFI_CHECK_IF_EVENT_FAILED(event)) {
        st = *(sl_status_t *)data;
        LOG(WIFI_PREFIX " Wifi Cb event fail: 0x%04x\r\n", (int)st);
        return SL_STATUS_FAIL;
    }

    is_wifi_connected = false;
    cmd_callback_activated(CMD_ID_REG_WIFI_CB_EVT, &cmd_act);
    if (cmd_act) {
        s_event = event;
        s_data = data;
        s_data_length = data_length;
        wifi_callback_status = true;
        osThreadFlagsSet(serial_api_thread_id, SERIAL_API_PROCESS_ACTIVATION_FLAG);
    }

    LOG(WIFI_PREFIX " Wifi event Called back: 0x%04x\r\n", (int)event);
    return st;
}

uint8_t wifi_convert_buffer_to_wifi_credential(const uint8_t *buf, uint8_t buf_len, wifi_credential_t *credential) {
    uint8_t pos = 0;

    if (buf == NULL || credential == NULL) {
        return 0;
    }
    if (buf_len < 2) {
        return 0;
    }

    // Read SSID length.
    uint8_t ssid_len = buf[pos++];
    if (ssid_len == 0 || (pos + ssid_len) > buf_len) {
        return 0;
    }
    credential->ssid_len = ssid_len;
    credential->ssid = malloc(ssid_len + 1);
    if (credential->ssid == NULL) {
        return 0;
    }
    memcpy(credential->ssid, &buf[pos], ssid_len);
    credential->ssid[ssid_len] = '\0';
    pos += ssid_len;

    // Ensure there's a byte for password length.
    if (pos >= buf_len) {
        free(credential->ssid);
        return 0;
    }

    // Read Password length.
    uint8_t psk_len = buf[pos++];
    if (psk_len == 0 || (pos + psk_len) > buf_len) {
        free(credential->ssid);
        return 0;
    }
    credential->psk_len = psk_len;
    credential->psk = malloc(psk_len + 1);
    if (credential->psk == NULL) {
        free(credential->ssid);
        return 0;
    }
    memcpy(credential->psk, &buf[pos], psk_len);
    credential->psk[psk_len] = '\0';
    pos += psk_len;

    //Security type
    if (pos < buf_len) {
        credential->security = (sl_wifi_security_t)(buf[pos] << 8) + (sl_wifi_security_t)buf[pos + 1];
        pos += 2;
    }

    return pos;
}

void wifi_get_port_from_ip_pkg(const uint8_t *packet, uint16_t length, uint16_t *src_port, uint16_t *dst_port) {
    (void)src_port;
    (void)dst_port;

    // Minimum length for Ethernet + IPv4 + TCP/UDP headers
    if (length < 20 || packet == NULL) {
        WIFI_ERR_LOG("Invalid packet length");
        return;
    }
    if ((packet[0] >> 4) == 4) {
        uint8_t ihl = (packet[0] & 0x0F) * 4; // IHL in bytes
        uint8_t *src_port_ptr = (uint8_t *)(packet + ihl);
        *src_port = (src_port_ptr[0] << 8) | src_port_ptr[1];
        *dst_port = (src_port_ptr[2] << 8) | src_port_ptr[3]; 
    }
}

void wifi_icmp_handle(const uint8_t *pkg, uint16_t length) {
    if (pkg == NULL || length < ETH_HEADER_LEN + IP_HEADER_LEN + ICMP_HEADER_LEN) {
        WIFI_ERR_LOG("Invalid IP packet or length");
        return;
    }

    uint8_t ihl = (pkg[ETH_HEADER_LEN] & 0x0F) * 4; // IHL in bytes
    uint8_t proto = pkg[ETH_HEADER_LEN + 9]; // Protocol field in IPv4 header

    if (pkg[ETH_HEADER_LEN] >> 4 != 4)
        return; // Not an IPv4 packet

    if (proto == 1) { // ICMP
        uint8_t icmp_type = pkg[ETH_HEADER_LEN + ihl]; // ICMP Type field
        if (icmp_type == 8) { // Echo Request
            uint8_t *icmp_echo_reply = malloc(length);
            if (icmp_echo_reply == NULL) {
                WIFI_ERR_LOG("Memory allocation failed");
                return;
            }

            memcpy(icmp_echo_reply, pkg, length);      // Copy entire packet
            memcpy(icmp_echo_reply, pkg + 6, 6);       // Destination MAC
            memcpy(icmp_echo_reply + 6, mac.octet, 6); // Source MAC
            memcpy(icmp_echo_reply + 30, pkg + 26, 4); // Destination IP
            memcpy(icmp_echo_reply + 26, wifi_info_res.ip.ipv4.ip_address.bytes, 4); // Source IP

            // recalculate IP checksum
            /* Clear IP checksum */
            icmp_echo_reply[ETH_HEADER_LEN + 10] = 0;
            icmp_echo_reply[ETH_HEADER_LEN + 11] = 0;
            uint16_t ip_chksum = compute_checksum(&icmp_echo_reply[ETH_HEADER_LEN], ihl);
            icmp_echo_reply[ETH_HEADER_LEN + 10] = ip_chksum >> 8;
            icmp_echo_reply[ETH_HEADER_LEN + 11] = ip_chksum;

            icmp_echo_reply[ETH_HEADER_LEN + ihl] = 0x00; // Set ICMP type to Echo Reply (0x00)

            // recalculate ICMP checksum
            icmp_echo_reply[ETH_HEADER_LEN + ihl + 2] = 0x00;
            icmp_echo_reply[ETH_HEADER_LEN + ihl + 3] = 0x00;
            uint16_t icmp_len    = length - ETH_HEADER_LEN - ihl;
            uint16_t icmp_chksum = compute_checksum(&icmp_echo_reply[ETH_HEADER_LEN + ihl], icmp_len);
            icmp_echo_reply[ETH_HEADER_LEN + ihl + 2] = (icmp_chksum >> 8) & 0xFF;
            icmp_echo_reply[ETH_HEADER_LEN + ihl + 3] = icmp_chksum & 0xFF;

            sl_wifi_send_raw_data_frame(SL_WIFI_CLIENT_INTERFACE, icmp_echo_reply, length);
            free(icmp_echo_reply);
        } else {
            // Drop other types of ICMP packets
        }
    }
}

//******************************************************************************
//                        STATIC FUNCTION DEFINITIONS
//******************************************************************************
static sl_status_t wifi_scan_callback(sl_wifi_event_t event,
                                      sl_status_t status_code,
                                      sl_wifi_scan_result_t *data,
                                      uint32_t data_length,
                                      void *optional_arg) {
    (void)optional_arg;
    sl_status_t st = SL_STATUS_OK;
    bool is_activated;

    if (SL_WIFI_CHECK_IF_EVENT_FAILED(event)) {
        st = *(sl_status_t *)data;
        LOG("\r\nScan event fail: 0x%04x", (int)st);
        return status_code;
    }

    cmd_callback_activated(CMD_ID_SET_WIFI_SCAN_EVT, &is_activated);
    if (is_activated) {
        if (0 != data_length) {
            scan_result = data;
            wifi_scan_done = true;
            osThreadFlagsSet(serial_api_thread_id, SERIAL_API_PROCESS_ACTIVATION_FLAG);
            LOG(WIFI_PREFIX " Scan done");
        }
    }
    return st;
}

static void cmd_wifi_scan_main(void) {
    CORE_DECLARE_IRQ_STATE;
    CORE_ENTER_CRITICAL();
    if (wifi_scan_done) {
        wifi_scan_done = false;
    } else {
        CORE_EXIT_CRITICAL();
        return;
    }
    CORE_EXIT_CRITICAL();

    cmd_ret_t ret;
    char scan_count_str[100];

    if (scan_result->scan_count > CIRCULAR_QUEUE_LEN_MAX) {
        scan_result->scan_count = CIRCULAR_QUEUE_LEN_MAX - 1; // Reserve one slot for "EndOfScan"
    }

#if WIFI_DEBUG
    uint8_t *bssid = NULL;
    LOG(WIFI_PREFIX " Scan Count: %lu", scan_result->scan_count);
    LOG("\r\n\n%-24s %-18s %-20s %-8s %-5s", "SSID", "SECURITY", "BSSID", "CHANNEL", "RSSI");
    LOG("\r\n--------------------------------------------------------------------------------");
    for (uint32_t a = 0; a < scan_result->scan_count; ++a) {
        bssid = (uint8_t *)&scan_result->scan_info[a].bssid;
        LOG("\r\n%-24s %-18s %02x:%02x:%02x:%02x:%02x:%02x %8u %5d",
            scan_result->scan_info[a].ssid,
            wifi_scan_security_to_string(scan_result->scan_info[a].security_mode),
            bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5],
            scan_result->scan_info[a].rf_channel,
            -(int)scan_result->scan_info[a].rssi_val);
    }
    LOG("\r\n");
#endif

    for (uint8_t i = 0; i < scan_result->scan_count; i++) {
        ret = serial_api_send_callback(CMD_ID_SET_WIFI_SCAN_EVT, (uint8_t *)&scan_result->scan_info[i], sizeof(scan_result->scan_info[i]));
        if (CMD_RET_OK != ret)
            break;
    }

    sprintf(scan_count_str, "EndOfScan");
    serial_api_send_callback(CMD_ID_SET_WIFI_SCAN_EVT, (uint8_t *)scan_count_str, strlen((char *)scan_count_str));
}

sl_status_t wifi_join_handler(sl_wifi_event_t event,
                              sl_status_t status_code,
                              void *data,
                              uint32_t data_length,
                              void *optional_arg) {
    UNUSED_PARAMETER(status_code);
    UNUSED_PARAMETER(data);
    UNUSED_PARAMETER(data_length);
    UNUSED_PARAMETER(optional_arg);
    bool cmd_act = false;

    printf("Join callback: 0x%llx\r\n", event);
    if (SL_WIFI_CHECK_IF_EVENT_FAILED(event)) {
        osEventFlagsSet(reconnect_wifi, 1);
        is_wifi_connected = false;
        cmd_callback_activated(CMD_ID_REG_NET_CONN_EVT, &cmd_act);
        if (cmd_act)
            serial_api_send_callback(CMD_ID_REG_NET_CONN_EVT, (uint8_t *)&is_wifi_connected, sizeof(is_wifi_connected));
        return status_code;
    }

    return SL_STATUS_OK;
}

static sl_status_t wifi_network_event_handler(sl_net_event_t event, 
                                              sl_status_t status, 
                                              void *data, 
                                              uint32_t data_length) {
    UNUSED_PARAMETER(data_length);
    UNUSED_PARAMETER(data);
    UNUSED_PARAMETER(status);
    UNUSED_PARAMETER(event);
    return SL_STATUS_OK;
}

// Simple checksum calculation
static uint16_t compute_checksum(const uint8_t *data, uint16_t len) {
    uint32_t sum = 0;

    while (len > 1) {
        sum += ((uint16_t)data[0] << 8) | data[1];
        data += 2;
        len -= 2;
    }

    if (len) {
        sum += ((uint16_t)data[0] << 8);
    }

    while (sum >> 16)
        sum = (sum & 0xffff) + (sum >> 16);

    return (uint16_t)~sum;
}