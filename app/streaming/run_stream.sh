#!/usr/bin/env bash
set -euo pipefail

DEVICE="/dev/video0"
SENSOR_SUBDEV="/dev/v4l-subdev0"
DEST_IP="192.168.50.190"
LOG_ENABLE=1
FPS=25
FRAME_WIDTH=1920
FRAME_HEIGHT=1080
ENCODER_BITRATE_BPS=1800000
ENCODER_GOP_SIZE=15
MAX_RTP_PAYLOAD_LENGTH=1460
RED_BALANCE=1100
BLUE_BALANCE=1100
DIGITAL_GAIN=1800
AUTO_EXPOSURE=0
AUTO_WHITE_BALANCE=1
AUTO_GAIN=1
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
STREAM_BIN="$SCRIPT_DIR/streaming"

print_help() {
  cat <<EOF
Usage:
  ./run_stream.sh
  ./run_stream.sh -h | --help

Description:
  Applies sensor/ISP controls and starts the streaming binary using
  configuration values defined inside this script.

Streaming configuration (edit in script):
  DEVICE                  Video capture device path (default: /dev/video0)
  DEST_IP                 Destination RTP IPv4 address (default: 192.168.50.190)
  LOG_ENABLE              Enable per-NAL logs: 0=off, 1=on (default: 1)
  FPS                     Camera frame rate in frames/sec (default: 25)
  FRAME_WIDTH             Frame width in pixels (default: 1920)
  FRAME_HEIGHT            Frame height in pixels (default: 1080)
  ENCODER_BITRATE_BPS     H.264 target bitrate in bps (default: 1800000)
  ENCODER_GOP_SIZE        GOP length (default: 15)
  MAX_RTP_PAYLOAD_LENGTH  Max RTP payload bytes per packet (default: 1460)

Sensor/ISP controls (edit in script):
  SENSOR_SUBDEV           Sensor subdevice node (default: /dev/v4l-subdev0)
  RED_BALANCE             ISP red channel balance control (default: 1100)
  BLUE_BALANCE            ISP blue channel balance control (default: 1100)
  DIGITAL_GAIN            ISP digital gain control (default: 1800)
  AUTO_EXPOSURE           Sensor auto exposure: 0=manual, 1=auto (default: 0)
  AUTO_WHITE_BALANCE      Sensor auto white balance: 0=off, 1=on (default: 1)
  AUTO_GAIN               Sensor auto gain: 0=off, 1=on (default: 1)
EOF
}

if [[ $# -gt 1 ]]; then
  echo "Error: too many arguments"
  print_help
  exit 1
fi

if [[ $# -eq 1 ]]; then
  case "$1" in
    -h|--help)
      print_help
      exit 0
      ;;
    *)
      echo "Error: unknown option '$1'"
      print_help
      exit 1
      ;;
  esac
fi

if [[ -z "$DEST_IP" ]]; then
  echo "Error: set DEST_IP inside run_stream.sh before running"
  exit 1
fi

echo "Applying sensor controls on $SENSOR_SUBDEV..."
# After camera resets, restore sensor auto modes.
v4l2-ctl -d "$SENSOR_SUBDEV" --set-ctrl=auto_exposure="$AUTO_EXPOSURE" || true
v4l2-ctl -d "$SENSOR_SUBDEV" --set-ctrl=white_balance_automatic="$AUTO_WHITE_BALANCE" || true
v4l2-ctl -d "$SENSOR_SUBDEV" --set-ctrl=gain_automatic="$AUTO_GAIN" || true

echo "Applying ISP controls on /dev/video13..."
# Ignore unsupported controls to keep script portable across kernels.
v4l2-ctl -d /dev/video13 --set-ctrl=red_balance="$RED_BALANCE" || true
v4l2-ctl -d /dev/video13 --set-ctrl=blue_balance="$BLUE_BALANCE" || true
v4l2-ctl -d /dev/video13 --set-ctrl=digital_gain="$DIGITAL_GAIN" || true

echo "Starting stream..."
echo "  device:  $DEVICE"
echo "  sensor:  $SENSOR_SUBDEV"
echo "  ip:      $DEST_IP"
echo "  log:     $LOG_ENABLE"
echo "  fps:     $FPS"
echo "  width:   $FRAME_WIDTH"
echo "  height:  $FRAME_HEIGHT"
echo "  bitrate: $ENCODER_BITRATE_BPS"
echo "  gop:     $ENCODER_GOP_SIZE"
echo "  rtp:     $MAX_RTP_PAYLOAD_LENGTH"
echo "  red:     $RED_BALANCE"
echo "  blue:    $BLUE_BALANCE"
echo "  gain:    $DIGITAL_GAIN"


if [[ ! -x "$STREAM_BIN" ]]; then
  echo "Error: streaming binary not found or not executable: $STREAM_BIN"
  echo "Build it first with: make -C $SCRIPT_DIR"
  exit 1
fi

"$STREAM_BIN" \
  -d "$DEVICE" \
  -i "$DEST_IP" \
  --log-enable "$LOG_ENABLE" \
  --fps "$FPS" \
  --width "$FRAME_WIDTH" \
  --height "$FRAME_HEIGHT" \
  --bitrate "$ENCODER_BITRATE_BPS" \
  --gop "$ENCODER_GOP_SIZE" \
  --rtp-payload "$MAX_RTP_PAYLOAD_LENGTH" &
STREAM_PID=$!

trap 'kill "$STREAM_PID" 2>/dev/null || true' INT TERM

echo "Effective encoder settings:"
v4l2-ctl -d /dev/video11 --get-ctrl=video_bitrate || true
v4l2-ctl -d /dev/video11 --get-ctrl=video_bitrate_mode || true
v4l2-ctl -d /dev/video11 --get-ctrl=video_gop_size || true
v4l2-ctl -d /dev/video11 --get-ctrl=h264_i_frame_period || true
v4l2-ctl -d /dev/video11 --get-ctrl=h264_minimum_qp_value || true
v4l2-ctl -d /dev/video11 --get-ctrl=h264_maximum_qp_value || true

wait "$STREAM_PID"
