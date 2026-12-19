#include <stdint.h>
#include <stdbool.h>
#include <pthread.h>

#define CAMERA_DEV                          "/dev/video0"
#define CAMERA_SUBDEV_DEV                   "/dev/v4l-subdev0"
#define ISP_INPUT_DEV                       "/dev/video13"
#define ISP_OUTPUT_DEV                      "/dev/video14"
#define ENCODER_DEV                         "/dev/video11"

#define RTP_PAYLOAD_BUFFER_MAX              1460

#define LOG_PREFIX                          "[LOG]: " 

typedef struct {
    int log_enable;
    uint32_t fps;
    uint32_t frame_width;
    uint32_t frame_height;
    uint32_t encoder_bitrate_bps;
    uint32_t encoder_gop_size;
    uint32_t max_rtp_payload_length;
} streaming_config_t;

extern streaming_config_t g_stream_cfg;

typedef enum {
    H264_NAL_TYPE_UNSPECIFIED = 0,
    H264_NAL_TYPE_SLICE = 1,
    H264_NAL_TYPE_DPA = 2,
    H264_NAL_TYPE_DPB = 3,
    H264_NAL_TYPE_DPC = 4,
    H264_NAL_TYPE_IDR = 5,
    H264_NAL_TYPE_SPS = 7,
    H264_NAL_TYPE_PPS = 8,
} h264_nal_type_t;

typedef struct _rtp_packet_t
{
    uint32_t cc:4;                                ///< CSRC count.
    uint32_t x:1;                                 ///< Header extension flag.
    uint32_t p:1;                                 ///< Padding flag.
    uint32_t v:2;                                 ///< Protocol version.
    uint32_t pt:7;                                ///< Payload type.
    uint32_t m:1;                                 ///< Marker bit.
    uint32_t seq:16;                              ///< Sequence number.
    uint32_t timestamp;                           ///< Timestamp.
    uint32_t ssrc;                                ///< Synchronization source.
    uint8_t payload[RTP_PAYLOAD_BUFFER_MAX];      ///< RTP payload data.
} rtp_packet_t;

static inline int is_starter_code(const uint8_t *data, uint32_t len) {
    if (len >= 4 && data[0] == 0 && data[1] == 0 && data[2] == 0 && data[3] == 1)
        return 4;

    if (len >= 3 && data[0] == 0 && data[1] == 0 && data[2] == 1)
        return 3;

    return 0;
}

bool init_camera(const char *device);
bool init_encoder(const char *device);
bool init_socket(const char* des_ip);
void *stream_from_h264_file(void *argv);
void *stream_from_camera(void *argv);