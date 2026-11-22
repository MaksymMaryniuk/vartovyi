#pragma once

#include <vector>
#include "vt_core/Stages.hpp"

namespace vt::Assessor {

/// 5 THREAT ASSESSOR
class RuleThreatAssessor final : public IThreatAssessor {
public:
    Assessment assess(const std::vector<Track>& tracks) override;

private:
    static float weightOf(config::Class c);
    static config::Threat levelOf(float score); // Watch/Warning/Critical
};

}