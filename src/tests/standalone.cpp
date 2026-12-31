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

#include <algorithm>
#include <array>
#include <memory>

#include <juce_audio_utils/juce_audio_utils.h>

#include "App.h"

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter();

namespace
{
constexpr double sample_rate = 48000;
constexpr int block_size = 512;

struct Standalone
{
    std::unique_ptr<juce::AudioProcessor> plugin;

    Standalone()
    {
        juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
        plugin.reset(createPluginFilter());
        juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    }
    ~Standalone()
    {
        plugin = nullptr;
        // it is global, and the next plugin would open real midi ports
        bstepIsStandalone = false;
    }
};

struct StereoOutput : juce::AudioIODevice
{
    StereoOutput() : juce::AudioIODevice("Test", "Test") {}

    juce::StringArray getOutputChannelNames() override { return {"Left", "Right"}; }
    juce::StringArray getInputChannelNames() override { return {}; }
    juce::Array<double> getAvailableSampleRates() override { return {sample_rate}; }
    juce::Array<int> getAvailableBufferSizes() override { return {block_size}; }
    int getDefaultBufferSize() override { return block_size; }
    juce::String open(const juce::BigInteger &, const juce::BigInteger &, double, int) override
    {
        return {};
    }
    void close() override {}
    bool isOpen() override { return true; }
    void start(juce::AudioIODeviceCallback *) override {}
    void stop() override {}
    bool isPlaying() override { return true; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return block_size; }
    double getCurrentSampleRate() override { return sample_rate; }
    int getCurrentBitDepth() override { return 32; }
    juce::BigInteger getActiveOutputChannels() const override { return 3; }
    juce::BigInteger getActiveInputChannels() const override { return 0; }
    int getOutputLatencyInSamples() override { return 0; }
    int getInputLatencyInSamples() override { return 0; }
};
} // namespace

TEST_CASE("The standalone runs with an audio output", "[standalone]")
{
    Standalone standalone;
    REQUIRE(bstepIsStandalone);

    StereoOutput device;
    juce::AudioProcessorPlayer player;
    player.setProcessor(standalone.plugin.get());
    player.audioDeviceAboutToStart(&device);

    std::array<float, block_size> left, right;
    float *const outputs[] = {left.data(), right.data()};
    for (int block = 0; block < 10; ++block)
    {
        left.fill(1);
        right.fill(1);
        // like a chosen midi input, which the player passes on
        player.getMidiMessageCollector().addMessageToQueue(
            juce::MidiMessage::midiStart().withTimeStamp(juce::Time::getMillisecondCounterHiRes() *
                                                         0.001));
        player.audioDeviceIOCallbackWithContext(nullptr, 0, outputs, 2, block_size, {});

        const auto silent = [](float sample) { return sample == 0; };
        REQUIRE(std::all_of(left.begin(), left.end(), silent));
        REQUIRE(std::all_of(right.begin(), right.end(), silent));
    }

    player.audioDeviceStopped();
    player.setProcessor(nullptr);
}
