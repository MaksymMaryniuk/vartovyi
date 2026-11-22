#include <algorithm>
#include "vt_core/Types.hpp"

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

}