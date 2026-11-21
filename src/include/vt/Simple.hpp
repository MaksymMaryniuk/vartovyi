#pragma once
#include <opencv2/dnn.hpp>
#include <opencv2/videoio.hpp>
#include "Stages.hpp"
#include "ModelConfig.hpp"

namespace vt {

/// 1a: VIDEO SOURCE
class FileVideoSource final : public IVideoSource {
public:
    explicit FileVideoSource(const std::string& path);
    bool read(Frame& out) override;
private:
    cv::VideoCapture cap_;
    int counter_ = 0;
};

/// 1b: CAMERA SOURCE
class CameraVideoSource final : public IVideoSource {
public:
    explicit CameraVideoSource(int deviceIndex = 0, cv::Size resolution = cv::Size(1280, 720));
    bool read(Frame& out) override;
private:
    cv::VideoCapture cap_;
    int counter_ = 0;
};

/// 2 DETECTOR
class YoloDetector final : public IDetector {
public:
    YoloDetector(const std::string& onnxPath, float confThreshold = 0.35f, float nmsThreshold = 0.45f);
    std::vector<Detection> detect(const Frame& frame) override;
private:
    cv::dnn::Net net_;
    float confThreshold_;
    float nmsThreshold_;
    cv::Size input_{640, 640};
};

/// 3 TRACKER
class IouTracker final : public ITracker {
public:
    explicit IouTracker(float iouThreshold = 0.3f, int maxMissed = 10);
    std::vector<Track> update(const std::vector<Detection>& detections) override;
private:
    std::vector<Track> tracks_;
    int nextId_ = 1;
    float iouThreshold_;
    int maxMissed_;
};

/// 4 GEOLOCATOR
class SimpleGeoLocator final : public IGeoLocator {
public:
    explicit SimpleGeoLocator(cv::Size resolution, float nearM = 10.f, float farM = 2000.f, float fovDeg = 70.f);
    void locate(std::vector<Track>& tracks) override;

private:
    cv::Size resolution_;
    float nearM_, farM_;
    float fovDeg_;
};

/// 5 THREAT ASSESSOR
class RuleThreatAssessor final : public IThreatAssessor {
public:
    Assessment assess(const std::vector<Track>& tracks) override;
private:
    static float weightOf(Class c);
    static Threat levelOf(float score);  // Watch/Warning/Critical
};

/// 6 ALERT POLICY
class CooldownAlertPolicy final : public IAlertPolicy {
public:
    CooldownAlertPolicy(int confirmFrames = 3, int cooldownFrames = 90);
    std::optional<Alert> decide(const Assessment& assessment) override;
private:
    int confirmFrames_, cooldownFrames_;
    int streak_ = 0;          // Frames with danger >= Warning
    int lastAlertFrame_ = -1;
    int tick_ = 0;   // NEW
    Threat lastLevel_ = Threat::None;
};

/// 7 ALERT DISPATCHER
class ConsoleAlertDispatcher final : public IAlertDispatcher {
public:
    void send(const Alert& alert) override;
};

}
