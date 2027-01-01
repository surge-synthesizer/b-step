/*
** B-Step is Free and Open Source Software
**
** B-Step is made available under the Gnu General Public License, v3.0
** https://www.gnu.org/licenses/gpl-3.0.en.html; The authors of the code
** reserve the right to re-license their contributions under the MIT license in the
** future at the discretion of the project maintainers.
**
** Copyright 2014-2022 by various individuals as described by the git transaction log
**
** All source at: https://github.com/surge-synthesizer/b-step.git
**
** B-Step was a commercial product from 2014-2022, with copyright and ownership
** in that period held by Thomas Arndt at Monoplugs. Thomas made B-Step
** open source in March 2022.
*/

#include <catch2/catch2.hpp>

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "CoreLaunchpad.h"
#include "PluginProcessor.h"
#include "UiSettings.h"

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter();

namespace
{
constexpr int left_button = 106;
constexpr int page_button = 111;
constexpr int bar_row = 7;

struct Pad
{
    std::unique_ptr<juce::AudioProcessor> processor{createPluginFilter()};
    AppInstanceStore &store = dynamic_cast<GstepAudioProcessor &>(*processor)._app_instance_store;

    void tap(int button)
    {
        store.launchpad_1.process(juce::MidiMessage::controllerEvent(1, button, 127));
    }
    void press(int note)
    {
        store.launchpad_1.process(juce::MidiMessage::noteOn(1, note, juce::uint8(127)));
    }
    void release(int note) { store.launchpad_1.process(juce::MidiMessage::noteOff(1, note)); }

    int selected_bar() const { return store.editor_config.selected_bar_id; }

    void set_playable(Bar &bar, bool playable)
    {
        bar.force_chain = playable;
        for (int string = 0; string < SUM_STRINGS; ++string)
        {
            for (int step = 0; step < SUM_STEPS; ++step)
            {
                bar.barstring(string).step(step).is_mute = true;
            }
        }
    }

    juce::String project() const
    {
        juce::XmlElement xml("test");
        store.save_project(xml);
        return xml.toString();
    }
};
} // namespace

TEST_CASE("Launchpad left goes to the nearest lower bar that plays", "[launchpad]")
{
    Pad pad;
    for (int bar = 0; bar < SUM_BARS; ++bar)
    {
        pad.set_playable(pad.store.pattern.bar(bar), false);
    }
    const auto left_from = [&](int bar) {
        pad.store.editor_config.selected_bar_id = bar;
        pad.tap(left_button);
        return pad.selected_bar();
    };

    SECTION("and stays put when none plays")
    {
        for (int bar = 0; bar < SUM_BARS; ++bar)
        {
            CHECK(left_from(bar) == bar);
        }
    }
    SECTION("and wraps to the last one")
    {
        pad.set_playable(pad.store.pattern.bar(2), true);
        pad.set_playable(pad.store.pattern.bar(4), true);
        CHECK(left_from(5) == 4);
        CHECK(left_from(4) == 2);
        CHECK(left_from(2) == 4);
        CHECK(left_from(1) == 4);
        CHECK(left_from(0) == 4);
    }
}

TEST_CASE("Launchpad ignores notes that aren't on the pad", "[launchpad]")
{
    Pad pad;
    const int mode = GENERATE(LAUNCHPAD_MODE_SESSION, LAUNCHPAD_MODE_USER_1, LAUNCHPAD_MODE_USER_2);
    const bool second_page = GENERATE(false, true);
    pad.store.launchpad_1.mode = mode;
    if (second_page)
    {
        pad.tap(page_button);
    }

    const auto before = pad.project();
    const int bar = pad.selected_bar();
    for (int note = 0; note < 128; ++note)
    {
        if (note % 16 > 8)
        {
            pad.press(note);
            pad.release(note);
        }
    }
    CHECK(pad.project() == before);
    CHECK(pad.selected_bar() == bar);
}

TEST_CASE("Launchpad bottom row selects and copies the bars it shows", "[launchpad]")
{
    Pad pad;
    const bool upper_bars = GENERATE(false, true);
    pad.store.launchpad_1.mode = upper_bars ? LAUNCHPAD_MODE_USER_2 : LAUNCHPAD_MODE_USER_1;
    const int first = upper_bars ? 8 : 0;
    const int row = bar_row * 16;
    for (int bar = 0; bar < SUM_BARS; ++bar)
    {
        pad.store.pattern.bar(bar).repeats = 1;
    }
    pad.store.pattern.bar(first + 1).repeats = 5;

    pad.press(row + 1);
    CHECK(pad.selected_bar() == first + 1);
    pad.press(row + 3);
    CHECK(pad.selected_bar() == first + 3);
    CHECK(pad.store.pattern.bar(first + 3).repeats == 5);
    pad.release(row + 3);
    pad.release(row + 1);

    pad.press(row + 4);
    CHECK(pad.selected_bar() == first + 4);
    CHECK(pad.store.pattern.bar(first + 4).repeats == 1);
    pad.release(row + 4);
}

TEST_CASE("Launchpad copies a held bar across modes", "[launchpad]")
{
    Pad pad;
    pad.store.launchpad_1.mode = LAUNCHPAD_MODE_USER_1;
    pad.store.pattern.bar(1).repeats = 5;
    pad.store.pattern.bar(11).repeats = 1;

    pad.press(bar_row * 16 + 1);
    pad.store.launchpad_1.mode = LAUNCHPAD_MODE_USER_2;
    pad.press(bar_row * 16 + 3);
    CHECK(pad.store.pattern.bar(11).repeats == 5);
}
