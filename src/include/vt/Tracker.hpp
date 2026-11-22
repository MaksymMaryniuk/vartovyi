#pragma once

#include <vector>
#include "vt_core/Stages.hpp"

namespace vt::Tracker {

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

}