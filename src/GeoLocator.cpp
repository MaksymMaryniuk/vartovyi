#include <algorithm>
#include <vector>
#include "vt/GeoLocator.hpp"

namespace vt::Geo {

SimpleGeoLocator::SimpleGeoLocator(cv::Size resolution, float nearM, float farM, float fovDeg)
    : resolution_(resolution), nearM_(nearM), farM_(farM), fovDeg_(fovDeg) {}

void SimpleGeoLocator::locate(std::vector<Track>& tracks) {
    if (resolution_.width <= 0 || resolution_.height <= 0) return;

    const float halfW = resolution_.width / 2.0f;
    const float H = static_cast<float>(resolution_.height);

    for (auto& track : tracks) {
        GeoRef geo;

        const float yBottom = track.box.y + track.box.h / 2.0f;
        const float t = std::max(0.0f, std::min(1.0f, yBottom / H));
        geo.distanceM = nearM_ * t + farM_ * (1.0f - t);

        const float xNorm = (track.box.x - halfW) / halfW;
        geo.bearingDeg = xNorm * (fovDeg_ / 2.0f);

        track.geo = geo;
    }
}

}