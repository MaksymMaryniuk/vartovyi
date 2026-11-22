#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>
#include <opencv2/imgproc.hpp>
#include "config/ModelConfig.hpp"
#include "vt/Detector.hpp"

namespace vt::Detector {
namespace {

constexpr float kMinBoxAreaPx = 100.f;

struct Letterbox {
    float scale = 1.f;
    float padX = 0.f;
    float padY = 0.f;
};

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

} // namespace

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
    const auto& mapping = config::modelClassMapping();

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
        d.box = Box{r.x + r.width / 2.f, r.y + r.height / 2.f,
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

}