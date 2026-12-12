// SPDX-License-Identifier: AGPL-3.0-or-later
// What the scroll wheel and trackpad do over the arrange view's timeline.
#include <doctest/doctest.h>

#include "../app/Source/TimelineWheel.h"

using namespace signalbox::app::wheel;
using Kind = Action::Kind;

namespace {
Input notch(float dy) {
    Input in;
    in.deltaY = dy;
    return in;
}
}  // namespace

TEST_SUITE("wheel") {
    TEST_CASE("a plain wheel over the tracks scrolls the track list, not time") {
        CHECK(decide(notch(0.2f)).kind == Kind::Pass);
        CHECK(decide(notch(-0.2f)).kind == Kind::Pass);
    }

    TEST_CASE("Cmd/Ctrl or Alt + wheel zooms: up in, down out") {
        for (int mod = 0; mod < 2; ++mod) {
            auto up = notch(0.2f), down = notch(-0.2f);
            (mod == 0 ? up.command : up.alt) = true;
            (mod == 0 ? down.command : down.alt) = true;
            CHECK(decide(up).kind == Kind::Zoom);
            CHECK(decide(up).zoomFactor > 1.0);
            CHECK(decide(down).kind == Kind::Zoom);
            CHECK(decide(down).zoomFactor < 1.0);
        }
    }

    TEST_CASE("a notch in then a notch out comes back to the same zoom") {
        auto up = notch(0.2f), down = notch(-0.2f);
        up.command = down.command = true;
        CHECK(decide(up).zoomFactor * decide(down).zoomFactor == doctest::Approx(1.0));
    }

    TEST_CASE("over the ruler the bare wheel zooms, Shift scrolls") {
        auto in = notch(0.2f);
        in.plainZooms = true;
        CHECK(decide(in).kind == Kind::Zoom);
        in.shift = true;
        CHECK(decide(in).kind == Kind::Scroll);
    }

    TEST_CASE("Shift + wheel and sideways swipes scroll in time") {
        auto shifted = notch(-0.2f);  // wheel down
        shifted.shift = true;
        CHECK(decide(shifted).kind == Kind::Scroll);
        CHECK(decide(shifted).scroll > 0.0f);  // later
        Input mac;                    // macOS sends Shift + wheel down sideways
        mac.deltaX = -0.2f;
        mac.shift = true;
        CHECK(decide(mac).scroll > 0.0f);
        Input swipe;
        swipe.deltaX = 0.3f;
        swipe.deltaY = 0.05f;
        swipe.smooth = true;
        CHECK(decide(swipe).kind == Kind::Scroll);
        CHECK(decide(swipe).scroll < 0.0f);  // earlier
    }

    TEST_CASE("a trackpad zooms in proportion to the swipe and ignores coasting") {
        Input slow, fast;
        slow.smooth = fast.smooth = true;
        slow.command = fast.command = true;
        slow.deltaY = 0.01f;
        fast.deltaY = 0.1f;
        CHECK(decide(slow).zoomFactor > 1.0);
        CHECK(decide(slow).zoomFactor < decide(fast).zoomFactor);
        CHECK(decide(fast).zoomFactor <= 2.0);
        fast.inertial = true;
        CHECK(decide(fast).kind == Kind::None);
    }

    TEST_CASE("an event with no movement does not zoom out") {
        Input still;
        still.command = true;
        CHECK(decide(still).kind == Kind::None);
    }
}
