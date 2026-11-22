#pragma once

#include <string>
#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>
#include "vt_core/Stages.hpp"

namespace vt::VideoSource {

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

}