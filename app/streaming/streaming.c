#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <errno.h>
#include "video.h"

static char *device  = NULL;
static char *file    = NULL;
static char *dest_ip = NULL;
static pthread_t stream_thread_id;

extern streaming_config_t stream_cfg;

static bool parse_u32_option(const char *name, const char *value, uint32_t *out)
{
    char *endptr = NULL;
    errno = 0;
    unsigned long parsed = strtoul(value, &endptr, 10);

    if (value[0] == '\0' || endptr == NULL || *endptr != '\0' || errno == ERANGE || parsed > UINT32_MAX) {
        printf("Invalid value for %s: %s\n", name, value);
        return false;
    }

    *out = (uint32_t)parsed;
    return true;
}

static void parse_stream_config(int argc, char **argv)
{
    uint32_t v = 0;
    (void)argc;

    parse_u32_option("--log-enable", argv[6], &v);
    stream_cfg.log_enable = (int)v;

    parse_u32_option("--fps", argv[8], &stream_cfg.fps);
    parse_u32_option("--width", argv[10], &stream_cfg.frame_width);
    parse_u32_option("--height", argv[12], &stream_cfg.frame_height);
    parse_u32_option("--bitrate", argv[14], &stream_cfg.encoder_bitrate_bps);
    parse_u32_option("--gop", argv[16], &stream_cfg.encoder_gop_size);
    parse_u32_option("--rtp-payload", argv[18], &stream_cfg.max_rtp_payload_length);
}

int main(int argc, char **argv) {
    if ((strcmp(argv[1], "--device") == 0 || strcmp(argv[1], "-d") == 0) && (strcmp(argv[3], "--ip") == 0 || strcmp(argv[3], "-i") == 0)) {
        device = argv[2];
        dest_ip = argv[4];

        if (init_camera(device) && init_encoder(ENCODER_DEV) && init_socket(dest_ip)) {
            parse_stream_config(argc, argv);
            pthread_create(&stream_thread_id, NULL, stream_from_camera, NULL);
        } else {
            return -1;
        }
    } else if ((strcmp(argv[1], "--file") == 0 || strcmp(argv[1], "-f") == 0) && (strcmp(argv[3], "--ip") == 0 || strcmp(argv[3], "-i") == 0)) {
        file = argv[2];
        dest_ip = argv[4];

        if (init_socket(dest_ip)) {
            printf("Streaming from H.264 file: %s to %s\n", file, dest_ip);
            parse_stream_config(argc, argv);
            pthread_create(&stream_thread_id, NULL, stream_from_h264_file, file);
        } else {
            return -1;
        }
    } else {
        return -1;
    }

    pthread_join(stream_thread_id, NULL);
    return 0;
}
