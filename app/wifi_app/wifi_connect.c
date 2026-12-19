#include <stdio.h>
#include <string.h>
#include <signal.h>
#include "if_wifi_type.h"
#include "if_generic_command.h"

#define WIFI_CONNECT_TIMEOUT     6000

void if_handle_sigint(int sig)
{
    printf("\nCaught signal %d (Ctrl+C). Cleaning up and exiting...\n", sig);
    if_generic_command_deinit(); // Deinitialize the generic command interface
    exit(0); // Exit the program gracefully
}

void wifi_connect_callback(const unsigned char *buffer, int length) {
    if (buffer[0] == IF_CMD_RET_OK) {
        printf("Wi-Fi connected successfully\n");
    } else {
        printf("Wi-Fi connection failed\n");
    }
}

int main(int argc, char **argv) {
    // Register signal handler
    signal(SIGINT, if_handle_sigint);

    if (argc < 2) {
        printf("Usage: %s <command>\n", argv[0]);
    } else if (argc == 2) {
        if ((argv[1] && strcmp(argv[1], "--help") == 0) || (argv[1] && strcmp(argv[1], "-h") == 0)) {
                printf("  %-30s   Connect to a Wi‑Fi network.\n", "wifi_connect");
                printf("  Options:\n");
                printf("  %-28s : Display this help message\n", "-h");
                printf("  %-28s : Specifies the Wi‑Fi network SSID.\n", "-s <SSID>");
                printf("  %-28s : Specifies the Wi‑Fi network password.\n", "-p <PASSWORD>");
                printf("  %-28s : Specifies the Wi‑Fi security type.\n", "-sec <SECURITY_TYPE>");
                printf("  %-28s   (default: WPA2)\n", " ");
                printf("  %-28s   Supported SECURITY_TYPE values:\n"," ");
                printf("  %-28s     open\n", " ");
                printf("  %-28s     wep\n", " ");
                printf("  %-28s     wpa\n", " ");
                printf("  %-28s     wpa2\n", " ");
                printf("  %-28s     wpa_wpa2\n", " ");
                printf("  %-28s     wpa3\n", " ");
                printf("  %-28s     wpa3_transition\n", " ");
                printf("  %-28s     wpa_enterprise\n", " ");
                printf("  %-28s     wpa2_enterprise\n", " ");
                printf("  %-28s     wpa3_enterprise\n", " ");
                printf("  %-28s     wpa3_transition_enterprise\n", " ");
        } else {
            goto error;
        }
    } else if ((argc > 2) && (argc <= 7)) {
        char cmd[256] = {0};
        if_command_ret_t ret = IF_CMD_RET_OK;

        ret = if_generic_command_init();
        if (ret != IF_CMD_RET_OK) {
            exit(EXIT_FAILURE);
        }
        
        if ((strcmp(argv[1], "-s") == 0) && (strcmp(argv[3], "-p") == 0)) {
            unsigned char cmd_buf[IF_WIFI_BUF_MAX_LENGTH] = {0};

            uint8_t pos = 0;
            uint8_t ssid_len = strlen(argv[2]);
            uint8_t pass_len = strlen(argv[4]);

            cmd_buf[pos++] = ssid_len;                         // SSID length
            memcpy(&cmd_buf[pos], argv[2], ssid_len);          // SSID
            pos += ssid_len;
            cmd_buf[pos++] = pass_len;                         // Password length
            memcpy(&cmd_buf[pos], argv[4], pass_len);          // Password
            pos += pass_len;
            cmd_buf[pos++] = (unsigned char)IF_WIFI_WPA2 >> 8; // Security type (default: WPA2)
            cmd_buf[pos++] = (unsigned char)IF_WIFI_WPA2;      // Reserved byte
            
            ret = if_send_async_command(IF_CMD_ID_WIFI_CONNECT,
                                        cmd_buf,
                                        ssid_len + pass_len + 4,
                                        wifi_connect_callback,
                                        WIFI_CONNECT_TIMEOUT);

            if (ret == IF_CMD_RET_OK) {
                printf("Wi‑Fi connect trigger successfully.\n");
            } else {
                printf("Failed to connect Wi‑Fi with status: 0x%x\n", ret);
            }
        } else {
            goto error;
        }
    } else {
        goto error;
    }

    return 0;

error:
    printf("Invalid command or options. Use --help or -h for usage information.\n");
    return 0;
}