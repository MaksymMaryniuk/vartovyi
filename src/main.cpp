#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

#include "vt/Alerts.hpp"
#include "vt/Assessor.hpp"
#include "vt/Detector.hpp"
#include "vt/Env.hpp"
#include "vt/GeoLocator.hpp"
#include "vt/Pipeline.hpp"
#include "vt/Telegram.hpp"
#include "vt/Tracker.hpp"
#include "vt/VideoSource.hpp"

namespace {

std::unique_ptr<vt::IVideoSource> makeSource(const std::string& spec) {
    if (spec.rfind("camera", 0) == 0) {
        int index = 0;
        const auto pos = spec.find(':');
        if (pos != std::string::npos) {
            index = std::stoi(spec.substr(pos + 1));
        }
        return std::make_unique<vt::VideoSource::CameraVideoSource>(index);
    }
    return std::make_unique<vt::VideoSource::FileVideoSource>(spec);
}

std::unique_ptr<vt::IAlertDispatcher> makeDispatcher(const vt::Env& env) {
    const std::string token = env.get("TG_BOT_TOKEN");
    if (token.empty()) {
        std::cerr << "[cfg] немає TG_BOT_TOKEN — fallback на консоль\n";
        return std::make_unique<vt::Alerts::ConsoleAlertDispatcher>();
    }
    return std::make_unique<vt::Telegram::TelegramDispatcher>(
        token,
        env.num("CAM_LAT", 0),
        env.num("CAM_LON", 0),
        env.num("CAM_HEADING_DEG", 0),
        env.num("DEFAULT_RADIUS_KM", 5));
}

} // namespace

/// Launch: ./vartovyi <video.mp4 | camera[:N]> <yolov9c.onnx>
int main(int argc, char** argv) {
    if (argc < 3) {
        std::cout << "usage: vartovyi <video.mp4 | rtsp://... | camera[:N]> <model.onnx>\n"
                  << "  ./vartovyi patrol.mp4 export/yolov9c.onnx\n"
                  << "  ./vartovyi camera:0   export/yolov9c.onnx\n";
        return 1;
    }

    try {
        const vt::Env env;
        vt::Pipeline pipeline(
            makeSource(argv[1]),
            std::make_unique<vt::Detector::YoloDetector>(argv[2], 0.6f, 0.45f),
            std::make_unique<vt::Tracker::IouTracker>(0.2f, 5),
            std::make_unique<vt::Geo::SimpleGeoLocator>(cv::Size(959, 719), 10.f, 2000.f, 70.f),
            std::make_unique<vt::Assessor::RuleThreatAssessor>(),
            std::make_unique<vt::Alerts::CooldownAlertPolicy>(),
            makeDispatcher(env));

        pipeline.run();
    } catch (const std::exception& e) {
        std::cerr << "[fatal] " << e.what() << '\n';
        return 2;
    }

    return 0;
}