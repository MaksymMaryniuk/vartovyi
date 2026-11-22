#pragma once

#include <string>
#include <vector>
#include <opencv2/core.hpp>
#include <opencv2/dnn.hpp>
#include "vt_core/Stages.hpp"

namespace vt::Detector {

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

}