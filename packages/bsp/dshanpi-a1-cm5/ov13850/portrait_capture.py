"""Capture and merge five native NV12 frames with the portrait IQ profile."""
import ctypes
from pathlib import Path

import gi
gi.require_version("Gst", "1.0")
gi.require_version("GstVideo", "1.0")
from gi.repository import Gst, GstVideo

FRAME_COUNT = 5
WARMUP = 42


def merge_frames(frames, width, height):
    library = ctypes.CDLL(str(Path(__file__).with_name("portrait-denoise.so")))
    merge = library.cm5_merge_nv12
    merge.argtypes = [ctypes.POINTER(ctypes.c_char_p), ctypes.c_void_p, ctypes.c_int, ctypes.c_int]
    merge.restype = ctypes.c_int
    pointers = (ctypes.c_char_p * FRAME_COUNT)(*frames)
    output = ctypes.create_string_buffer(width * height * 3 // 2)
    if merge(pointers, output, width, height):
        raise RuntimeError("Could not merge the native portrait frames")
    return output.raw


def collect(camera, width, height):
    pipeline = Gst.parse_launch(
        f"v4l2src device={camera.node} io-mode=mmap ! "
        f"video/x-raw,format=NV12,width={width},height={height} ! "
        "appsink name=frames max-buffers=2 drop=true sync=false")
    frames = []
    try:
        if pipeline.set_state(Gst.State.PLAYING) == Gst.StateChangeReturn.FAILURE:
            raise RuntimeError("Could not start the camera")
        sink = pipeline.get_by_name("frames")
        for index in range(WARMUP + FRAME_COUNT):
            sample = sink.emit("try-pull-sample", 5 * Gst.SECOND)
            if sample is None:
                raise RuntimeError("Timed out waiting for a portrait frame")
            if index < WARMUP:
                continue
            caps = sample.get_caps()
            info = GstVideo.VideoInfo.new_from_caps(caps)
            if (info.width, info.height, info.finfo.name, info.stride[0], info.stride[1],
                info.offset[1]) != (width, height, "NV12", width, width, width * height):
                raise RuntimeError("Unexpected native NV12 frame layout")
            buf = sample.get_buffer()
            if buf.get_size() != width * height * 3 // 2:
                raise RuntimeError("Incomplete native NV12 frame")
            frames.append(buf.extract_dup(0, buf.get_size()))
        camera.check_native_stream()
        return frames, caps.copy()
    finally:
        pipeline.set_state(Gst.State.NULL)


def encode_jpeg(data, caps):
    pipeline = Gst.parse_launch("appsrc name=raw format=time ! jpegenc quality=95 ! "
                                "appsink name=jpeg sync=false")
    try:
        source = pipeline.get_by_name("raw")
        source.set_property("caps", caps)
        pipeline.set_state(Gst.State.PLAYING)
        buf = Gst.Buffer.new_allocate(None, len(data), None)
        buf.fill(0, data)
        buf.pts = 0
        if source.emit("push-buffer", buf) != Gst.FlowReturn.OK:
            raise RuntimeError("Could not submit merged frame to JPEG encoder")
        source.emit("end-of-stream")
        sample = pipeline.get_by_name("jpeg").emit("try-pull-sample", 8 * Gst.SECOND)
        if sample is None:
            raise RuntimeError("Timed out encoding portrait JPEG")
        encoded = sample.get_buffer()
        jpeg = encoded.extract_dup(0, encoded.get_size())
        if not jpeg.startswith(b"\xff\xd8") or not jpeg.endswith(b"\xff\xd9"):
            raise RuntimeError("Incomplete portrait JPEG")
        return jpeg
    finally:
        pipeline.set_state(Gst.State.NULL)


def capture(camera, geometry):
    frames, caps = collect(camera, *geometry)
    merged = merge_frames(frames, *geometry)
    del frames
    return encode_jpeg(merged, caps)
