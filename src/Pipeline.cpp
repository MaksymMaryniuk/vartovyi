#include "include/vt/Pipeline.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <utility>
#include <opencv2/imgproc.hpp>
#include <opencv2/highgui.hpp>

namespace vt {

namespace { constexpr bool kDebugView = true; }  // temporary debug

Pipeline::Pipeline(std::unique_ptr<IVideoSource> source,
                   std::unique_ptr<IDetector> detector,
                   std::unique_ptr<ITracker> tracker,
                   std::unique_ptr<IGeoLocator> geo,
                   std::unique_ptr<IThreatAssessor> assessor,
                   std::unique_ptr<IAlertPolicy> policy,
                   std::unique_ptr<IAlertDispatcher> dispatcher)
    : source_(std::move(source)), detector_(std::move(detector)), tracker_(std::move(tracker)),
      geo_(std::move(geo)), assessor_(std::move(assessor)), policy_(std::move(policy)),
      dispatcher_(std::move(dispatcher)) {}

std::vector<Track> Pipeline::runStages(const Frame& frame) {
    auto detections = detector_->detect(frame);      // 2. boxes + class + confidence
    auto tracks     = tracker_->update(detections);  // 3. tracks
    geo_->locate(tracks);                            // 4. coordinates
    auto assessment = assessor_->assess(tracks);     // 5. threat level
    if (auto alert = policy_->decide(assessment))    // 6. decision
        dispatcher_->send(*alert);                   // 7. delivery
    return tracks;
}

void Pipeline::processFrame(Frame& frame) {          // synchronous path (tests)
    auto tracks = runStages(frame);
    if (kDebugView)
        drawOverlay(frame, tracks);
}

void Pipeline::workerLoop() {
    try {
        for (;;) {
            Frame job;
            {
                std::unique_lock<std::mutex> lk(mtx_);
                cv_.wait(lk, [this] { return stopping_ || hasPending_; });
                if (stopping_) return;
                job.image  = std::move(pending_.image);
                job.number = pending_.number;
                hasPending_ = false;
            }
            
            const auto t0 = std::chrono::steady_clock::now();
            auto tracks = runStages(job);
            const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::steady_clock::now() - t0).count();
            if (kDebugView)
                std::cerr << "[worker] f" << job.number << ' ' << ms << "ms\n";
                
            {
                std::lock_guard<std::mutex> lk(mtx_);
                lastTracks_ = std::move(tracks);
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "\n[FATAL WORKER CRASH] " << e.what() << "\n";
        std::lock_guard<std::mutex> lk(mtx_);
        stopping_ = true;
        cv_.notify_all();
    } catch (...) {
        std::cerr << "\n[FATAL WORKER CRASH] Невідомий виняток (можливо, segfault в cv::dnn)\n";
        std::lock_guard<std::mutex> lk(mtx_);
        stopping_ = true;
        cv_.notify_all();
    }
}

void Pipeline::run(double maxFps, int stride) {
    using clock = std::chrono::steady_clock;
    const auto period = std::chrono::duration_cast<clock::duration>(
        std::chrono::duration<double>(1.0 / std::max(1.0, maxFps)));
    stride = std::max(1, stride);
    {
        std::lock_guard<std::mutex> lk(mtx_);
        stopping_ = false;
        hasPending_ = false;
        lastTracks_.clear();
    }
    worker_ = std::thread(&Pipeline::workerLoop, this);
    auto stopWorker = [this] {
        { std::lock_guard<std::mutex> lk(mtx_); stopping_ = true; }
        cv_.notify_all();
        if (worker_.joinable()) worker_.join();
    };

    try {
        Frame frame;
        auto next = clock::now();
        while (source_->read(frame)) {               // 1. кадри — у main-потоці
            if (frame.number % stride == 0) {
                std::lock_guard<std::mutex> lk(mtx_);
                pending_.image  = frame.image.clone();  // свій буфер: main малює, воркер читає
                pending_.number = frame.number;
                hasPending_ = true;
                cv_.notify_one();
            }
            if (kDebugView) {
                std::vector<Track> tracks;
                { std::lock_guard<std::mutex> lk(mtx_); tracks = lastTracks_; }
                drawOverlay(frame, tracks);          // останні відомі треки на живому кадрі
                cv::imshow("vt-debug", frame.image);
                if (cv::waitKey(1) == 27) break;     // Esc
            }
            next += period;                          // пейсинг файлу ~реальний час
            std::this_thread::sleep_until(next);
        }
    } catch (...) {
        stopWorker();
        throw;
    }
    stopWorker();
}

void Pipeline::drawOverlay(Frame& frame, const std::vector<Track>& tracks) const {
    static const cv::Scalar kColors[] = {
        {0, 200, 255},    
        {0, 0, 255},     
        {160, 160, 160}, 
        {0, 220, 0}
    };

    for (const Track& t : tracks) {
        const int c = static_cast<int>(t.cls);
        if (c < 0 || c > 3) continue;
       const cv::Rect r(cvRound(t.box.x - t.box.w / 2.f),
                 cvRound(t.box.y - t.box.h / 2.f),
                 cvRound(t.box.w),
                 cvRound(t.box.h));

        cv::rectangle(frame.image, r, kColors[c], t.missed > 0 ? 1 : 2);

        std::string label = "#" + std::to_string(t.id) + ' ' + std::string(name_class(t.cls));
        if (t.geo.has_value()) {
            label += " | " + std::to_string(static_cast<int>(t.geo->distanceM)) + "m, " 
                        + std::to_string(static_cast<int>(t.geo->bearingDeg)) + "deg";
        }

        int base = 0;
        const cv::Size ts = cv::getTextSize(label, cv::FONT_HERSHEY_SIMPLEX, 0.5, 1, &base);
        const cv::Point tl(std::max(0, r.x), std::max(0, r.y - ts.height - base - 4));
        cv::rectangle(frame.image, cv::Rect(tl, cv::Size(ts.width + 4, ts.height + base + 4)),
                      kColors[c], cv::FILLED);
        cv::putText(frame.image, label, tl + cv::Point(2, ts.height + 2),
                    cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 0, 0), 1, cv::LINE_AA);
    }
}
}
