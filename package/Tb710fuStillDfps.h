// SPDX-License-Identifier: BSD-2-Clause-Patent
// TB710FU still-frame DFPS pacing (power initial version, 2026-12-31).
//
// Policy borrowed from the OnePlus Pad 2 Pro macOS port: after 12 vsync
// ticks with no newly submitted frame the display is STILL and vsync
// notifications to the render server are paced down to 1-in-4 (30 Hz
// logical at 120 Hz scanout); a newly submitted frame exits STILL at
// once. Long frames are never truncated: pacing only ever *withholds*
// a notification, it never shortens a frame already in flight, so the
// NT36532 touch watchdog path is untouched.
//
// Physical panel rate is deliberately NOT switched in this version:
// the verified HFP-DFPS path only covers 120<->144 Hz (60 Hz is
// logical pacing on 120 Hz scanout) and no verified 30 Hz NT36532
// DCS values exist in-tree. Inventing panel commands is out of scope;
// physical still-rate switching is a later, separately verified step.
//
// Pure logic, no IOKit dependency, host-unit-testable. All state is
// plain counters; callers serialise (frame hook and vsync hook both
// run on the display work loop in practice, and every field is only
// ever incremented or reset, so a torn read degrades to one tick of
// pacing error, never to a stuck STILL).
#pragma once

#include <stdint.h>

namespace tb710fu_still_dfps {

constexpr unsigned kStillAfterTicks = 12;
constexpr unsigned kStillPacingDivisor = 4;

struct State {
    unsigned ticksSinceFrame = 0;
    unsigned stillPhase = 0;
    bool still = false;
    uint64_t framesSubmitted = 0;
    uint64_t vsyncTicks = 0;
    uint64_t vsyncDelivered = 0;
    uint64_t vsyncWithheld = 0;
    uint64_t stillEntries = 0;
    uint64_t stillExits = 0;
    uint64_t stillTicks = 0;
};

inline void onFrameSubmitted(State &s)
{
    s.framesSubmitted++;
    s.ticksSinceFrame = 0;
    s.stillPhase = 0;
    if (s.still) {
        s.still = false;
        s.stillExits++;
    }
}

inline bool onVsyncTick(State &s)
{
    s.vsyncTicks++;
    if (!s.still) {
        if (++s.ticksSinceFrame >= kStillAfterTicks) {
            s.still = true;
            s.stillPhase = 0;
            s.stillEntries++;
        }
        s.vsyncDelivered++;
        return true;
    }
    s.stillTicks++;
    const bool deliver = (s.stillPhase % kStillPacingDivisor) == 0;
    s.stillPhase++;
    if (deliver)
        s.vsyncDelivered++;
    else
        s.vsyncWithheld++;
    return deliver;
}

}  // namespace tb710fu_still_dfps
