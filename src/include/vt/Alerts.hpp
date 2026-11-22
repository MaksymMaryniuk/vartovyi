#pragma once

#include <optional>
#include "vt_core/Stages.hpp"

namespace vt::Alerts {

/// 6 ALERT POLICY
class CooldownAlertPolicy final : public IAlertPolicy {
public:
    CooldownAlertPolicy(int confirmFrames = 3, int cooldownFrames = 90);
    std::optional<Alert> decide(const Assessment& assessment) override;

private:
    int confirmFrames_, cooldownFrames_;
    int streak_ = 0; // Frames with danger >= Warning
    int lastAlertFrame_ = -1;
    int tick_ = 0;
    config::Threat lastLevel_ = config::Threat::None;
};

/// 7 ALERT DISPATCHER
class ConsoleAlertDispatcher final : public IAlertDispatcher {
public:
    void send(const Alert& alert) override;
};

}