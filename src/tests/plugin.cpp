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

#include <array>
#include <iterator>
#include <memory>
#include <set>

#include <BinaryData.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"

#include "host_parameters_2_1.h"

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter();

namespace
{
constexpr double sample_rate = 48000;
constexpr int block_size = 512;
constexpr double bpm = 120;

struct PlayHead : juce::AudioPlayHead
{
    juce::int64 position = 0;
    bool playing = false;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm(bpm);
        info.setTimeSignature(TimeSignature{4, 4});
        info.setTimeInSamples(position);
        info.setPpqPosition(position / sample_rate * bpm / 60);
        info.setIsPlaying(playing);
        return info;
    }
};

struct Host
{
    PlayHead play_head;
    std::unique_ptr<juce::AudioProcessor> plugin{createPluginFilter()};

    Host()
    {
        plugin->setPlayHead(&play_head);
        plugin->setPlayConfigDetails(2, 2, sample_rate, block_size);
        plugin->prepareToPlay(sample_rate, block_size);
    }

    AppInstanceStore &store()
    {
        return dynamic_cast<GstepAudioProcessor &>(*plugin)._app_instance_store;
    }

    void run(double seconds, juce::MidiBuffer &out)
    {
        juce::AudioBuffer<float> buffer(2, block_size);
        juce::MidiBuffer midi;
        for (int i = 0; i < int(seconds * sample_rate / block_size); ++i)
        {
            midi.clear();
            plugin->processBlock(buffer, midi);
            out.addEvents(midi, 0, block_size, (int)play_head.position);
            play_head.position += play_head.playing ? block_size : 0;
        }
    }

    juce::MidiBuffer play(double seconds)
    {
        juce::MidiBuffer out;
        play_head.playing = true;
        run(seconds, out);
        play_head.playing = false;
        run(0.1, out);
        return out;
    }

    // a pattern with nothing random in it
    void set_pattern()
    {
        const auto &params = plugin->getParameters();
        for (int i = 0; i < 64; ++i)
        {
            params[14 + i]->setValue(i % 3 == 0 ? 0.f : 1.f);
        }
        for (int i = 0; i < 16; ++i)
        {
            params[78 + i]->setValue(0.3f + 0.04f * i);
            params[94 + i]->setValue(0.1f + 0.05f * (i % 5));
        }
    }
};

int count_note_ons(const juce::MidiBuffer &midi)
{
    int count = 0;
    for (const auto event : midi)
    {
        count += event.getMessage().isNoteOn();
    }
    return count;
}

int count_stuck_notes(const juce::MidiBuffer &midi)
{
    std::set<std::pair<int, int>> held;
    for (const auto event : midi)
    {
        const auto message = event.getMessage();
        if (message.isNoteOn())
        {
            held.insert({message.getChannel(), message.getNoteNumber()});
        }
        else if (message.isNoteOff())
        {
            held.erase({message.getChannel(), message.getNoteNumber()});
        }
    }
    return (int)held.size();
}
} // namespace

TEST_CASE("Host parameters keep their names and order", "[parameters]")
{
    Host host;
    const auto &params = host.plugin->getParameters();
    REQUIRE(params.size() == (int)std::size(expected_host_parameters));
    for (int i = 0; i < params.size(); ++i)
    {
        INFO("parameter " << i);
        // hosts save the index as the id, so nothing may ever move
        REQUIRE(dynamic_cast<juce::HostedAudioProcessorParameter *>(params[i]) == nullptr);
        REQUIRE(params[i]->getName(1000) == expected_host_parameters[i].name);
        REQUIRE(params[i]->getLabel() == expected_host_parameters[i].label);
    }
}

TEST_CASE("Vst3 parameter ids never clash", "[parameters]")
{
    std::set<juce::uint32> ids;
    for (int i = 0; i < (int)std::size(expected_host_parameters); ++i)
    {
        const auto id = juce::VST3ClientExtensions::convertJuceParameterId(juce::String(i));
        INFO(i << " is " << id);
        REQUIRE(ids.insert(id).second);
        // juce keeps this range for the vst3's midi controllers
        REQUIRE((id < 0x6d636d00 || id >= 0x6d640000));
    }
}

TEST_CASE("Saved state restores every parameter and the notes", "[state]")
{
    Host source;
    source.set_pattern();
    juce::MemoryBlock state;
    source.plugin->getStateInformation(state);

    Host restored;
    restored.plugin->setStateInformation(state.getData(), (int)state.getSize());
    for (int i = 0; i < source.plugin->getParameters().size(); ++i)
    {
        INFO(expected_host_parameters[i].name);
        // whole steps are saved, and the coarsest here is a 25th
        REQUIRE(restored.plugin->getParameters()[i]->getValue() ==
                Approx(source.plugin->getParameters()[i]->getValue()).margin(0.0401));
    }

    const auto expected = source.play(16);
    const auto midi = restored.play(16);
    REQUIRE(count_note_ons(expected) > 100);
    REQUIRE(midi.data == expected.data);
}

TEST_CASE("Playing follows the host transport", "[engine]")
{
    Host host;
    host.set_pattern();

    juce::MidiBuffer stopped;
    host.run(1, stopped);
    REQUIRE(count_note_ons(stopped) == 0);

    const auto midi = host.play(8);
    REQUIRE(count_note_ons(midi) > 50);
    REQUIRE(count_stuck_notes(midi) == 0);
}

TEST_CASE("Factory projects load and play", "[engine]")
{
    Host host;
    int projects = 0;
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const char *resource = BinaryData::namedResourceList[i];
        const juce::String file(BinaryData::getNamedResourceOriginalFilename(resource));
        if (!file.endsWith(".b2proj"))
        {
            continue;
        }
        INFO(file);
        int size = 0;
        const char *data = BinaryData::getNamedResource(resource, size);
        auto xml = juce::parseXML(juce::String::fromUTF8(data, size));
        REQUIRE(xml);
        REQUIRE(host.store().load_project(*xml) == "");

        host.play_head.position = 0;
        const auto midi = host.play(8);
        REQUIRE(count_note_ons(midi) > 0);
        REQUIRE(count_stuck_notes(midi) == 0);
        ++projects;
    }
    REQUIRE(projects == 37);
}
