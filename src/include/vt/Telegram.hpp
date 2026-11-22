#pragma once
#include <atomic>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include "vt_core/Stages.hpp"

namespace vt::Telegram {
class TelegramDispatcher final : public IAlertDispatcher {
public:
    TelegramDispatcher(std::string token, double camLat, double camLon,
                       double camHeadingDeg, double defaultRadiusKm);
    ~TelegramDispatcher() override;
    void send(const Alert& alert) override;
private:
    struct Sub { double lat = 0, lon = 0, radiusKm = 5; bool hasLoc = false; };
    void pollLoop();
    void handleUpdate(const std::string& body);
    std::string httpGet(const std::string& url);
    std::string httpPost(const std::string& url, const std::string& json);
    void reply(long long chat, const std::string& text);

    std::string token_, base_;
    double camLat_, camLon_, camHeading_, defRadius_;
    std::mutex mtx_;
    std::map<long long, Sub> subs_;
    std::thread worker_;
    std::atomic<bool> running_{true};
    long long offset_ = 0;
};
}