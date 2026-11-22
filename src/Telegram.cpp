#include "vt_core/Types.hpp"
#include "vt/Telegram.hpp"
#include "vt/Geo.hpp"
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <iostream>
#include <sstream>

namespace vt {
using json = nlohmann::json;

static size_t writeCb(char* p, size_t s, size_t n, void* ud) {
    static_cast<std::string*>(ud)->append(p, s * n); return s * n;
}

vt::Telegram::TelegramDispatcher::TelegramDispatcher(std::string token, double camLat, double camLon,
                                       double camHeadingDeg, double defaultRadiusKm)
    : token_(std::move(token)), base_("https://api.telegram.org/bot" + token_),
      camLat_(camLat), camLon_(camLon), camHeading_(camHeadingDeg), defRadius_(defaultRadiusKm) {
    curl_global_init(CURL_GLOBAL_DEFAULT);
    worker_ = std::thread(&TelegramDispatcher::pollLoop, this);
}
vt::Telegram::TelegramDispatcher::~TelegramDispatcher() {
    running_ = false;
    if (worker_.joinable()) worker_.join();
    curl_global_cleanup();
}


std::string vt::Telegram::TelegramDispatcher::httpGet(const std::string& url) {
    std::string out;
    CURL* c = curl_easy_init();
    if (!c) {
        std::cerr << "[tg http] curl_easy_init failed\n";
        return out;
    }
    curl_easy_setopt(
    c,
    CURLOPT_CAINFO,
    "C:\\msys64\\ucrt64\\etc\\ssl\\certs\\ca-bundle.crt");

    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, writeCb);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &out);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 15L);

    CURLcode res = curl_easy_perform(c);

    long status = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);

    if (res != CURLE_OK) {
        std::cerr << "[tg http GET] "
                  << curl_easy_strerror(res) << '\n';
    }

    std::cerr << "[tg HTTP GET] status=" << status
              << " response=" << out << '\n';

    curl_easy_cleanup(c);
    return out;
}


std::string vt::Telegram::TelegramDispatcher::httpPost(
    const std::string& url,
    const std::string& body
) {
    std::string out;
    CURL* c = curl_easy_init();
    if (!c) {
        std::cerr << "[tg http] curl_easy_init failed\n";
        return out;
    }
    curl_easy_setopt(
    c,
    CURLOPT_CAINFO,
    "C:\\msys64\\ucrt64\\etc\\ssl\\certs\\ca-bundle.crt"
);

    curl_slist* h = nullptr;
    h = curl_slist_append(h, "Content-Type: application/json");

    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, h);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, writeCb);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &out);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 15L);

    CURLcode res = curl_easy_perform(c);

    long status = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);

    if (res != CURLE_OK) {
        std::cerr << "[tg http POST] "
                  << curl_easy_strerror(res) << '\n';
    }

    std::cerr << "[tg HTTP POST] status=" << status
              << " response=" << out << '\n';

    curl_slist_free_all(h);
    curl_easy_cleanup(c);
    return out;
}

void vt::Telegram::TelegramDispatcher::reply(long long chat, const std::string& text) {
    json j = {{"chat_id", chat}, {"text", text}};
    httpPost(base_ + "/sendMessage", j.dump());
}

void vt::Telegram::TelegramDispatcher::pollLoop() {
    while (running_) {
        try {
            auto body = httpGet(base_ + "/getUpdates?timeout=5&offset=" + std::to_string(offset_));
            if (body.empty()) continue;
            handleUpdate(body);
        } catch (const std::exception& e) {
            std::cerr << "[tg poll] " << e.what() << '\n';
        } catch (...) { std::cerr << "[tg poll] unknown\n"; }
    }
}

void vt::Telegram::TelegramDispatcher::handleUpdate(const std::string& body) {
    auto j = json::parse(body, nullptr, false);
    if (j.is_discarded() || !j.value("ok", false)) return;
    for (const auto& u : j["result"]) {
        offset_ = u["update_id"].get<long long>() + 1;
        if (!u.contains("message")) continue;
        const auto& m = u["message"];
        const long long chat = m["chat"]["id"].get<long long>();
        std::lock_guard<std::mutex> lk(mtx_);
        auto& sub = subs_[chat];
        if (sub.radiusKm <= 0) sub.radiusKm = defRadius_;

        if (m.contains("location")) {
            sub.lat = m["location"]["latitude"]; sub.lon = m["location"]["longitude"];
            sub.hasLoc = true;
            reply(chat, "Локацію оновлено. Радіус: " + std::to_string(sub.radiusKm) + " км. /radius N — змінити.");
        } else if (m.contains("text")) {
            const std::string t = m["text"];
            if (t.rfind("/start", 0) == 0) {
                reply(chat, "Надішли свою геолокацію (attach->Location) або /setloc lat lon. /radius N — радіус тривоги. /stop — відписка.");
            } else if (t.rfind("/setloc", 0) == 0) {
                std::istringstream is(t.substr(7)); double la, lo;
                if (is >> la >> lo) { sub.lat = la; sub.lon = lo; sub.hasLoc = true; reply(chat, "Локацію задано."); }
                else reply(chat, "Формат: /setloc 50.45 30.52");
            } else if (t.rfind("/radius", 0) == 0) {
                std::istringstream is(t.substr(7)); double r;
                if (is >> r && r > 0) { sub.radiusKm = r; reply(chat, "Радіус: " + std::to_string(r) + " км."); }
                else reply(chat, "Формат: /radius 5");
            } else if (t.rfind("/stop", 0) == 0) {
                subs_.erase(chat); reply(chat, "Відписано.");
            } else if (t.rfind("/where", 0) == 0) {
                if (sub.hasLoc) {
                    double d = geo::haversineKm(camLat_, camLon_, sub.lat, sub.lon);
                    reply(chat, "Камера: " + std::to_string(camLat_) + "," + std::to_string(camLon_)
                              + ". Ти за " + std::to_string(d) + " км від камери.");
                } else reply(chat, "Спершу надішли локацію.");
            }
        }
    }
}

void vt::Telegram::TelegramDispatcher::send(const Alert& al) {
    try {
        if (!al.geo) return;
        // камера-відносна ціль -> абсолютна точка
        auto [tLat, tLon] = geo::destination(camLat_, camLon_, al.geo->distanceM,
                                             camHeading_ + al.geo->bearingDeg);
        std::lock_guard<std::mutex> lk(mtx_);
        for (const auto& [chat, sub] : subs_) {
            if (!sub.hasLoc) continue;
            const double d = geo::haversineKm(tLat, tLon, sub.lat, sub.lon);
            if (d <= sub.radiusKm)
                reply(chat, al.message + "\nЦіль за ~" + std::to_string(d) + " км від тебе.");
        }
    } catch (const std::exception& e) {
        std::cerr << "[tg send] " << e.what() << '\n';
    }
}
}