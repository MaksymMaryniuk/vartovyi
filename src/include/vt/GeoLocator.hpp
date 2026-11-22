#pragma once

#include <vector>
#include <opencv2/core.hpp>
#include "vt_core/Stages.hpp"

namespace vt::Geo {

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

}