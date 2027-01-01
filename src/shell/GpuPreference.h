#pragma once
#include <string>
#include <vector>

#include "model/GpuChoice.h"

namespace wakesim::gpu {

struct Listing {
    std::vector<GpuAdapter> adapters;
    int choice = -1;  // -1 = auto
};

// read only
Listing list();

// saves and relaunches, returns the error or empty
std::string applyAndRelaunch(int pref);

}
