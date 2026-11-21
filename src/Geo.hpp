#pragma once
#include <cmath>
#include <utility>
#include <algorithm>

namespace vt::geo {
constexpr double kPi = 3.14159265358979323846;
constexpr double kEarthKm = 6371.0;
inline double rad(double d){ return d * kPi / 180.0; }
inline double deg(double r){ return r * 180.0 / kPi; }

inline double haversineKm(double la1, double lo1, double la2, double lo2) {
    double dlat = rad(la2 - la1), dlon = rad(lo2 - lo1);
    double a = std::sin(dlat/2)*std::sin(dlat/2)
             + std::cos(rad(la1))*std::cos(rad(la2))*std::sin(dlon/2)*std::sin(dlon/2);
    return 2 * kEarthKm * std::asin(std::min(1.0, std::sqrt(a)));
}

inline std::pair<double,double> destination(double lat, double lon, double distM, double azDeg) {
    double d = distM / 1000.0 / kEarthKm, az = rad(azDeg);
    double la1 = rad(lat), lo1 = rad(lon);
    double la2 = std::asin(std::sin(la1)*std::cos(d) + std::cos(la1)*std::sin(d)*std::cos(az));
    double lo2 = lo1 + std::atan2(std::sin(az)*std::sin(d)*std::cos(la1),
                                  std::cos(d) - std::sin(la1)*std::sin(la2));
    return { deg(la2), deg(lo2) };
}
}