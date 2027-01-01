#pragma once
#include <string>
#include <vector>

namespace wakesim {

// windows values
inline constexpr int kGpuPrefAuto = 0;
inline constexpr int kGpuPrefPowerSaving = 1;
inline constexpr int kGpuPrefHighPerformance = 2;

struct GpuAdapter {
    std::string name;
    int preference = kGpuPrefAuto;  // 0 = not selectable
    std::string reason;             // why not selectable
};

struct GpuInfo {
    bool listed = false;
    std::vector<GpuAdapter> adapters;
    int choice = -1;                   // -1 = auto
    std::string renderer;
    std::string error;                 // last failure
};

// 0 if absent or invalid
int parseGpuPreference(const std::string& value);

// keeps other entries, empty = delete value
std::string withGpuPreference(const std::string& value, int pref);

}
