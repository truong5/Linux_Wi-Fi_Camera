#include <stdio.h>
#include <string.h>
#include <signal.h>
#include "if_generic_command.h"
#include "if_wifi_type.h"

//******************************************************************************
//                                 DEFINES
//******************************************************************************
#define MAX_SSIDS_LIST           15
#define POLL_INTERVAL_MS         100         // Polling interval in milliseconds
#define TIMEOUT_SCAN_MS          20000       // Timeout in milliseconds
#define END_SCAN_STR             "EndOfScan"

static bool scan_completed = false;
static unsigned char scan_count = 0;  
static if_scan_info_t ssid_results[MAX_SSIDS_LIST] = {0};

void if_handle_sigint(int sig)
{
    printf("\nCaught signal %d (Ctrl+C). Cleaning up and exiting...\n", sig);
    if_generic_command_deinit(); // Deinitialize the generic command interface
    exit(0); // Exit the program gracefully
}

void wifi_scan_callback(const unsigned char *buffer, int length) {
    const char scan_done_str[] = END_SCAN_STR;

    if ((length > 0) && (scan_count < MAX_SSIDS_LIST) && (!scan_completed)) {
        if (0 == memcmp((const void *)&buffer[0], (const void *)scan_done_str, strlen(scan_done_str))) {
            printf("scan done\r\n");
            scan_completed = true;
        } else {
            memcpy((char *)&ssid_results[scan_count], (char *)&buffer[0], length);
            scan_count++;
        }
    }
}

char *if_wifi_security_type_to_string(if_wifi_security_t security) {
    switch (security) {
        case IF_WIFI_OPEN:
            return "open";
        case IF_WIFI_WEP:
            return "wep";
        case IF_WIFI_WPA:
            return "wpa";
        case IF_WIFI_WPA2:
            return "wpa2";
        case IF_WIFI_WPA_WPA2_MIXED:
            return "wpa_wpa2";
        case IF_WIFI_WPA3:
            return "wpa3";
        default:
            return "unknown";
    }
}

void print_scan_results(if_scan_info_t *scan_result, unsigned char scan_count) {
    int index;
    if (scan_result == NULL) {
        printf("No scan result to display.\n");
        return;
    }
    if (scan_count == 0) {
        printf("No scan results available.\n");
        return;
    }

    // Print header with aligned columns
    printf("\n%-24s %-18s %-20s %-8s %-5s\n",
           "SSID", "SECURITY", "BSSID", "CHANNEL", "RSSI");
    printf("--------------------------------------------------------------------------------\n");

    for (index = 0; index < scan_count; ++index) {
        unsigned char *bssid = (unsigned char *)&scan_result[index].bssid;
        printf("%-24s %-18s %02x:%02x:%02x:%02x:%02x:%02x     %2u       %3d\n",
               scan_result[index].ssid,
               if_wifi_security_type_to_string(scan_result[index].security_mode),
               bssid[0], bssid[1], bssid[2],
               bssid[3], bssid[4], bssid[5],
               scan_result[index].rf_channel,
               -(int)scan_result[index].rssi_val);
    }
    printf("--------------------------------------------------------------------------------\n");
}

int main(int argc, char **argv) {
    // Register signal handler
    signal(SIGINT, if_handle_sigint);

    if (argc > 2) {
        goto error;
    } else if (argc == 2) {
        if ((argv[1] && strcmp(argv[1], "--help") == 0) || (argv[1] && strcmp(argv[1], "-h") == 0)) {
            printf("  %-30s   Scan for available Wi‑Fi networks.\n", "wifi_scan");
        } else {
            goto error;
        }
    } else {
        if_command_ret_t ret = IF_CMD_RET_OK;

        if (if_generic_command_init() != IF_CMD_RET_OK) 
            goto error;

        if (if_enable_event(IF_CMD_ID_SET_WIFI_SCAN_EVT, wifi_scan_callback) == IF_CMD_RET_OK) {
            printf("Scanning...\n");
            int timeout = TIMEOUT_SCAN_MS / POLL_INTERVAL_MS; // Polling attempts
            while (!scan_completed && timeout > 0) {
                // Wait for the next update
                usleep(POLL_INTERVAL_MS * 1000); // Sleep for the polling interval
                timeout--;
            }
            if (timeout <= 0) {
                printf("Receive SSIDs timeout\n");
            }
            if (scan_count != 0) {
                printf("Scan AP from 917 result: %u\n", scan_count);
                print_scan_results(&ssid_results[0], scan_count);
            }
            if_disable_event(IF_CMD_ID_SET_WIFI_SCAN_EVT);
        }
    }
    return 0;

error:
    printf("Invalid command or options. Use --help or -h for usage information.\n");
    return 0;
}