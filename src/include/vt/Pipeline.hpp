#pragma once
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include "vt_core/Stages.hpp"

namespace vt {

class Pipeline {
public:
    Pipeline(std::unique_ptr<IVideoSource> source,
             std::unique_ptr<IDetector> detector,
             std::unique_ptr<ITracker> tracker,
             std::unique_ptr<IGeoLocator> geo,
             std::unique_ptr<IThreatAssessor> assessor,
             std::unique_ptr<IAlertPolicy> policy,
             std::unique_ptr<IAlertDispatcher> dispatcher);

    void run(double maxFps = 30.0, int stride = 1);

    void processFrame(Frame& frame);
    void drawOverlay(Frame& frame, const std::vector<Track>& tracks) const;

private:
    std::vector<Track> runStages(const Frame& frame);
    void workerLoop();

    std::unique_ptr<IVideoSource>     source_;
    std::unique_ptr<IDetector>        detector_;
    std::unique_ptr<ITracker>         tracker_;
    std::unique_ptr<IGeoLocator>      geo_;
    std::unique_ptr<IThreatAssessor>  assessor_;
    std::unique_ptr<IAlertPolicy>     policy_;
    std::unique_ptr<IAlertDispatcher> dispatcher_;

    // --- async information ---
    std::thread             worker_;
    std::mutex              mtx_;
    std::condition_variable cv_;
    Frame                   pending_;      // last frame to process (worker reads, main writes)
    bool                    hasPending_ = false;
    bool                    stopping_   = false;
    std::vector<Track>      lastTracks_;   // last result for overlay
};

}