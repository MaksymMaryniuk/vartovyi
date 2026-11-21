#pragma once
#include <string>
#include <unordered_map>
#include <fstream>
#include <cctype>
#include <algorithm>

namespace vt {
class Env {
public:
    explicit Env(const std::string& path = ".env") {
        std::ifstream f(path);
        std::string line;
        while (std::getline(f, line)) {
            if (auto h = line.find('#'); h != std::string::npos) line = line.substr(0, h);
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
            if (v.size() >= 2 && (v.front() == '"' || v.front() == '\'') && v.back() == v.front())
                v = v.substr(1, v.size() - 2);
            if (!k.empty()) kv_[k] = v;
        }
    }
    std::string get(const std::string& k, const std::string& def = "") const {
        auto it = kv_.find(k); return it == kv_.end() ? def : it->second;
    }
    double num(const std::string& k, double def) const {
        auto s = get(k); if (s.empty()) return def;
        try { return std::stod(s); } catch (...) { return def; }
    }
private:
    static std::string trim(std::string s) {
        auto ns = [](unsigned char c){ return !std::isspace(c); };
        s.erase(s.begin(), std::find_if(s.begin(), s.end(), ns));
        s.erase(std::find_if(s.rbegin(), s.rend(), ns).base(), s.end());
        return s;
    }
    std::unordered_map<std::string, std::string> kv_;
};
}