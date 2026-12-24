#include "types_data.h"
#include "live_code.h"
#include "data_loader.h"

#include <cstdio>
#include <cstring>
#include <mutex>

namespace jm {

// GTA VI build 1.0.2.1 native _UNNAMED::_0x0D3B02C0A1B2C9A8 (RVA 0x445E290):
// Reads live safe / keypad / vault digits into T2019 buffer (f_4..f_20 = digits, f_24 = count).
constexpr uint64_t kNativeGetSafeCode = 0x0D3B02C0A1B2C9A8ull;

static std::mutex g_liveMu;
static LiveSafeCode g_live{};
static bool g_liveNeedsLog = false;
static uint32_t g_lastLoggedSafeId = 0;

static bool isReadableMemory(const void* ptr, size_t bytes) {
    if (!ptr) return false;
    const uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);
    if (addr < 0x10000ull) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(ptr, &mbi, sizeof(mbi))) return false;
    if (mbi.State != MEM_COMMIT) return false;
    const DWORD prot = mbi.Protect & 0xFFu;
    if (prot == PAGE_NOACCESS || (mbi.Protect & PAGE_GUARD)) return false;
    const uintptr_t end = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    return (addr + bytes) <= end;
}

static bool extractCodeFromT2019(const uint8_t* raw, int* outCount, int outDigits[8]) {
    // RAGE 9 managed objects may have 0, 8, 16, or 24-byte header before f_0.
    // T2019 layout: digits at +0x04..+0x20 (8 x int32), digitCount at +0x24 (int32).
    static const size_t kHeaders[] = {0, 8, 16, 24};
    for (size_t hdr : kHeaders) {
        int32_t cnt = 0;
        std::memcpy(&cnt, raw + hdr + 0x24, sizeof(cnt));
        if (cnt < 3 || cnt > 8) continue;

        bool allKeypad = true;
        bool allDial = true;
        int32_t d[8] = {};
        for (int i = 0; i < cnt; ++i) {
            std::memcpy(&d[i], raw + hdr + 0x04 + static_cast<size_t>(i) * 4, sizeof(int32_t));
            if (d[i] < 0 || d[i] > 9) allKeypad = false;
            if (d[i] < 0 || d[i] > 99) allDial = false;
        }
        if (!allKeypad && !allDial) continue;
        *outCount = cnt;
        for (int i = 0; i < cnt; ++i) outDigits[i] = d[i];
        return true;
    }
    return false;
}

// Called by ViceHook after game script invokes 0x0D3B02C0A1B2C9A8 (no natives / no WAIT here)
static void onSafeCodeNative(uint64_t, const uint64_t* args, int argc, const uint64_t* ret) {
    if (!args || argc < 2) return;
    if (ret && (ret[0] & 0xFFull) == 0) return;

    const uint32_t safeId = static_cast<uint32_t>(args[0]);
    const uint8_t* ptr = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(args[1]));
    if (!isReadableMemory(ptr, 0x48)) return;

    int cnt = 0;
    int digits[8] = {};
    if (!extractCodeFromT2019(ptr, &cnt, digits)) return;

    bool isDial = false;
    for (int i = 0; i < cnt; ++i) {
        if (digits[i] > 9) { isDial = true; break; }
    }

    char fmt[64] = {};
    size_t pos = 0;
    for (int i = 0; i < cnt && pos + 6 < sizeof(fmt); ++i) {
        if (i > 0) {
            if (isDial) { fmt[pos++] = ' '; fmt[pos++] = '-'; fmt[pos++] = ' '; }
            else { fmt[pos++] = ' '; fmt[pos++] = ' '; }
        }
        int n = std::snprintf(fmt + pos, sizeof(fmt) - pos, isDial ? "%02d" : "%d", digits[i]);
        if (n > 0) pos += static_cast<size_t>(n);
    }

    const uint64_t now = GetTickCount64();
    std::lock_guard<std::mutex> lk(g_liveMu);
    g_live.active = true;
    g_live.safeId = safeId;
    g_live.digitCount = cnt;
    std::snprintf(g_live.formatted, sizeof(g_live.formatted), "%s", fmt);
    g_live.capturedMs = now;
    g_live.expiresMs = now + 45000ull;
    if (safeId != g_lastLoggedSafeId) {
        g_lastLoggedSafeId = safeId;
        g_liveNeedsLog = true;
    }
}

void liveCodeInit() {
    BOOL ok = nativeWatch(kNativeGetSafeCode, onSafeCodeNative);
    logMsg("Live Safe/Keypad Engine Reader (nativeWatch 0x0D3B02C0A1B2C9A8): %s", ok ? "ACTIVE" : "UNAVAILABLE");
}

bool liveCodeGet(LiveSafeCode* out) {
    if (!out) return false;
    bool shouldLog = false;
    LiveSafeCode copy{};
    {
        std::lock_guard<std::mutex> lk(g_liveMu);
        if (!g_live.active) return false;
        if (GetTickCount64() >= g_live.expiresMs) {
            g_live.active = false;
            return false;
        }
        copy = g_live;
        if (g_liveNeedsLog) {
            g_liveNeedsLog = false;
            shouldLog = true;
        }
    }
    if (shouldLog) {
        logMsg("LIVE GAME CODE from 0x0D3B02C0A1B2C9A8 (safeId=0x%08X, %d digits): %s",
               copy.safeId, copy.digitCount, copy.formatted);
    }
    *out = copy;
    return true;
}

void liveCodeDismiss() {
    std::lock_guard<std::mutex> lk(g_liveMu);
    g_live.active = false;
}

}  // namespace jm
