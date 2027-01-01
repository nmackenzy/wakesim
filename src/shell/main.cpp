#include <windows.h>

#include <exception>
#include <string>

#include "App.h"
#include "Errors.h"

// request the discrete gpu
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

namespace {

void errorBox(const std::string& msg) {
    int n = MultiByteToWideChar(CP_UTF8, 0, msg.c_str(), -1, nullptr, 0);
    std::wstring w(size_t(n > 0 ? n : 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, msg.c_str(), -1, w.data(), n);
    MessageBoxW(nullptr, w.c_str(), L"WakeSim", MB_OK | MB_ICONERROR);
}

}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    // no cuda cache files
    SetEnvironmentVariableW(L"CUDA_CACHE_DISABLE", L"1");
    try {
        wakesim::App app;
        return app.run();
    } catch (const wakesim::GlUnavailableError& e) {
        errorBox(e.what());
    } catch (const std::exception& e) {
#ifdef WAKESIM_DEV
        errorBox(e.what());
#else
        (void)e;
        errorBox("WakeSim failed to initialise the GPU.");
#endif
    }
    return 1;
}
