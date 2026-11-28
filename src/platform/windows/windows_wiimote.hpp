/**
 * @file windows_wiimote.hpp
 * @brief Wii Remote reader used by the Windows InputManager as a Boomerang stand-in.
 */
#ifndef ZSDK_PLATFORM_WINDOWS_WIIMOTE_HPP
#define ZSDK_PLATFORM_WINDOWS_WIIMOTE_HPP

#include <stdint.h>

namespace zsdk {
namespace input {
namespace wiimote {

/** Core buttons (wiibrew bit layout: byte 1 << 8 | byte 2). */
enum : uint16_t {
    kLeft  = 0x0100, kRight = 0x0200, kDown = 0x0400, kUp = 0x0800, kPlus = 0x1000,
    kTwo   = 0x0001, kOne   = 0x0002, kB    = 0x0004, kA  = 0x0008, kMinus = 0x0010,
    kHome  = 0x0080
};

struct State {
    bool connected;
    bool hasAccel;
    uint16_t buttons;
    /** Acceleration in g, in the Wii Remote's frame (x across, y along its length, z out of the face). */
    float accel[3];
};

/** Starts the background reader (idempotent). */
void Start();
/** Stops the reader and releases the device. */
void Stop();
/** Latest state; false when no Wii Remote is connected. */
bool Get(State& out);

} // namespace wiimote
} // namespace input
} // namespace zsdk

#endif /* ZSDK_PLATFORM_WINDOWS_WIIMOTE_HPP */
