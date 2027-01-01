#include "model/GpuChoice.h"

#include <cctype>

namespace wakesim {
namespace {

constexpr const char* kKey = "GpuPreference";

// name=value;
std::vector<std::string> entries(const std::string& value) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= value.size()) {
        size_t end = value.find(';', start);
        if (end == std::string::npos) end = value.size();
        if (end > start) out.push_back(value.substr(start, end - start));
        start = end + 1;
    }
    return out;
}

bool isGpuEntry(const std::string& e) {
    const std::string k = kKey;
    if (e.size() < k.size() + 1 || e[k.size()] != '=') return false;
    for (size_t i = 0; i < k.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(e[i])) != std::tolower(static_cast<unsigned char>(k[i])))
            return false;
    return true;
}

}

int parseGpuPreference(const std::string& value) {
    for (const std::string& e : entries(value)) {
        if (!isGpuEntry(e)) continue;
        const std::string v = e.substr(std::string(kKey).size() + 1);
        if (v == "1") return kGpuPrefPowerSaving;
        if (v == "2") return kGpuPrefHighPerformance;
        return kGpuPrefAuto;
    }
    return kGpuPrefAuto;
}

std::string withGpuPreference(const std::string& value, int pref) {
    std::string out;
    if (pref == kGpuPrefPowerSaving || pref == kGpuPrefHighPerformance)
        out = std::string(kKey) + "=" + std::to_string(pref) + ";";
    for (const std::string& e : entries(value))
        if (!isGpuEntry(e)) out += e + ";";
    return out;
}

}
