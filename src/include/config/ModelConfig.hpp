#pragma once
#include <vector>

namespace config {

// All model classes (must be equal to the num of models output aka data.yaml)
enum class Class { 
    Person = 0, 
    Vehicle = 1 
};

enum class Threat { None, Watch, Warning, Critical };

inline bool isMilitary(Class c) { 
    return c == Class::Vehicle; 
}

inline const std::vector<Class>& modelClassMapping() {
    static const std::vector<Class> mapping_classes = {
        Class::Person,
        Class::Vehicle
    };

    return mapping_classes;
}

inline const char* name_class(Class c) {
    switch (c) {
        case Class::Vehicle: return "military-vehicle";
        case Class::Person:  return "person";
        default:             return "unknown";
    }
}

inline const char* name_threat(Threat t) {
    switch (t) {
        case Threat::None:     return "NONE";
        case Threat::Watch:    return "WATCH";
        case Threat::Warning:  return "WARNING";
        case Threat::Critical: return "CRITICAL";
    }
    return "?";
}

}