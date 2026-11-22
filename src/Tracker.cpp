#include <algorithm>
#include <cstddef>
#include <vector>
#include "vt/Tracker.hpp"

namespace vt::Tracker {

IouTracker::IouTracker(float iouThreshold, int maxMissed)
    : iouThreshold_(iouThreshold), maxMissed_(maxMissed) {}

std::vector<Track> IouTracker::update(const std::vector<Detection>& detections) {
    std::vector<bool> taken(detections.size(), false);

    for (Track& t : tracks_) {
        int best = -1;
        float bestIou = iouThreshold_;
        for (std::size_t j = 0; j < detections.size(); ++j) {
            if (taken[j] || detections[j].cls != t.cls)
                continue;
            const float v = t.box.iou(detections[j].box);
            if (v > bestIou) { bestIou = v; best = static_cast<int>(j); }
        }
        if (best >= 0) {
            taken[best] = true;
            t.box = detections[best].box;
            t.hits++;
            t.missed = 0;
        } else {
            t.missed++;
        }
    }

    for (std::size_t j = 0; j < detections.size(); ++j) {
        if (taken[j])
            continue;
        Track t;
        t.id = nextId_++;
        t.cls = detections[j].cls;
        t.box = detections[j].box;
        t.hits = 1;
        t.missed = 0;
        tracks_.push_back(t);
    }

    tracks_.erase(std::remove_if(tracks_.begin(), tracks_.end(),
                                 [this](const Track& t) { return t.missed > maxMissed_; }),
                  tracks_.end());

    return tracks_;
}

}