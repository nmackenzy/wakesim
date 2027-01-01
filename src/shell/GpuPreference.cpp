#include "GpuPreference.h"

#include <windows.h>
#include <winternl.h>  // ntstatus
#include <d3dkmthk.h>
#include <dxgi1_6.h>

#include <algorithm>
#include <optional>

namespace wakesim::gpu {
namespace {

constexpr const wchar_t* kKeyPath = L"Software\\Microsoft\\DirectX\\UserGpuPreferences";

std::string utf8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(n > 0 ? n : 0), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

std::wstring wide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), nullptr, 0);
    std::wstring w(size_t(n > 0 ? n : 0), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), w.data(), n);
    return w;
}

std::string systemMessage(DWORD code) {
    wchar_t* buf = nullptr;
    DWORD n = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                             nullptr, code, 0, reinterpret_cast<wchar_t*>(&buf), 0, nullptr);
    std::wstring w = n && buf ? std::wstring(buf, n) : L"error " + std::to_wstring(code);
    if (buf) LocalFree(buf);
    while (!w.empty() && (w.back() == L'\n' || w.back() == L'\r' || w.back() == L' ' || w.back() == L'.')) w.pop_back();
    return utf8(w);
}

// key = full exe path
std::wstring exePath() {
    std::wstring p(MAX_PATH, L'\0');
    for (;;) {
        DWORD n = GetModuleFileNameW(nullptr, p.data(), DWORD(p.size()));
        if (n == 0) return {};
        if (n < p.size()) {
            p.resize(n);
            return p;
        }
        p.resize(p.size() * 2);
    }
}

std::optional<std::wstring> readValue(const std::wstring& name) {
    DWORD bytes = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, kKeyPath, name.c_str(), RRF_RT_REG_SZ, nullptr, nullptr, &bytes) != ERROR_SUCCESS)
        return std::nullopt;
    std::wstring v(bytes / sizeof(wchar_t) + 1, L'\0');
    if (RegGetValueW(HKEY_CURRENT_USER, kKeyPath, name.c_str(), RRF_RT_REG_SZ, nullptr, v.data(), &bytes) != ERROR_SUCCESS)
        return std::nullopt;
    v.resize(wcsnlen(v.c_str(), v.size()));
    return v;
}

// deletes if absent, returns win32 error
LSTATUS writeValue(const std::wstring& name, const std::optional<std::wstring>& value) {
    if (!value) {
        LSTATUS e = RegDeleteKeyValueW(HKEY_CURRENT_USER, kKeyPath, name.c_str());
        return e == ERROR_FILE_NOT_FOUND ? ERROR_SUCCESS : e;
    }
    return RegSetKeyValueW(HKEY_CURRENT_USER, kKeyPath, name.c_str(), REG_SZ, value->c_str(),
                           DWORD((value->size() + 1) * sizeof(wchar_t)));
}

template <class T> struct Com {
    T* p = nullptr;
    ~Com() {
        if (p) p->Release();
    }
    T** put() { return &p; }
    T* operator->() const { return p; }
};

bool sameLuid(LUID a, LUID b) { return a.LowPart == b.LowPart && a.HighPart == b.HighPart; }

// first hardware adapter for this preference
std::optional<LUID> preferred(IDXGIFactory6* f, DXGI_GPU_PREFERENCE pref) {
    for (UINT i = 0;; ++i) {
        Com<IDXGIAdapter1> a;
        if (FAILED(f->EnumAdapterByGpuPreference(i, pref, __uuidof(IDXGIAdapter1), reinterpret_cast<void**>(a.put()))))
            return std::nullopt;
        DXGI_ADAPTER_DESC1 d{};
        if (SUCCEEDED(a->GetDesc1(&d)) && !(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) return d.AdapterLuid;
    }
}

// kernel role, ignores the stored preference
enum class Hybrid { Unknown, Integrated, Discrete };
Hybrid hybridRole(LUID luid) {
    D3DKMT_OPENADAPTERFROMLUID open{};
    open.AdapterLuid = luid;
    if (D3DKMTOpenAdapterFromLuid(&open) != 0) return Hybrid::Unknown;
    D3DKMT_ADAPTERTYPE type{};
    D3DKMT_QUERYADAPTERINFO q{};
    q.hAdapter = open.hAdapter;
    q.Type = KMTQAITYPE_ADAPTERTYPE;
    q.pPrivateDriverData = &type;
    q.PrivateDriverDataSize = sizeof type;
    const bool ok = D3DKMTQueryAdapterInfo(&q) == 0;
    D3DKMT_CLOSEADAPTER close{};
    close.hAdapter = open.hAdapter;
    D3DKMTCloseAdapter(&close);
    if (!ok) return Hybrid::Unknown;
    return type.HybridDiscrete ? Hybrid::Discrete : type.HybridIntegrated ? Hybrid::Integrated : Hybrid::Unknown;
}

std::vector<GpuAdapter> adapters() {
    std::vector<GpuAdapter> out;
    // loaded at runtime, not imported
    HMODULE dll = LoadLibraryExW(L"dxgi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll) return out;
    using CreateFactory = HRESULT(WINAPI*)(REFIID, void**);
    auto create = reinterpret_cast<CreateFactory>(reinterpret_cast<void*>(GetProcAddress(dll, "CreateDXGIFactory1")));
    {
        Com<IDXGIFactory1> f1;
        if (create && SUCCEEDED(create(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(f1.put())))) {
            Com<IDXGIFactory6> f6;
            std::optional<LUID> low, high;
            if (SUCCEEDED(f1->QueryInterface(__uuidof(IDXGIFactory6), reinterpret_cast<void**>(f6.put())))) {
                low = preferred(f6.p, DXGI_GPU_PREFERENCE_MINIMUM_POWER);
                high = preferred(f6.p, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE);
            }
            std::vector<LUID> seen;
            for (UINT i = 0;; ++i) {
                Com<IDXGIAdapter1> a;
                if (f1->EnumAdapters1(i, a.put()) == DXGI_ERROR_NOT_FOUND) break;
                DXGI_ADAPTER_DESC1 d{};
                if (FAILED(a->GetDesc1(&d)) || (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) continue;
                bool dup = false;
                for (LUID l : seen) dup = dup || sameLuid(l, d.AdapterLuid);
                if (dup) continue;
                seen.push_back(d.AdapterLuid);
                GpuAdapter g;
                g.name = utf8(d.Description);
                const Hybrid role = hybridRole(d.AdapterLuid);
                if (role == Hybrid::Discrete) g.preference = kGpuPrefHighPerformance;
                else if (role == Hybrid::Integrated) g.preference = kGpuPrefPowerSaving;
                // not hybrid: dxgi order
                else if (high && sameLuid(*high, d.AdapterLuid)) g.preference = kGpuPrefHighPerformance;
                else if (low && sameLuid(*low, d.AdapterLuid)) g.preference = kGpuPrefPowerSaving;
                else if (!high)
                    g.reason = "This version of Windows cannot choose the GPU per app.";
                else
                    g.reason = "Windows can only choose between its power-saving and high-performance GPU.";
                out.push_back(std::move(g));
            }
        }
    }
    FreeLibrary(dll);
    // stable order: fast, power saving, others
    auto rank = [](const GpuAdapter& g) {
        return g.preference == kGpuPrefHighPerformance ? 0 : g.preference == kGpuPrefPowerSaving ? 1 : 2;
    };
    std::stable_sort(out.begin(), out.end(), [&](const GpuAdapter& a, const GpuAdapter& b) { return rank(a) < rank(b); });
    return out;
}

}

Listing list() {
    Listing l;
    l.adapters = adapters();
    const std::wstring exe = exePath();
    if (exe.empty()) return l;
    const int pref = parseGpuPreference(utf8(readValue(exe).value_or(L"")));
    for (int i = 0; i < int(l.adapters.size()) && pref != kGpuPrefAuto; ++i)
        if (l.adapters[size_t(i)].preference == pref) l.choice = i;
    return l;
}

std::string applyAndRelaunch(int pref) {
    std::wstring exe = exePath();
    if (exe.empty()) return "Could not find the WakeSim executable: " + systemMessage(GetLastError()) + ".";
    const std::optional<std::wstring> before = readValue(exe);
    const std::string next = withGpuPreference(utf8(before.value_or(L"")), pref);
    const std::optional<std::wstring> after = next.empty() ? std::nullopt : std::optional<std::wstring>(wide(next));
    if (LSTATUS e = writeValue(exe, after); e != ERROR_SUCCESS)
        return "Could not save the GPU choice: " + systemMessage(DWORD(e)) + ".";

    // same exe and arguments
    std::wstring cmd = GetCommandLineW();
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        const std::string why = systemMessage(GetLastError());
        writeValue(exe, before);  // restore
        return "Could not restart WakeSim: " + why + ". The GPU choice was not changed.";
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return {};
}

}
