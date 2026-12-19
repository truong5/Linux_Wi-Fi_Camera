#include "video.h"
#include <sys/socket.h>
#include <arpa/inet.h>
#include <linux/videodev2.h>
#include <linux/v4l2-subdev.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <string.h>
#include <sys/ioctl.h>
#include <stdio.h>
#include <errno.h>

/* OV5647 native bus format (10-bit Bayer GBGB/RGRG) */
#define MEDIA_BUS_FMT_SGBRG10_1X10  0x300e

static int sockfd;
static struct sockaddr_in client = {0};
static int camera_fd;
static int isp_input_fd;
static int isp_output_fd;
static int encoder_fd;
static uint8_t* camera_buffers[4];
static uint8_t* isp_input_buffers[4];
static uint8_t* isp_output_buffers[4];
static uint8_t* encoder_output_buffers[4];
static uint8_t* encoder_capture_buffers[4];
static uint32_t encoder_output_size[4];
static uint32_t camera_capture_pixfmt = V4L2_PIX_FMT_SGBRG10P;
static uint32_t isp_capture_pixfmt = V4L2_PIX_FMT_NV12;
static struct timeval last_time;

streaming_config_t stream_cfg = {
    .log_enable = 1,
    .fps = 25,
    .frame_width = 1920,
    .frame_height = 1080,
    .encoder_bitrate_bps = 1800000,
    .encoder_gop_size = 15,
    .max_rtp_payload_length = 1460,
};

static bool encoder_ctrl_is_supported(int fd, uint32_t ctrl_id)
{
    struct v4l2_queryctrl q = {0};
    q.id = ctrl_id;

    if (ioctl(fd, VIDIOC_QUERYCTRL, &q) < 0) {
        return false;
    }

    return (q.flags & V4L2_CTRL_FLAG_DISABLED) == 0;
}

void send_nal_unit(const uint8_t *nal, uint32_t len) {
    struct timeval current_time;
    double elapsed_time; 
    uint8_t nal_type = nal[0] & 0x1F;
    rtp_packet_t rtp_packet = {0};
    
    static uint16_t seq = 0;
    static uint32_t timestamp = 0;

    rtp_packet.v = 2;
    rtp_packet.p = 0;
    rtp_packet.x = 0;
    rtp_packet.cc = 0;
    rtp_packet.m = 0;
    rtp_packet.pt = 96;
    rtp_packet.ssrc = htonl(0x12345678);

    if (stream_cfg.log_enable) {
        switch (nal_type) {
            case H264_NAL_TYPE_SPS:
                printf("Sending SPS (%d bytes)\r\n", len);
                break;
            case H264_NAL_TYPE_PPS:
                printf("Sending PPS (%d bytes)\r\n", len);
                break;
            case H264_NAL_TYPE_IDR:
                printf("Sending IDR (%d bytes)\r\n", len);
                break;
            case H264_NAL_TYPE_SLICE:
                printf("Sending SLICE (%d bytes)\r\n", len);
                break;
            default:
                printf("Sending NAL unit type: %d, size: %d\r\n", nal_type, len);
                break;
        }
    }

    rtp_packet.timestamp = htonl(timestamp);

    gettimeofday(&current_time, NULL);
    elapsed_time = (current_time.tv_sec - last_time.tv_sec) +
                    (current_time.tv_usec - last_time.tv_usec) / 1000000.0;

    last_time.tv_sec = current_time.tv_sec;
    last_time.tv_usec = current_time.tv_usec;

    timestamp += (int) (elapsed_time * 90000);

    if (len <= stream_cfg.max_rtp_payload_length) {
        rtp_packet.seq = htons(seq++);
        memcpy(rtp_packet.payload, nal, len);
        sendto(sockfd, &rtp_packet, 12 + len, MSG_CONFIRM, (struct sockaddr*)&client, sizeof(client));
    } else {
        // Fragmentation logic for larger NAL units can be implemented here
        uint32_t sent_len = 0;
        // uint32_t pos = 1; // Start from the second byte of the NAL unit
        while (sent_len < len - 1) {
            int sending_len = 0;

            if (sent_len == 0) {
                // First FU packet
                rtp_packet.payload[0] = 0x7C;              // F = 0, NRI = 3, Type = 28
                rtp_packet.payload[1] = 0x80 | nal_type;   // Start bit = 1, End bit = 0, Forbidden bit = 0
                sending_len = stream_cfg.max_rtp_payload_length - 2;
            } else if (len - 1 - sent_len > (stream_cfg.max_rtp_payload_length - 2)) {
                // Intermediate FU packet(s)
                rtp_packet.payload[0] = 0x7C;              // F = 0, NRI = 3, Type = 28
                rtp_packet.payload[1] = nal_type;          // Start bit = 1, End bit = 0, Forbidden bit = 0
                sending_len = stream_cfg.max_rtp_payload_length - 2;
            } else {
                // Last FU packet
                rtp_packet.payload[0] = 0x7C;              // F = 0, NRI = 3, Type = 28
                rtp_packet.payload[1] = 0x40 | nal_type;   // Start bit = 0, End bit = 1, Forbidden bit = 0
                sending_len = len - 1 - sent_len;
            }

            memcpy(rtp_packet.payload + 2, nal + sent_len + 1, sending_len);
            rtp_packet.seq = htons(seq++);
            sendto(sockfd, &rtp_packet, 14 + sending_len, MSG_CONFIRM, (struct sockaddr*)&client, sizeof(client));

            sent_len += sending_len;
        }
    }
}

static void process_h264_encode_data(const uint8_t *h264, uint32_t len) {
    int j = 0;
    int pos = 0;
    int prev_pos = 0;

    while(j < len) {
        int sc_len = is_starter_code(h264 + j, len - j);
        if (sc_len == 0) {
            j++;
        } else {
            j += sc_len;
            prev_pos = pos;
            pos = j;

            if (prev_pos != 0)
                send_nal_unit(h264 + prev_pos, pos - prev_pos);
        }

        if (j == len - 1) {
            if (pos != 0)
                send_nal_unit(h264 + pos, len - pos);
        }
    }
}

bool init_camera(const char *device) {
    struct v4l2_capability cap = {0};
    struct v4l2_format fmt = {0};
    struct v4l2_requestbuffers req = {0};
    struct v4l2_buffer buf[4] = {0};

    // Configure sensor subdev to match the resolution we request on unicam
    int subdev_fd = open(CAMERA_SUBDEV_DEV, O_RDWR);
    if (subdev_fd < 0) { perror("open subdev"); return false; }
    struct v4l2_subdev_format subdev_fmt = {0};
    subdev_fmt.which          = V4L2_SUBDEV_FORMAT_ACTIVE;
    subdev_fmt.pad            = 0;
    subdev_fmt.format.width   = stream_cfg.frame_width;
    subdev_fmt.format.height  = stream_cfg.frame_height;
    subdev_fmt.format.code    = MEDIA_BUS_FMT_SGBRG10_1X10;
    subdev_fmt.format.field   = V4L2_FIELD_NONE;
    if (ioctl(subdev_fd, VIDIOC_SUBDEV_S_FMT, &subdev_fmt) < 0) {
        perror("VIDIOC_SUBDEV_S_FMT");
        close(subdev_fd);
        return false;
    }
    
    close(subdev_fd);

    // Open camera
    camera_fd = open(device, O_RDWR);
    if (camera_fd < 0) 
        return false;
    
    // Query the device information using ioctl
    if (ioctl(camera_fd, VIDIOC_QUERYCAP, &cap) == -1) 
        goto error;
    printf("Open %s\r\n", cap.card);

    // Use Bayer capture for the ISP path.
    fmt.type                = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    fmt.fmt.pix.width       = stream_cfg.frame_width;
    fmt.fmt.pix.height      = stream_cfg.frame_height;
    fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_SGBRG10;
    fmt.fmt.pix.field       = V4L2_FIELD_NONE;
    
    if (ioctl(camera_fd, VIDIOC_S_FMT, &fmt) < 0) {
        fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_SGBRG10P;
        if (ioctl(camera_fd, VIDIOC_S_FMT, &fmt) < 0) goto error;
    }
    
    camera_capture_pixfmt = fmt.fmt.pix.pixelformat;

    printf(" - Set camera format, frame size: %dx%d\r\n", stream_cfg.frame_width, stream_cfg.frame_height);
    
    struct v4l2_streamparm parm = {0};

    parm.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    parm.parm.capture.timeperframe.numerator = 1;
    parm.parm.capture.timeperframe.denominator = stream_cfg.fps;

    if (ioctl(camera_fd, VIDIOC_S_PARM, &parm) < 0)
        printf("Info: VIDIOC_S_PARM not supported\r\n");

    // Request buffers for memory mapping
    req.count  = 4;
    req.type   = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;
    if (ioctl(camera_fd, VIDIOC_REQBUFS, &req) < 0) goto error;

    // Map request buffer with user space buffer 
    for(uint8_t i = 0; i < req.count; i++) {
        buf[i].type   = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf[i].memory = V4L2_MEMORY_MMAP;
        buf[i].index  = i;

        if (ioctl(camera_fd, VIDIOC_QUERYBUF, &buf[i]) < 0) goto error;

        camera_buffers[i] = (uint8_t *)mmap(NULL,  buf[i].length, PROT_READ | PROT_WRITE, MAP_SHARED, camera_fd, buf[i].m.offset);
        if (camera_buffers[i] == MAP_FAILED) goto error;
        if (ioctl(camera_fd, VIDIOC_QBUF, &buf[i]) < 0) goto error;
    }
    printf(" - Request camera buffers and mapped to user space\r\n");

    // Stream on
    enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (ioctl(camera_fd, VIDIOC_STREAMON, &type) < 0) {
        perror("VIDIOC_STREAMON");
        goto error;
    }
    printf(" - Started capturing from camera\r\n\n");

    // ISP input (video13): feed raw Bayer into the ISP
    isp_input_fd = open(ISP_INPUT_DEV, O_RDWR);
    if (isp_input_fd < 0) { perror("open ISP input"); goto error; }

    memset(&fmt, 0, sizeof(fmt));
    fmt.type                = V4L2_BUF_TYPE_VIDEO_OUTPUT;
    fmt.fmt.pix.width       = stream_cfg.frame_width;
    fmt.fmt.pix.height      = stream_cfg.frame_height;
    fmt.fmt.pix.pixelformat = camera_capture_pixfmt;
    fmt.fmt.pix.field       = V4L2_FIELD_NONE;
    if (ioctl(isp_input_fd, VIDIOC_S_FMT, &fmt) < 0) { perror("ISP input S_FMT"); goto error; }
    printf(" - ISP input format accepted: 0x%x (%.4s)\r\n",
           fmt.fmt.pix.pixelformat,
           (char *)&fmt.fmt.pix.pixelformat);

    memset(&req, 0, sizeof(req));
    req.count  = 4;
    req.type   = V4L2_BUF_TYPE_VIDEO_OUTPUT;
    req.memory = V4L2_MEMORY_MMAP;
    if (ioctl(isp_input_fd, VIDIOC_REQBUFS, &req) < 0) goto error;

    for (uint8_t i = 0; i < req.count; i++) {
        struct v4l2_buffer b = {0};
        b.type   = V4L2_BUF_TYPE_VIDEO_OUTPUT;
        b.memory = V4L2_MEMORY_MMAP;
        b.index  = i;
        if (ioctl(isp_input_fd, VIDIOC_QUERYBUF, &b) < 0) goto error;
        isp_input_buffers[i] = (uint8_t *)mmap(NULL, b.length, PROT_READ | PROT_WRITE,
                                                MAP_SHARED, isp_input_fd, b.m.offset);
        if (isp_input_buffers[i] == MAP_FAILED) goto error;
    }

    type = V4L2_BUF_TYPE_VIDEO_OUTPUT;
    if (ioctl(isp_input_fd, VIDIOC_STREAMON, &type) < 0) {
        perror("VIDIOC_STREAMON ISP input");
        goto error;
    }

    // ISP output (video14): receive YUYV frames from the ISP
    isp_output_fd = open(ISP_OUTPUT_DEV, O_RDWR);
    if (isp_output_fd < 0) { perror("open ISP output"); goto error; }

    memset(&fmt, 0, sizeof(fmt));
    fmt.type                = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    fmt.fmt.pix.width       = stream_cfg.frame_width;
    fmt.fmt.pix.height      = stream_cfg.frame_height;
    fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_NV12;
    fmt.fmt.pix.field       = V4L2_FIELD_NONE;
    if (ioctl(isp_output_fd, VIDIOC_S_FMT, &fmt) < 0) { perror("ISP output S_FMT"); goto error; }
    isp_capture_pixfmt = fmt.fmt.pix.pixelformat;
    printf(" - ISP output format accepted: 0x%x (%.4s)\r\n",
           isp_capture_pixfmt,
           (char *)&isp_capture_pixfmt);

    memset(&req, 0, sizeof(req));
    req.count  = 4;
    req.type   = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;
    if (ioctl(isp_output_fd, VIDIOC_REQBUFS, &req) < 0) goto error;

    for (uint8_t i = 0; i < req.count; i++) {
        struct v4l2_buffer b = {0};
        b.type   = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        b.memory = V4L2_MEMORY_MMAP;
        b.index  = i;
        if (ioctl(isp_output_fd, VIDIOC_QUERYBUF, &b) < 0) goto error;
        isp_output_buffers[i] = (uint8_t *)mmap(NULL, b.length, PROT_READ | PROT_WRITE,
                                                 MAP_SHARED, isp_output_fd, b.m.offset);
        if (isp_output_buffers[i] == MAP_FAILED) goto error;
        if (ioctl(isp_output_fd, VIDIOC_QBUF, &b) < 0) goto error;
    }

    type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (ioctl(isp_output_fd, VIDIOC_STREAMON, &type) < 0) {
        perror("VIDIOC_STREAMON ISP output");
        goto error;
    }
    printf(" - ISP pipeline started (Bayer -> YUV)\r\n\n");

    return true;

error:
    close(camera_fd);
    return false;
}

bool init_encoder(const char *device) {
    struct v4l2_capability cap = {0};
    struct v4l2_format fmt = {0};
    struct v4l2_requestbuffers req = {0};
    struct v4l2_buffer buf[4] = {0};
    struct v4l2_plane cap_plane[1] = {0};
    struct v4l2_plane out_plane[1] = {0};
    
    encoder_fd = open(device, O_RDWR);
    if (encoder_fd < 0) 
        return false;
    
    // Query the device information using ioctl
    if (ioctl(encoder_fd, VIDIOC_QUERYCAP, &cap) == -1) goto error;
    printf("Open %s\r\n", cap.card);

        // Configure encoder input to match ISP output format.
    fmt.type                   = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    fmt.fmt.pix_mp.width       = stream_cfg.frame_width;
    fmt.fmt.pix_mp.height      = stream_cfg.frame_height;
    fmt.fmt.pix_mp.pixelformat = isp_capture_pixfmt;
    fmt.fmt.pix_mp.field       = V4L2_FIELD_NONE;
    fmt.fmt.pix_mp.num_planes  = 1;
    
    if (ioctl(encoder_fd, VIDIOC_S_FMT, &fmt) < 0) goto error;
        printf(" - Set encoder input format: 0x%x (%.4s), frame size: %dx%d\r\n",
            fmt.fmt.pix_mp.pixelformat,
            (char *)&fmt.fmt.pix_mp.pixelformat,
            stream_cfg.frame_width,
            stream_cfg.frame_height);
    
    // Configure encoder output (H.264)
    memset(&fmt, 0, sizeof(fmt));
    fmt.type                   = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
    fmt.fmt.pix_mp.width       = stream_cfg.frame_width;
    fmt.fmt.pix_mp.height      = stream_cfg.frame_height;
    fmt.fmt.pix_mp.pixelformat = V4L2_PIX_FMT_H264;
    fmt.fmt.pix_mp.num_planes  = 1;

    if (ioctl(encoder_fd, VIDIOC_S_FMT, &fmt) < 0) goto error;
    printf(" - Set encoder output pixel format: H.264, frame size: %dx%d\r\n", stream_cfg.frame_width, stream_cfg.frame_height);
    
    // Request encoder output buffers
    req.count  = 4;
    req.type   = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    req.memory = V4L2_MEMORY_MMAP;
    if (ioctl(encoder_fd, VIDIOC_REQBUFS, &req) < 0) goto error;

    // Request encoder capture buffers
    req.count  = 4;
    req.type   = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
    req.memory = V4L2_MEMORY_MMAP;
    if (ioctl(encoder_fd, VIDIOC_REQBUFS, &req) < 0) goto error;

    // Map request buffer with user space buffer 
    for(uint8_t i = 0; i < req.count; i++) {
        memset(cap_plane, 0, sizeof(cap_plane));
        memset(out_plane, 0, sizeof(out_plane));
        memset(&buf[i], 0, sizeof(buf[i]));

        // Map encoder capture buffer
        buf[i].type   = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
        buf[i].memory = V4L2_MEMORY_MMAP;
        buf[i].index  = i;
        buf[i].length = 1;
        buf[i].m.planes = cap_plane;
        
        if (ioctl(encoder_fd, VIDIOC_QUERYBUF, &buf[i]) < 0) goto error;
        
        encoder_capture_buffers[i] = (uint8_t *)mmap(NULL,  cap_plane[0].length, PROT_READ | PROT_WRITE, MAP_SHARED, encoder_fd, cap_plane[0].m.mem_offset);
        if (encoder_capture_buffers[i] == MAP_FAILED) goto error;
        if (ioctl(encoder_fd, VIDIOC_QBUF, &buf[i]) < 0) goto error;
        
        // Map encoder output buffer
        buf[i].type   = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
        buf[i].memory = V4L2_MEMORY_MMAP;
        buf[i].index  = i;
        buf[i].length = 1;
        buf[i].m.planes = out_plane;
        
        if (ioctl(encoder_fd, VIDIOC_QUERYBUF, &buf[i]) < 0) goto error;

        encoder_output_size[i] = out_plane[0].length;
        encoder_output_buffers[i] = (uint8_t *)mmap(NULL,  out_plane[0].length, PROT_READ | PROT_WRITE, MAP_SHARED, encoder_fd, out_plane[0].m.mem_offset);
        if (encoder_output_buffers[i] == MAP_FAILED) goto error;
    }

    // Stream on
    enum v4l2_buf_type type;
    type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
    if (ioctl(encoder_fd, VIDIOC_STREAMON, &type) < 0) goto error;
    type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    if (ioctl(encoder_fd, VIDIOC_STREAMON, &type) < 0) goto error;

    struct v4l2_control ctrl = {0};
    if (encoder_ctrl_is_supported(encoder_fd, V4L2_CID_MPEG_VIDEO_BITRATE_MODE)) {
        ctrl.id = V4L2_CID_MPEG_VIDEO_BITRATE_MODE;
        ctrl.value = V4L2_MPEG_VIDEO_BITRATE_MODE_CBR;
        if (ioctl(encoder_fd, VIDIOC_S_CTRL, &ctrl) < 0) {
            printf("Info: bitrate mode set failed (%s), continuing with driver default\r\n", strerror(errno));
        }
    } else {
        printf("Info: bitrate mode control not supported, using driver default\r\n");
    }

    ctrl.id = V4L2_CID_MPEG_VIDEO_BITRATE;
    ctrl.value = stream_cfg.encoder_bitrate_bps;
    if (ioctl(encoder_fd, VIDIOC_S_CTRL, &ctrl) < 0) perror("bitrate");

    ctrl.id = V4L2_CID_MPEG_VIDEO_BITRATE;
    if (ioctl(encoder_fd, VIDIOC_G_CTRL, &ctrl) == 0) {
        printf(" - Encoder bitrate set to: %d bps\r\n", ctrl.value);
    }

    ctrl.id = V4L2_CID_MPEG_VIDEO_GOP_SIZE;
    ctrl.value = stream_cfg.encoder_gop_size;
    if (ioctl(encoder_fd, VIDIOC_S_CTRL, &ctrl) < 0) perror("GOP");
    printf(" - Started encoding data from camera\r\n\n");

    return true;

error:
    close(encoder_fd);
    return false;
}

bool init_socket(const char* ip) {
    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) {
        printf(LOG_PREFIX "Failed to create socket\n");
        return false;
    }
    
    struct in_addr addr;
    if (inet_pton(AF_INET, ip, &addr) != 1) {
        printf(LOG_PREFIX "Invalid IP address: %s\n", ip);
        close(sockfd);
        return false;
    }
    
    client.sin_family = AF_INET;
    client.sin_port = htons(5004);
    client.sin_addr.s_addr = addr.s_addr;

    return true;
}

void *stream_from_camera(void *argv) {
    (void)argv;

    static int out_index = 0;
    static int isp_in_index = 0;

    gettimeofday(&last_time, NULL);

    printf("Start streaming to %s...\r\n", client.sin_addr.s_addr ? inet_ntoa(client.sin_addr) : "unknown");
    while (1) {
        struct v4l2_buffer cam_buf  = {0};
        struct v4l2_buffer isp_in_buf  = {0};
        struct v4l2_buffer isp_out_buf = {0};

        struct v4l2_buffer out_buf  = {0};
        struct v4l2_plane  out_plane[1] = {0};

        struct v4l2_buffer cap_buf  = {0};
        struct v4l2_plane  cap_plane[1] = {0};

        /*---------------- Camera: dequeue raw Bayer frame ----------------*/

        cam_buf.type   = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        cam_buf.memory = V4L2_MEMORY_MMAP;

        if (ioctl(camera_fd, VIDIOC_DQBUF, &cam_buf) < 0)
            continue;

        /*---------------- ISP INPUT: submit Bayer frame ----------------*/

        memcpy(isp_input_buffers[isp_in_index], camera_buffers[cam_buf.index], cam_buf.bytesused);

        isp_in_buf.type      = V4L2_BUF_TYPE_VIDEO_OUTPUT;
        isp_in_buf.memory    = V4L2_MEMORY_MMAP;
        isp_in_buf.index     = isp_in_index;
        isp_in_buf.bytesused = cam_buf.bytesused;

        if (ioctl(isp_input_fd, VIDIOC_QBUF, &isp_in_buf) < 0)
            goto recycle_cam;

        /*---------------- ISP OUTPUT: collect YUYV frame ----------------*/

        isp_out_buf.type   = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        isp_out_buf.memory = V4L2_MEMORY_MMAP;

        if (ioctl(isp_output_fd, VIDIOC_DQBUF, &isp_out_buf) < 0)
            goto recycle_cam;

        /* Reclaim the ISP input buffer now that the ISP has consumed it */
        isp_in_buf.type   = V4L2_BUF_TYPE_VIDEO_OUTPUT;
        isp_in_buf.memory = V4L2_MEMORY_MMAP;
        ioctl(isp_input_fd, VIDIOC_DQBUF, &isp_in_buf);
        isp_in_index = isp_in_buf.index;

        /*---------------- Encoder OUTPUT: feed YUYV to encoder ----------------*/

         uint32_t copy_size = isp_out_buf.bytesused;
         if (copy_size > encoder_output_size[out_index])
             copy_size = encoder_output_size[out_index];

         memcpy(encoder_output_buffers[out_index],
             isp_output_buffers[isp_out_buf.index],
             copy_size);

        memset(&out_buf, 0, sizeof(out_buf));
        out_buf.type   = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
        out_buf.memory = V4L2_MEMORY_MMAP;
        out_buf.index  = out_index;
        out_buf.length = 1;
        out_buf.m.planes = out_plane;

        out_plane[0].length    = encoder_output_size[out_buf.index];
        out_plane[0].bytesused = copy_size;
        out_plane[0].data_offset = 0;

        if (ioctl(encoder_fd, VIDIOC_QBUF, &out_buf) < 0)
            goto recycle_isp_out;

        /*---------------- Encoder CAPTURE: collect H.264 ----------------*/

        memset(&cap_buf, 0, sizeof(cap_buf));
        cap_buf.type   = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
        cap_buf.memory = V4L2_MEMORY_MMAP;
        cap_buf.length = 1;
        cap_buf.m.planes = cap_plane;

        if (ioctl(encoder_fd, VIDIOC_DQBUF, &cap_buf) < 0)
            goto recycle_isp_out;

        process_h264_encode_data(encoder_capture_buffers[cap_buf.index], cap_plane[0].bytesused);

        ioctl(encoder_fd, VIDIOC_QBUF, &cap_buf);

        /*---------------- Return encoder OUTPUT buffer ----------------*/

        memset(&out_buf, 0, sizeof(out_buf));
        out_buf.type   = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
        out_buf.memory = V4L2_MEMORY_MMAP;
        out_buf.length = 1;
        out_buf.m.planes = out_plane;

        if (ioctl(encoder_fd, VIDIOC_DQBUF, &out_buf) < 0)
            goto recycle_isp_out;

        out_index = out_buf.index;

recycle_isp_out:
        /* Return ISP output buffer for next frame */
        isp_out_buf.type   = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        isp_out_buf.memory = V4L2_MEMORY_MMAP;
        ioctl(isp_output_fd, VIDIOC_QBUF, &isp_out_buf);

recycle_cam:
        ioctl(camera_fd, VIDIOC_QBUF, &cam_buf);
    }

    return NULL;
}

void *stream_from_h264_file(void *argv) {
    FILE *fp = fopen((char*)argv, "r");
    if (!fp) {
        perror("fopen");
        return NULL;
    }
    
    char ip_str[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &client.sin_addr, ip_str, sizeof(ip_str));

    printf("Opened %s - Start streaming to %s...\r\n", argv, ip_str);
    while(1) {

    }
    fclose(fp);
    return NULL;
}