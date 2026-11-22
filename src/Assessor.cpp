#include <algorithm>
#include <string>
#include <vector>
#include "config/ModelConfig.hpp"
#include "vt/Assessor.hpp" // або vt/Assessor.hpp — залежно від назви твого заголовка

namespace vt::Assessor {
namespace {

constexpr float kProximityRefM = 500.f;
constexpr int   kConfirmHits   = 3;

} // namespace

float RuleThreatAssessor::weightOf(config::Class c) {
    switch (c) {
        case config::Class::Vehicle: return 1.0f;
        default:                     return 0.f;
    }
}

config::Threat RuleThreatAssessor::levelOf(float s) {
    if (s >= 0.8f)  return config::Threat::Critical;
    if (s >= 0.55f) return config::Threat::Warning;
    if (s >= 0.3f)  return config::Threat::Watch;
    return config::Threat::None;
}

Assessment RuleThreatAssessor::assess(const std::vector<Track>& tracks) {
    Assessment a;
    for (const auto& t : tracks) {
        if (t.hits < kConfirmHits || !config::isMilitary(t.cls)) continue;
        const float d    = t.geo ? t.geo->distanceM : kProximityRefM;
        const float prox = std::max(0.f, std::min(1.f, 1.f - d / kProximityRefM));
        a.score += weightOf(t.cls) * prox;
        a.trackIds.push_back(t.id);
        a.reason += std::string(config::name_class(t.cls)) + " #" + std::to_string(t.id)
                  + ", ~" + std::to_string(static_cast<int>(d)) + " м, підтв. "
                  + std::to_string(t.hits) + " кадрів; ";
        if (!a.geo || d < a.geo->distanceM) a.geo = t.geo;
    }
    a.level = a.trackIds.empty() ? config::Threat::None : levelOf(a.score);
    if (a.trackIds.empty()) a.reason = "лише цивільні або непідтверджені цілі";
    return a;
}

}