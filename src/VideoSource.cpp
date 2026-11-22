#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include "vt/VideoSource.hpp"

namespace vt::VideoSource {

FileVideoSource::FileVideoSource(const std::string& path) : cap_(path) {
    if (!cap_.isOpened())
        throw std::runtime_error("не вдалося відкрити відео: " + path);
}

bool FileVideoSource::read(Frame& out) {
    cv::Mat image;
    if (!cap_.read(image) || image.empty())
        return false; // false -> EOF
    out.image  = std::move(image);
    out.number = ++counter_;
    return true;
}

CameraVideoSource::CameraVideoSource(int deviceIndex, cv::Size resolution) {
#ifdef __linux__
    cap_.open(deviceIndex, cv::CAP_V4L2); // Linux -> V4L2
#elif defined(_WIN32)
    cap_.open(deviceIndex, cv::CAP_DSHOW); // Windows -> DirectShow
#else
    cap_.open(deviceIndex, cv::CAP_ANY);
#endif
    if (!cap_.isOpened())
        throw std::runtime_error("не вдалося відкрити камеру з індексом " + std::to_string(deviceIndex));
    std::cerr << "[cam] backend=" << cap_.getBackendName() << " index=" << deviceIndex << '\n';
    cap_.set(cv::CAP_PROP_FRAME_WIDTH,  resolution.width);
    cap_.set(cv::CAP_PROP_FRAME_HEIGHT, resolution.height);
    cap_.set(cv::CAP_PROP_BUFFERSIZE, 1); // minimize latency
}

bool CameraVideoSource::read(Frame& out) {
    cv::Mat image;
    if (!cap_.read(image) || image.empty())
        return false; // false -> EOF
    out.image  = std::move(image);
    out.number = ++counter_;
    return true;
}

}