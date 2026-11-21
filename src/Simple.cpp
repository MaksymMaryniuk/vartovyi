#include "include/vt/Simple.hpp"
#include <stdexcept>
#include <utility>
#include <opencv2/imgproc.hpp>
#include <array>
#include <iostream>
#include <algorithm>
#include "include/vt/ModelConfig.hpp"

namespace vt {

cv::Point2f Box::center() const { return {x, y}; }
cv::Point2f Box::bottomCenter() const { return {x, y + h / 2.f}; }

float Box::iou(const Box& o) const {
    const float ax1 = x - w / 2.f, ay1 = y - h / 2.f;
    const float ax2 = x + w / 2.f, ay2 = y + h / 2.f;
    const float bx1 = o.x - o.w / 2.f, by1 = o.y - o.h / 2.f;
    const float bx2 = o.x + o.w / 2.f, by2 = o.y + o.h / 2.f;

    const float iw = std::max(0.f, std::min(ax2, bx2) - std::max(ax1, bx1));
    const float ih = std::max(0.f, std::min(ay2, by2) - std::max(ay1, by1));
    const float inter = iw * ih;
    const float uni = w * h + o.w * o.h - inter;
    return uni > 0.f ? inter / uni : 0.f;
}

// ---------- 1a: VIDEO SOURCE ----------
FileVideoSource::FileVideoSource(const std::string& path) : cap_(path) {
    if (!cap_.isOpened())
        throw std::runtime_error("не вдалося відкрити відео: " + path);
}

bool FileVideoSource::read(Frame& out) {
    cv::Mat image;
    if (!cap_.read(image) || image.empty())
        return false;                       // false -> EOF
    out.image  = std::move(image);
    out.number = ++counter_;
    return true;
}

// ---------- 1b: CAMERA ----------
CameraVideoSource::CameraVideoSource(int deviceIndex, cv::Size resolution) {
#ifdef __linux__
    cap_.open(deviceIndex, cv::CAP_V4L2);   // Linux -> V4L2
#elif defined(_WIN32)
    cap_.open(deviceIndex, cv::CAP_DSHOW);  // Windows -> DirectShow
#else
    cap_.open(deviceIndex, cv::CAP_ANY);
#endif
    if (!cap_.isOpened())
        throw std::runtime_error("не вдалося відкрити камеру з індексом " + std::to_string(deviceIndex));
    std::cerr << "[cam] backend=" << cap_.getBackendName() << " index=" << deviceIndex << '\n';
    cap_.set(cv::CAP_PROP_FRAME_WIDTH,  resolution.width);
    cap_.set(cv::CAP_PROP_FRAME_HEIGHT, resolution.height);
    cap_.set(cv::CAP_PROP_BUFFERSIZE, 1);   // minimize latency
}

bool CameraVideoSource::read(Frame& out) {
    cv::Mat image;
    if (!cap_.read(image) || image.empty())
        return false;                       // false -> EOF
    out.image  = std::move(image);
    out.number = ++counter_;
    return true;
}

// ---------- 2 DETECTOR ----------

namespace {

constexpr float kMinBoxAreaPx = 100.f;


struct Letterbox { float scale = 1.f; float padX = 0.f; float padY = 0.f; };

cv::Mat letterbox(const cv::Mat& src, const cv::Size& target, Letterbox& lb) {
    lb.scale = std::min(static_cast<float>(target.width)  / src.cols,
                        static_cast<float>(target.height) / src.rows);
    const int w = static_cast<int>(std::round(src.cols * lb.scale));
    const int h = static_cast<int>(std::round(src.rows * lb.scale));
    const int padLeft = (target.width  - w) / 2;
    const int padTop  = (target.height - h) / 2;
    lb.padX = static_cast<float>(padLeft);
    lb.padY = static_cast<float>(padTop);

    cv::Mat resized;
    cv::resize(src, resized, cv::Size(w, h));
    cv::Mat padded;
    cv::copyMakeBorder(resized, padded,
                       padTop,  target.height - h - padTop,
                       padLeft, target.width  - w - padLeft,
                       cv::BORDER_CONSTANT, cv::Scalar(114, 114, 114));
    return padded;
}

}

YoloDetector::YoloDetector(const std::string& onnxPath, float confThreshold, float nmsThreshold)
    : confThreshold_(confThreshold), nmsThreshold_(nmsThreshold) {
    net_ = cv::dnn::readNetFromONNX(onnxPath);
    if (net_.empty())
        throw std::runtime_error("не вдалося завантажити модель: " + onnxPath);
    net_.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
    net_.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
}

std::vector<Detection> YoloDetector::detect(const Frame& frame) {
    if (frame.image.empty())
        return {};

    Letterbox lb;
    const cv::Mat padded = letterbox(frame.image, input_, lb);
    const cv::Mat blob = cv::dnn::blobFromImage(padded, 1.0 / 255.0, input_,
                                                cv::Scalar(), /*swapRB=*/true, /*crop=*/false);

    net_.setInput(blob);
    cv::Mat out = net_.forward();
    if (out.empty() || !out.isContinuous())
        out = out.clone();

    int numClasses = 0;
    bool hasObjectness = false;
    cv::Mat pred;

    if (out.dims == 3) {
        const int A = out.size[1];
        const int B = out.size[2];
        cv::Mat flat(A, B, CV_32F, out.ptr<float>());

        if (A > 100 && B <= 100) {
            pred = flat;             
            numClasses = B - 4;
            hasObjectness = (B - numClasses == 5);
        } else if (B > 100 && A <= 100) {
            pred = flat.t();
            numClasses = A - 4;
            hasObjectness = (A - numClasses == 5);
        } else {
            throw std::runtime_error("Невідома форма виходу моделі: " + 
                                     std::to_string(A) + "x" + std::to_string(B));
        }
    } else if (out.dims == 2) {
        pred = out;
        throw std::runtime_error("2D вихід ONNX поки не підтримується, експортуй з transpose=False");
    } else {
        throw std::runtime_error("непідтримувана форма виходу моделі: dims=" + std::to_string(out.dims));
    }

    const int channels = pred.cols;
    if (channels != 4 + numClasses && !hasObjectness) {
        throw std::runtime_error("Парсинг не співпав: каналів=" + std::to_string(channels) + 
                                 ", визначено класів=" + std::to_string(numClasses));
    }

    std::vector<float> clsThr(numClasses, confThreshold_);

    std::vector<cv::Rect> boxes;
    std::vector<float> confidences;
    std::vector<int> classIds;
    const auto& mapping = vt::modelClassMapping();

    for (int i = 0; i < pred.rows; ++i) {
        const float* row = pred.ptr<float>(i);
        const float* scores = row + 4 + (hasObjectness ? 1 : 0);

        int bestClass = 0;
        float bestScore = scores[0];
        for (int c = 1; c < numClasses; ++c) {
            if (scores[c] > bestScore) { bestScore = scores[c]; bestClass = c; }
        }

        const float conf = hasObjectness ? row[4] * bestScore : bestScore;
        if (conf < clsThr[bestClass])
            continue;

        const float cx = (row[0] - lb.padX) / lb.scale;
        const float cy = (row[1] - lb.padY) / lb.scale;
        const float bw = row[2] / lb.scale;
        const float bh = row[3] / lb.scale;
        if (bw <= 1.f || bh <= 1.f)
            continue;

        cv::Rect rect(cvRound(cx - bw / 2.f), cvRound(cy - bh / 2.f), cvRound(bw), cvRound(bh));
        rect &= cv::Rect(0, 0, frame.image.cols, frame.image.rows);
        if (rect.width <= 0 || rect.height <= 0 || static_cast<float>(rect.area()) < kMinBoxAreaPx)
            continue;

        boxes.push_back(rect);
        confidences.push_back(conf);
        classIds.push_back(bestClass);
    }

    std::vector<int> keep;
    cv::dnn::NMSBoxes(boxes, confidences, 0.f, nmsThreshold_, keep);

    std::vector<Detection> result;
    result.reserve(keep.size());
    for (int idx : keep) {
        const cv::Rect& r = boxes[idx];
        Detection d;
        d.box  = Box{r.x + r.width / 2.f, r.y + r.height / 2.f,
                     static_cast<float>(r.width), static_cast<float>(r.height)};
        if (classIds[idx] >= 0 && classIds[idx] < static_cast<int>(mapping.size())) {
            d.cls = mapping[classIds[idx]];
        } else {
            continue; 
        }
        
        d.conf = confidences[idx];
        result.push_back(d);
    }
    return result;
}

// ---------- 3 TRACKER ----------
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


// ---------- 4 GEOLOCATOR ----------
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

// ---------- 5 THREAT ASSESSOR ----------
namespace {
constexpr float kProximityRefM = 500.f;
constexpr int   kConfirmHits   = 3;
}

float RuleThreatAssessor::weightOf(Class c) {
    switch (c) {
        case Class::Vehicle: return 1.0f;  
        default:             return 0.f;  
    }
}
Threat RuleThreatAssessor::levelOf(float s) {
    if (s >= 0.8f)  return Threat::Critical;
    if (s >= 0.55f) return Threat::Warning;
    if (s >= 0.3f)  return Threat::Watch;
    return Threat::None;
}
Assessment RuleThreatAssessor::assess(const std::vector<Track>& tracks) {
    Assessment a;
    for (const auto& t : tracks) {
        if (t.hits < kConfirmHits || !isMilitary(t.cls)) continue;
        const float d    = t.geo ? t.geo->distanceM : kProximityRefM;
        const float prox = std::max(0.f, std::min(1.f, 1.f - d / kProximityRefM));
        a.score += weightOf(t.cls) * prox;
        a.trackIds.push_back(t.id);
        a.reason += std::string(name_class(t.cls)) + " #" + std::to_string(t.id)
                  + ", ~" + std::to_string(static_cast<int>(d)) + " м, підтв. "
                  + std::to_string(t.hits) + " кадрів; ";
        if (!a.geo || d < a.geo->distanceM) a.geo = t.geo;  
    }
    a.level = a.trackIds.empty() ? Threat::None : levelOf(a.score);
    if (a.trackIds.empty()) a.reason = "лише цивільні або непідтверджені цілі";
    return a;
}

// ---------- 6 ALERT POLICY ----------
CooldownAlertPolicy::CooldownAlertPolicy(int confirmFrames, int cooldownFrames)
    : confirmFrames_(confirmFrames), cooldownFrames_(cooldownFrames) {}
    
std::optional<Alert> CooldownAlertPolicy::decide(const Assessment& a) {
    tick_++;
    if (a.level >= Threat::Warning) streak_++; else streak_ = 0;
    if (streak_ < confirmFrames_) return std::nullopt;                
    const bool escalated = a.level > lastLevel_;
    if (lastAlertFrame_ >= 0 && (tick_ - lastAlertFrame_) < cooldownFrames_ && !escalated)
        return std::nullopt;                                         
    lastAlertFrame_ = tick_; lastLevel_ = a.level;
    Alert al;
    al.level = a.level; al.frameNumber = tick_; al.geo = a.geo;
    al.message = std::string("Загроза ") + name_threat(a.level) + ": " + a.reason + " Перейдіть в укриття.";
    return al;
}

// ---------- 7 ALERT DISPATCHER ----------
void ConsoleAlertDispatcher::send(const Alert& al) {
    std::cout << "[ALERT] " << name_threat(al.level) << ": " << al.message << '\n';
}


}
