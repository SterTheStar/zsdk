/**
 * @file windows_wiimote.cpp
 * @brief Wii Remote as a stand-in for the Zeebo Boomerang on the Windows backend.
 *
 * The Boomerang is an accelerometer controller (no gyro), and so is a Wii Remote without
 * MotionPlus, so a paired Wii Remote lets motion games be developed and tested on the PC.
 * Pair it in Windows' Bluetooth settings (it shows up as "Nintendo RVL-CNT-01"); the
 * InputManager then reports player 1 as ControllerKind::Boomerang.
 *
 * Protocol (public Wii Remote documentation, wiibrew.org):
 *  - output 0x11: LEDs; 0x12: data reporting mode (0x31 = core buttons + accelerometer);
 *    0x17: read memory (calibration at EEPROM 0x0016).
 *  - input 0x20: status (the reporting mode must be sent again after it); 0x21: memory data;
 *    0x30..0x3F: reports with the core buttons in bytes 1-2; 0x31 adds the accelerometer.
 *
 * A background thread finds the controller (retrying every second), configures it and keeps
 * the latest state; Get() copies it under a lock.
 */
#include "windows_wiimote.hpp"

#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <setupapi.h>
extern "C" {
#include <hidsdi.h>
}

#include <string.h>

namespace zsdk {
namespace input {
namespace wiimote {

namespace {

const USHORT kVendorNintendo = 0x057E;
const USHORT kProductWiimote = 0x0306;
const USHORT kProductWiimotePlus = 0x0330; /* RVL-CNT-01-TR (built-in MotionPlus) */

struct Shared {
    CRITICAL_SECTION lock;
    State state;
    volatile LONG stop;
    HANDLE thread;
    bool started;
};

Shared g_shared = {};

struct Device {
    HANDLE handle;
    USHORT outLen;
    USHORT inLen;
    /* 10-bit calibration: zero-g and one-g readings per axis. */
    float zero[3];
    float one[3];
};

HANDLE OpenWiimote(USHORT& outLen, USHORT& inLen) {
    GUID hidGuid;
    HidD_GetHidGuid(&hidGuid);
    HDEVINFO info = SetupDiGetClassDevsA(&hidGuid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (info == INVALID_HANDLE_VALUE) {
        return INVALID_HANDLE_VALUE;
    }
    HANDLE found = INVALID_HANDLE_VALUE;
    for (DWORD i = 0; found == INVALID_HANDLE_VALUE; ++i) {
        SP_DEVICE_INTERFACE_DATA ifData;
        ifData.cbSize = sizeof(ifData);
        if (!SetupDiEnumDeviceInterfaces(info, nullptr, &hidGuid, i, &ifData)) {
            break;
        }
        DWORD size = 0;
        SetupDiGetDeviceInterfaceDetailA(info, &ifData, nullptr, 0, &size, nullptr);
        if (size == 0 || size > 1024) {
            continue;
        }
        unsigned char storage[1024];
        SP_DEVICE_INTERFACE_DETAIL_DATA_A* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_A*>(storage);
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A);
        if (!SetupDiGetDeviceInterfaceDetailA(info, &ifData, detail, size, nullptr, nullptr)) {
            continue;
        }
        HANDLE h = CreateFileA(detail->DevicePath, GENERIC_READ | GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                               FILE_FLAG_OVERLAPPED, nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            continue;
        }
        HIDD_ATTRIBUTES attr;
        attr.Size = sizeof(attr);
        bool ok = HidD_GetAttributes(h, &attr) && attr.VendorID == kVendorNintendo &&
                  (attr.ProductID == kProductWiimote || attr.ProductID == kProductWiimotePlus);
        if (ok) {
            /* The Balance Board (RVL-WBC-01) shares the VID:PID but is not a controller. */
            wchar_t product[128] = {0};
            if (HidD_GetProductString(h, product, sizeof(product)) && wcsstr(product, L"WBC") != nullptr) {
                ok = false;
            }
        }
        if (ok) {
            PHIDP_PREPARSED_DATA pre = nullptr;
            HIDP_CAPS caps;
            memset(&caps, 0, sizeof(caps));
            ok = HidD_GetPreparsedData(h, &pre) && HidP_GetCaps(pre, &caps) == HIDP_STATUS_SUCCESS;
            if (pre) {
                HidD_FreePreparsedData(pre);
            }
            if (ok) {
                outLen = caps.OutputReportByteLength;
                inLen = caps.InputReportByteLength;
                found = h;
                continue;
            }
        }
        CloseHandle(h);
    }
    SetupDiDestroyDeviceInfoList(info);
    return found;
}

bool Send(Device& d, const unsigned char* bytes, size_t n) {
    unsigned char buf[64];
    const size_t len = (d.outLen > 0 && d.outLen <= sizeof(buf)) ? d.outLen : 22;
    memset(buf, 0, sizeof(buf));
    memcpy(buf, bytes, n < len ? n : len);
    OVERLAPPED ov;
    memset(&ov, 0, sizeof(ov));
    ov.hEvent = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    BOOL ok = FALSE;
    if (ov.hEvent != nullptr) {
        DWORD written = 0;
        ok = WriteFile(d.handle, buf, static_cast<DWORD>(len), nullptr, &ov);
        if (!ok && GetLastError() == ERROR_IO_PENDING) {
            if (WaitForSingleObject(ov.hEvent, 500) != WAIT_OBJECT_0) {
                /* Timed out: cancel, and wait for the write to really end before buf and ov go out of
                 * scope. If it finished before the cancel took effect, GetOverlappedResult reports success. */
                CancelIoEx(d.handle, &ov);
            }
            ok = GetOverlappedResult(d.handle, &ov, &written, TRUE);
        }
        CloseHandle(ov.hEvent);
    }
    if (!ok) {
        /* Some Bluetooth stacks only accept the control channel. */
        ok = HidD_SetOutputReport(d.handle, buf, static_cast<ULONG>(len));
    }
    return ok != FALSE;
}

void Configure(Device& d) {
    const unsigned char leds[] = {0x11, 0x10};                                /* LED 1 */
    const unsigned char mode[] = {0x12, 0x04, 0x31};                          /* continuous, buttons + accel */
    const unsigned char calib[] = {0x17, 0x00, 0x00, 0x00, 0x16, 0x00, 0x0A}; /* EEPROM 0x16, 10 bytes */
    Send(d, leds, sizeof(leds));
    Send(d, mode, sizeof(mode));
    Send(d, calib, sizeof(calib));
}

void Publish(const State& s) {
    EnterCriticalSection(&g_shared.lock);
    g_shared.state = s;
    LeaveCriticalSection(&g_shared.lock);
}

void Parse(Device& d, const unsigned char* r, DWORD n, State& s) {
    if (n < 3) {
        return;
    }
    const unsigned char id = r[0];
    if (id >= 0x20 && id <= 0x3F) {
        s.buttons = static_cast<uint16_t>((r[1] << 8) | r[2]);
    }
    if (id == 0x20) {
        /* Status report: the remote drops back to buttons only until the mode is sent again. */
        const unsigned char mode[] = {0x12, 0x04, 0x31};
        Send(d, mode, sizeof(mode));
    } else if (id == 0x21 && n >= 16) {
        const int err = r[3] & 0x0F;
        const int addr = (r[4] << 8) | r[5];
        if (err == 0 && addr == 0x0016) {
            const unsigned char* c = r + 6;
            for (int k = 0; k < 3; ++k) {
                d.zero[k] = static_cast<float>(c[k] << 2);
                d.one[k] = static_cast<float>(c[4 + k] << 2);
            }
            /* Two extra bits of precision live in bytes 3 and 7. */
            d.zero[0] += static_cast<float>((c[3] >> 4) & 3);
            d.zero[1] += static_cast<float>((c[3] >> 2) & 3);
            d.zero[2] += static_cast<float>(c[3] & 3);
            d.one[0] += static_cast<float>((c[7] >> 4) & 3);
            d.one[1] += static_cast<float>((c[7] >> 2) & 3);
            d.one[2] += static_cast<float>(c[7] & 3);
        }
    } else if (id == 0x31 && n >= 6) {
        float raw[3];
        raw[0] = static_cast<float>((r[3] << 2) | ((r[1] >> 5) & 3));
        raw[1] = static_cast<float>((r[4] << 2) | ((r[2] >> 4) & 2));
        raw[2] = static_cast<float>((r[5] << 2) | ((r[2] >> 5) & 2));
        for (int k = 0; k < 3; ++k) {
            const float span = d.one[k] - d.zero[k];
            s.accel[k] = (span > 1.0f) ? (raw[k] - d.zero[k]) / span : 0.0f;
        }
        s.hasAccel = true;
    }
}

DWORD WINAPI Run(LPVOID) {
    Device d;
    memset(&d, 0, sizeof(d));
    d.handle = INVALID_HANDLE_VALUE;
    State s;
    memset(&s, 0, sizeof(s));
    unsigned char buf[64];
    OVERLAPPED ov;
    memset(&ov, 0, sizeof(ov));
    ov.hEvent = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    bool pending = false;

    while (InterlockedCompareExchange(&g_shared.stop, 0, 0) == 0) {
        if (d.handle == INVALID_HANDLE_VALUE) {
            d.handle = OpenWiimote(d.outLen, d.inLen);
            if (d.handle == INVALID_HANDLE_VALUE) {
                Sleep(1000);
                continue;
            }
            /* Typical calibration until the remote's own arrives. */
            for (int k = 0; k < 3; ++k) {
                d.zero[k] = 512.0f;
                d.one[k] = 616.0f;
            }
            memset(&s, 0, sizeof(s));
            s.connected = true;
            Publish(s);
            Configure(d);
            pending = false;
        }
        if (!pending) {
            ResetEvent(ov.hEvent);
            const DWORD len = (d.inLen > 0 && d.inLen <= sizeof(buf)) ? d.inLen : 22;
            if (ReadFile(d.handle, buf, len, nullptr, &ov) || GetLastError() == ERROR_IO_PENDING) {
                pending = true;
            } else {
                CloseHandle(d.handle);
                d.handle = INVALID_HANDLE_VALUE;
                s.connected = false;
                Publish(s);
                continue;
            }
        }
        const DWORD w = WaitForSingleObject(ov.hEvent, 100);
        if (w == WAIT_TIMEOUT) {
            continue;
        }
        DWORD got = 0;
        pending = false;
        if (!GetOverlappedResult(d.handle, &ov, &got, FALSE)) {
            /* Disconnected (out of range, batteries, unpaired). */
            CloseHandle(d.handle);
            d.handle = INVALID_HANDLE_VALUE;
            s.connected = false;
            Publish(s);
            continue;
        }
        Parse(d, buf, got, s);
        Publish(s);
    }

    if (d.handle != INVALID_HANDLE_VALUE) {
        CancelIo(d.handle);
        CloseHandle(d.handle);
    }
    CloseHandle(ov.hEvent);
    return 0;
}

} // namespace

void Start() {
    if (g_shared.started) {
        return;
    }
    InitializeCriticalSection(&g_shared.lock);
    memset(&g_shared.state, 0, sizeof(g_shared.state));
    g_shared.stop = 0;
    g_shared.thread = CreateThread(nullptr, 0, Run, nullptr, 0, nullptr);
    g_shared.started = true;
}

void Stop() {
    if (!g_shared.started) {
        return;
    }
    InterlockedExchange(&g_shared.stop, 1);
    if (g_shared.thread) {
        WaitForSingleObject(g_shared.thread, 2000);
        CloseHandle(g_shared.thread);
        g_shared.thread = nullptr;
    }
    DeleteCriticalSection(&g_shared.lock);
    g_shared.started = false;
}

bool Get(State& out) {
    if (!g_shared.started) {
        return false;
    }
    EnterCriticalSection(&g_shared.lock);
    out = g_shared.state;
    LeaveCriticalSection(&g_shared.lock);
    return out.connected;
}

} // namespace wiimote
} // namespace input
} // namespace zsdk

#endif /* _WIN32 */
