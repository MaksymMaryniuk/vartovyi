#pragma once
#include <optional>
#include <string>
#include <vector>
#include <opencv2/core.hpp>
#include "ModelConfig.hpp" 

namespace vt {

const char* name(Class c);
inline bool isMilitary(Class c);

enum class Threat { None, Watch, Warning, Critical };
const char* name(Threat t);

struct Box {
    float x = 0, y = 0, w = 0, h = 0;
    cv::Point2f center() const;
    cv::Point2f bottomCenter() const;     
    float iou(const Box& other) const;   
};

struct Detection { Box box; Class cls = Class::Vehicle; float conf = 0.f; };

struct GeoRef { float distanceM = 0.f; float bearingDeg = 0.f; };

struct Track {
    int id = 0;
    Class cls = Class::Vehicle;
    Box box;
    int hits = 0;                        
    int missed = 0;                      
    std::optional<GeoRef> geo;  
};

struct Frame { cv::Mat image; int number = 0; };

struct Assessment {
    Threat level = Threat::None;
    float score = 0.f;
    std::vector<int> trackIds;
    std::string reason;
    std::optional<GeoRef> geo;      // nearest confirmed target
};
struct Alert {
    Threat level = Threat::Watch;
    std::string message;
    int frameNumber = 0;
    std::optional<GeoRef> geo;      // camera-relative georeference of the target
};

}
