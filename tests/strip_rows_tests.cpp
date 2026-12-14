// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Mixer strips line up: every strip reserves the most rows any strip needs.
#include <doctest/doctest.h>

#include "../app/Source/StripRows.h"

using signalbox::app::alignRows;
using signalbox::app::sharedEffectRows;
using signalbox::app::StripRows;

TEST_SUITE("striprows") {
    TEST_CASE("an audio strip lines up with a MIDI strip that has an instrument") {
        StripRows audio;  // one effect, pan, M/S
        audio.effects = 1;
        audio.knobRows = 1;
        audio.toggleRows = 1;
        audio.volume = 1;
        StripRows midi = audio;
        midi.instrument = 1;
        const auto shared = alignRows({audio, midi});
        CHECK(shared.instrument == 1);  // the audio strip leaves that row blank
        CHECK(shared.effects == 1);
        CHECK(shared.knobRows == 1);
        CHECK(shared.toggleRows == 1);
    }

    TEST_CASE("a longer chain anywhere gives every strip that many rows") {
        StripRows a, b, c;
        a.effects = 0;
        b.effects = 5;
        c.effects = 2;
        c.toggleRows = 2;
        c.loudness = 1;
        c.latency = 1;
        const auto shared = alignRows({a, b, c});
        CHECK(shared.effects == 5);
        CHECK(shared.toggleRows == 2);
        CHECK(shared.loudness == 1);
        CHECK(shared.latency == 1);
        CHECK(alignRows({}) == StripRows{});
    }

    TEST_CASE("a pan slider on one strip gives every strip the pan row") {
        StripRows track, vca;
        track.pan = 1;
        track.volume = 1;
        vca.volume = 1;  // a VCA group has no pan
        const auto shared = alignRows({track, vca});
        CHECK(shared.pan == 1);
        CHECK(shared.knobRows == 0);  // pan is its own row, not a knob
    }

    TEST_CASE("a track's input and a group's loudness share the top row") {
        StripRows track, group, vca;
        track.input = 1;
        group.loudness = 1;
        CHECK(signalbox::app::hasTopRow(alignRows({track, vca})));
        CHECK(signalbox::app::hasTopRow(alignRows({group, vca})));
        CHECK_FALSE(signalbox::app::hasTopRow(alignRows({vca})));
    }

    TEST_CASE("effect rows stop where the meter needs the room") {
        StripRows s;
        s.effects = 12;
        CHECK(sharedEffectRows(s, 6) == 6);
        CHECK(sharedEffectRows(s, 20) == 12);
        CHECK(sharedEffectRows(s, -1) == 0);
    }
}
