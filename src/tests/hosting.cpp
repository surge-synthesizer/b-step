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

#include <atomic>
#include <functional>
#include <memory>
#include <thread>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "Controller.h"
#include "MIDIIO.h"
#include "MIDILearn.h"
#include "PluginProcessor.h"

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter();

namespace
{
constexpr double sample_rate = 48000;
constexpr int block_size = 512;

struct PlayHead : juce::AudioPlayHead
{
    std::atomic<juce::int64> position{0};

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm(120);
        info.setTimeSignature(TimeSignature{4, 4});
        info.setTimeInSamples(position.load());
        info.setPpqPosition(position / sample_rate * 2);
        info.setIsPlaying(playing);
        return info;
    }

    bool playing = false;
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

    GstepAudioProcessor &processor() { return dynamic_cast<GstepAudioProcessor &>(*plugin); }
    AppInstanceStore &store() { return processor()._app_instance_store; }

    void process(juce::MidiBuffer &midi)
    {
        juce::AudioBuffer<float> buffer(2, block_size);
        plugin->processBlock(buffer, midi);
    }
};

struct AudioThread
{
    std::atomic<bool> stop{false};
    std::thread thread;

    AudioThread(Host &host, std::function<void(juce::MidiBuffer &, int)> before_block)
    {
        host.play_head.playing = true;
        thread = std::thread([this, &host, before_block] {
            juce::MidiBuffer midi;
            for (int block = 0; !stop; ++block)
            {
                midi.clear();
                before_block(midi, block);
                host.process(midi);
                host.play_head.position += block_size;
            }
        });
    }
    ~AudioThread()
    {
        stop = true;
        thread.join();
    }
};

template <class F> void for_a_second(F action)
{
    const auto end = juce::Time::getMillisecondCounterHiRes() + 1000;
    while (juce::Time::getMillisecondCounterHiRes() < end)
    {
        action();
    }
}

constexpr int mapped_controllers = 100;

// one cc for each of the first controllers
juce::XmlElement make_midi_map(AppInstanceStore &store)
{
    juce::XmlElement map(APPDEFF::mapping_file_version);
    int number = 0;
    for (auto *controller : store.midi_mappable_controllers)
    {
        if (const auto *param = controller->get_parameter())
        {
            auto *patch = map.createNewChildElement(param->get_param_short_ident())
                              ->createNewChildElement("Patch-0");
            patch->setAttribute("Channel", 1);
            patch->setAttribute("Type", "CC");
            patch->setAttribute("Number", number);
            if (++number == mapped_controllers)
            {
                break;
            }
        }
    }
    return map;
}

void add_cc(juce::MidiBuffer &midi, int block)
{
    midi.addEvent(juce::MidiMessage::controllerEvent(1, block % mapped_controllers, block % 128),
                  0);
}

void learn_from_the_host(AppInstanceStore &store)
{
    store.midi_io_handler.midi_learn_in.set_port_name(IN_HOST_MIDI_HANDLING, 0);
    store.midi_io_handler.midi_learn_out.set_port_name(IN_HOST_MIDI_HANDLING, 0);
}
} // namespace

TEST_CASE("Midi sync messages from the host are forwarded", "[hosting]")
{
    Host host;
    REQUIRE(host.processor().sync_thru);
    // no clock, it isn't forwarded while b-step makes its own
    for (const auto &message : {juce::MidiMessage::midiStart(), juce::MidiMessage::midiStop(),
                                juce::MidiMessage::midiContinue()})
    {
        juce::MidiBuffer midi;
        midi.addEvent(message, 100);
        host.process(midi);

        REQUIRE(midi.getNumEvents() == 1);
        const auto forwarded = *midi.begin();
        CHECK(forwarded.getMessage().getRawData()[0] == message.getRawData()[0]);
        CHECK(forwarded.samplePosition == 100);
    }
}

TEST_CASE("Notes from the host pass through with midi thru on", "[hosting]")
{
    Host host;
    for (const bool thru : {false, true})
    {
        host.processor().midi_thru = thru;
        juce::MidiBuffer midi;
        for (int i = 0; i < 40; ++i)
        {
            midi.addEvent(juce::MidiMessage::noteOn(1, 40 + i, juce::uint8(99)), i * 10);
        }
        host.process(midi);

        REQUIRE(midi.getNumEvents() == (thru ? 40 : 0));
        int i = 0;
        for (const auto event : midi)
        {
            CHECK(event.getMessage().getNoteNumber() == 40 + i);
            CHECK(event.samplePosition == i * 10);
            ++i;
        }
    }
}

TEST_CASE("A control moves while the host automates it", "[threads]")
{
    Host host;
    constexpr int velocity = 78;
    auto *automated = host.plugin->getParameters()[velocity];
    auto &control = host.processor().get_automatable_parameter(velocity);

    AudioThread audio(host, [&](juce::MidiBuffer &, int block) {
        for (int i = 0; i < 100; ++i)
        {
            automated->setValue(((block + i) % 100) / 100.f);
        }
    });
    int value = 0;
    for_a_second([&] { control.set_value(++value % 128); });
}

TEST_CASE("The midi map is replaced and cleared while audio runs", "[threads]")
{
    Host host;
    auto &store = host.store();
    learn_from_the_host(store);
    const auto map = make_midi_map(store);
    store.load_midi_map(&map);

    AudioThread audio(host, add_cc);
    for_a_second([&] {
        store.midi_in_map.remove_all();
        store.load_midi_map(&map);
        juce::XmlElement saved("test");
        store.midi_in_map.export_midi_mappings_to(saved);
        CHECK(saved.getNumChildElements() > 0);
    });
}

TEST_CASE("A state is loaded while ccs come in", "[threads]")
{
    Host host;
    auto &store = host.store();
    learn_from_the_host(store);
    const auto map = make_midi_map(store);
    store.load_midi_map(&map);
    juce::MemoryBlock state;
    host.plugin->getStateInformation(state);

    AudioThread audio(host, add_cc);
    for_a_second([&] { host.plugin->setStateInformation(state.getData(), (int)state.getSize()); });
}

TEST_CASE("Controls are learned while audio runs", "[threads]")
{
    Host host;
    auto &store = host.store();
    auto &map = store.midi_in_map;
    learn_from_the_host(store);
    map.set_learning(true);

    AudioThread audio(host, add_cc);
    int next = 0;
    int learned = 0;
    for_a_second([&] {
        map.set_learning(store.midi_mappable_controllers[++next % 20]);
        juce::XmlElement saved("test");
        map.export_midi_mappings_to(saved);
        learned = std::max(learned, saved.getNumChildElements());
        map.get_registerd_handlers_for_learning_controller();
        map.get_last_learned_cc_type(map.get_learning_controller());
    });
    CHECK(learned > 0);
}

TEST_CASE("The editor paints while audio runs", "[threads][editor]")
{
    Host host;
    for (int i = 14; i < 78; i += 3)
    {
        host.plugin->getParameters()[i]->setValue(1);
    }
    std::unique_ptr<juce::AudioProcessorEditor> editor(host.plugin->createEditorIfNeeded());
    REQUIRE(editor);
    {
        AudioThread audio(host, [](juce::MidiBuffer &, int) { juce::Thread::sleep(1); });
        for_a_second([&] {
            juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
            editor->createComponentSnapshot(editor->getLocalBounds());
        });
    }
    host.plugin->editorBeingDeleted(editor.get());
}
