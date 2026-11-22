#include <iostream>
#include <optional>
#include <string>
#include "config/ModelConfig.hpp"
#include "vt/Alerts.hpp"

namespace vt::Alerts {

CooldownAlertPolicy::CooldownAlertPolicy(int confirmFrames, int cooldownFrames)
    : confirmFrames_(confirmFrames), cooldownFrames_(cooldownFrames) {}

std::optional<Alert> CooldownAlertPolicy::decide(const Assessment& a) {
    tick_++;
    if (a.level >= config::Threat::Warning) streak_++; else streak_ = 0;
    if (streak_ < confirmFrames_) return std::nullopt;
    const bool escalated = a.level > lastLevel_;
    if (lastAlertFrame_ >= 0 && (tick_ - lastAlertFrame_) < cooldownFrames_ && !escalated)
        return std::nullopt;
    lastAlertFrame_ = tick_;
    lastLevel_ = a.level;

    Alert al;
    al.level = a.level;
    al.frameNumber = tick_;
    al.geo = a.geo;
    al.message = std::string("Загроза ") + config::name_threat(a.level) + ": " + a.reason + " Перейдіть в укриття.";
    return al;
}

void ConsoleAlertDispatcher::send(const Alert& al) {
    std::cout << "[ALERT] " << config::name_threat(al.level) << ": " << al.message << '\n';
}

}