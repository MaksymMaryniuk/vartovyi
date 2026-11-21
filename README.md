<h1 align="center">VARTOVIY</h1>

<p align="center">
  <b>Real-time video threat detection &amp; geolocated alerting pipeline</b><br>
  <i>Camera → Detection → Tracking → Geolocation → Threat Assessment → Alert Policy → Delivery</i>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-17-blue?style=flat-square&logo=cplusplus" alt="C++17">
  <img src="https://img.shields.io/badge/OpenCV-4.x-5C3EE8?style=flat-square&logo=opencv" alt="OpenCV">
  <img src="https://img.shields.io/badge/YOLO-v8%20%7C%20v9-00FFFF?style=flat-square" alt="YOLO">
  <img src="https://img.shields.io/badge/Telegram-Bot%20API-26A5E4?style=flat-square&logo=telegram" alt="Telegram">
  <img src="https://img.shields.io/badge/status-WIP-orange?style=flat-square" alt="WIP">
</p>

---

## Overview

**Vartovyi** is a modular, interface-driven C++ pipeline that ingests a video stream (file, RTSP, or local camera), runs a YOLO object detector, stabilizes detections into tracks, estimates each target's distance and bearing relative to the camera, assesses the threat level, and delivers geofenced alerts to subscribers via a Telegram bot.

The core design principle: **seven stages, seven interfaces**. Each stage knows only the shared domain types (`Types.hpp`) and nothing about its neighbours. Concrete implementations are wired together in a single composition root (`main.cpp`), making every stage independently replaceable — including swapping the console dispatcher for Telegram, or a RGB camera for a thermal source, without touching the pipeline.

> **Status:** early prototype. Detection, tracking, geolocation, threat scoring and Telegram delivery are functional. Geolocation is a simplified monocular proxy (see [Limitations](#limitations)).

---

## Pipeline

```
┌─────────────┐   ┌───────────┐   ┌──────────┐   ┌────────────┐
│ IVideoSource│──▶│ IDetector │──▶│ ITracker │──▶│ IGeoLocator│
│   frames    │   │   boxes   │   │  tracks  │   │  distance  │
└─────────────┘   └───────────┘   └──────────┘   └─────┬──────┘
                                                       │
        ┌──────────────────────────────────────────────┘
        ▼
┌────────────────┐   ┌─────────────┐   ┌──────────────────┐
│IThreatAssessor │──▶│ IAlertPolicy│──▶│ IAlertDispatcher │
│  threat level  │   │   decision  │   │     delivery     │
└────────────────┘   └─────────────┘   └──────────────────┘
```

| # | Stage | Responsibility |
|---|-------|----------------|
| 1 | `IVideoSource` | Yield frames from file / RTSP / camera |
| 2 | `IDetector` | YOLO (ONNX, OpenCV DNN) → class boxes + confidence |
| 3 | `ITracker` | IoU matching → stable track IDs, hit/miss counters |
| 4 | `IGeoLocator` | Estimate range & bearing from box position in frame |
| 5 | `IThreatAssessor` | Score confirmed military tracks by class weight × proximity |
| 6 | `IAlertPolicy` | Confirm over N frames, apply cooldown, emit `Alert` |
| 7 | `IAlertDispatcher` | Deliver to console or geofenced Telegram subscribers |

**Concurrency.** Capture/render runs on the main thread at source framerate; inference (stages 2–7) runs on a worker thread over the *latest* published frame, dropping stale ones. The overlay draws the most recent tracks on the live frame, so playback stays smooth even when inference is slower than realtime.

**Geofencing.** The camera's absolute coordinates and heading come from configuration. A target's camera-relative polar fix (range, bearing) is converted to an absolute lat/lon, then compared against each subscriber's location and personal radius via the haversine formula. Only users within range of the target receive the alert.

---

## Build

### Requirements

- C++17 compiler (MSYS2 UCRT64 / MinGW-w64, or MSVC / GCC on Linux)
- CMake ≥ 3.22
- OpenCV 4.x (`core imgproc imgcodecs highgui videoio dnn`)
- libcurl
- nlohmann/json (header-only)

On MSYS2 UCRT64:

```bash
pacman -S mingw-w64-ucrt-x86_64-opencv \
          mingw-w64-ucrt-x86_64-curl \
          mingw-w64-ucrt-x86_64-nlohmann-json
```

### Compile

```bash
cmake -S . -B build
cmake --build build
```

On Windows the post-build step deploys the required runtime DLLs next to the executable automatically.

---

## Configuration

Create a `.env` file in the **working directory you launch from**:

```dotenv
# Telegram bot token (from @BotFather)
TG_BOT_TOKEN=123456789:AAExampleTokenReplaceMe

# Camera absolute position and forward azimuth (degrees from North, clockwise)
CAM_LAT=50.4501
CAM_LON=30.5234
CAM_HEADING_DEG=90

# Default subscriber alert radius (km), overridable per user via /radius
DEFAULT_RADIUS_KM=5
```

---

## Run

```bash
# Video file
./build/vartovyi patrol.mp4 export/best.onnx

# Local camera
./build/vartovyi camera:0 export/best.onnx

# RTSP stream
./build/vartovyi rtsp://user:pass@host/stream export/best.onnx
```

Press <kbd>Esc</kbd> in the debug window to stop.

### Telegram bot commands

| Command | Action |
|---------|--------|
| `/start` | Register and show instructions |
| *(send Location)* | Set your position |
| `/setloc <lat> <lon>` | Set position manually |
| `/radius <km>` | Set your personal alert radius |
| `/where` | Show camera position and your distance to it |
| `/stop` | Unsubscribe |

---

## Model

Any Ultralytics YOLOv9 export to ONNX works; the number of classes is detected dynamically from the output tensor. Map model class indices to the domain enum in `ModelConfig.hpp`.

```bash
yolo export model=best.pt format=onnx opset=12 simplify=True
```

---

## Limitations

- **Geolocation is a monocular proxy.** Range is interpolated from the box's vertical position in the frame; it is *not* a calibrated metric depth. Absolute distances require camera intrinsics, height and tilt. For airborne targets (drones) the vertical-position assumption does not hold.
- **Internet-dependent delivery.** Detection and inference are fully local and unaffected by RF jamming; only the Telegram channel (and live GNSS fixes, if used) are vulnerable. Offline dispatchers (siren, buffered queue) are planned behind the same interface.
- **Single-camera, single-model** in the current prototype. Multi-spectral (RGB + thermal) and multi-camera fusion are architecturally supported but not yet implemented.

---

## Extending

Because every stage is an interface, new capabilities plug in without modifying the pipeline:

- `SirenDispatcher` / `BufferedDispatcher` — offline / jam-resistant alert channels
- `ServiceReportDispatcher` — structured reports with snapshot, timestamp and geo
- Thermal `IVideoSource` + thermal-trained model — same stages 2–7
- `BroadcastDispatcher` — fan-out to several channels at once

---

## License

Educational prototype. Define a license before redistribution.