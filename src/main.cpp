#include <iostream>
#include <string>
#include "include/vt/Pipeline.hpp"
#include "include/vt/Simple.hpp"
#include "include/vt/Env.hpp"
#include "include/vt/Telegram.hpp"


static std::unique_ptr<vt::IVideoSource> makeSource(const std::string& spec) {
    if (spec.rfind("camera", 0) == 0) {
        int index = 0;
        const auto pos = spec.find(':');
        if (pos != std::string::npos)
            index = std::stoi(spec.substr(pos + 1));
        return std::make_unique<vt::CameraVideoSource>(index);
    }
    return std::make_unique<vt::FileVideoSource>(spec);
}


/// Launch: ./vartovyi <video.mp4 | camera[:N]> <yolov9c.onnx>
int main(int argc, char** argv) {
    if (argc < 3) {
        std::cout << "usage: vartovyi <video.mp4 | rtsp://... | camera[:N]> <model.onnx>\n"
                  << "  ./vartovyi patrol.mp4 export/yolov9c.onnx\n"
                  << "  ./vartovyi camera:0   export/yolov9c.onnx\n";
        return 1;
    }
    try {
        vt::Env env;
        const std::string token = env.get("TG_BOT_TOKEN");
        std::unique_ptr<vt::IAlertDispatcher> dispatcher;
        if (token.empty()) {
            std::cerr << "[cfg] немає TG_BOT_TOKEN — fallback на консоль\n";
            dispatcher = std::make_unique<vt::ConsoleAlertDispatcher>();
        } else {
            dispatcher = std::make_unique<vt::TelegramDispatcher>(
                token, env.num("CAM_LAT", 0), env.num("CAM_LON", 0),
                env.num("CAM_HEADING_DEG", 0), env.num("DEFAULT_RADIUS_KM", 5));
        }
        vt::Pipeline pipeline(
            makeSource(argv[1]),
            std::make_unique<vt::YoloDetector>(argv[2], 0.6f, 0.45f),
            std::make_unique<vt::IouTracker>(0.2f, 5),
            std::make_unique<vt::SimpleGeoLocator>(cv::Size(959, 719), 10.f, 2000.f, 70.f),
            std::make_unique<vt::RuleThreatAssessor>(),
            std::make_unique<vt::CooldownAlertPolicy>(),
            std::move(dispatcher));
        pipeline.run();
    } catch (const std::exception& e) {
        std::cerr << "[fatal] " << e.what() << '\n';
        return 2;
    }
    return 0;
}
