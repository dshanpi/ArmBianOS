# OV13850 capture on DShanPI A1 CM5

Connect the modules with the board powered off. Boot the CLI or GNOME image, finish initial login, and run `dshanpi-capture --list` to see the capture nodes on this boot.

| Camera port | ISP mainpath |
| --- | --- |
| CSI0 | `/dev/v4l/by-path/platform-rkisp-vir0-video-index0` |
| CSI1 | `/dev/v4l/by-path/platform-rkisp-vir1-video-index0` |
| CSI3 | `/dev/v4l/by-path/platform-rkisp-vir3-video-index0` |

The by-path names are stable across boots. The corresponding `/dev/videoN` numbers can change. Use a writable directory for output.

```sh
dshanpi-capture --list
dshanpi-capture CSI0 "$HOME/csi0.jpg"
dshanpi-capture CSI1 "$HOME/csi1.jpg"
dshanpi-capture CSI3 "$HOME/csi3.jpg"
dshanpi-capture --full CSI0 "$HOME/csi0-full.jpg"
dshanpi-capture --portrait CSI0 "$HOME/csi0-portrait.jpg"
```

Default captures are 2112 × 1568. Full and portrait modes briefly take exclusive control of the shared ISP, may prompt for sudo, and restore preview afterward. Close other camera consumers first. Both save an uncropped, unrotated 4224 × 3136 JPEG. Portrait mode aligns five frames to reduce noise. Hold the camera and subject steady for about half a second during the burst.

## Capture with GStreamer

The following example saves the last of 80 frames, giving automatic exposure and white balance time to settle. Set the first argument to CSI0, CSI1 or CSI3 when saving this block as a script. Running the block directly in a fresh terminal selects CSI0.

```sh
#!/bin/sh
set -eu
port=${1:-CSI0}
case "$port" in
  CSI0) index=0 ;;
  CSI1) index=1 ;;
  CSI3) index=3 ;;
  *) echo "Select CSI0, CSI1 or CSI3" >&2; exit 2 ;;
esac
out=${2:-"$HOME/ov13850-$port.jpg"}
tmp=$(mktemp -- "$(dirname -- "$out")/.ov13850-XXXXXX")
trap 'rm -f -- "$tmp"' EXIT
gst-launch-1.0 -q \
  v4l2src device="/dev/v4l/by-path/platform-rkisp-vir${index}-video-index0" io-mode=mmap num-buffers=80 \
  ! 'video/x-raw,format=NV12,width=2112,height=1568' \
  ! jpegenc quality=95 ! multifilesink location="$tmp"
test -s "$tmp"
mv -fT -- "$tmp" "$out"
```

If capture fails, check `systemctl status rkaiq_3A.service`, `dshanpi-capture --list` and available space in the output directory. When switching between GStreamer and full-resolution capture, wait for the previous process to finish.
