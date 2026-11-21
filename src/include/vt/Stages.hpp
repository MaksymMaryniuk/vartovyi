#pragma once
#include "Types.hpp"
#include "ModelConfig.hpp"

namespace vt {

/// 1. Video source: camera, video file, etc. false == EOF, true == got frame
class IVideoSource {
public:
    virtual ~IVideoSource() = default;
    virtual bool read(Frame& out) = 0;
};

/// 2. Detector: frame -> detections (boxes + class + confidence)
class IDetector {
public:
    virtual ~IDetector() = default;
    virtual std::vector<Detection> detect(const Frame& frame) = 0;
};

/// 3. Tracker: boxes → tracks with stable ids.
class ITracker {
public:
    virtual ~ITracker() = default;
    virtual std::vector<Track> update(const std::vector<Detection>& detections) = 0;
};

/// 4. GeoLocator: tracks → distance + bearing
class IGeoLocator {
public:
    virtual ~IGeoLocator() = default;
    virtual void locate(std::vector<Track>& tracks) = 0;
};

/// 5. Threat Assessor: tracks → threat level + explanation.
class IThreatAssessor {
public:
    virtual ~IThreatAssessor() = default;
    virtual Assessment assess(const std::vector<Track>& tracks) = 0;
};

/// 6. Alert Policy: WHEN to alert (confirmation of N frames, pause between alerts).
///    nullopt == silent this time.
class IAlertPolicy {
public:
    virtual ~IAlertPolicy() = default;
    virtual std::optional<Alert> decide(const Assessment& assessment) = 0;
};

/// 7. Alert Dispatcher: console, Telegram — any channel through this interface.
class IAlertDispatcher {
public:
    virtual ~IAlertDispatcher() = default;
    virtual void send(const Alert& alert) = 0;
};

}
