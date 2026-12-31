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

#include <cstdlib>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "App.h"

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter();

#if !JUCE_WINDOWS // windows can't move its known folders to a scratch home

namespace
{
const juce::String our_folder = "Surge Synth Team/B-Step";

struct ScratchHome
{
    const juce::File home = juce::File::createTempFile("bstep-home");
    const juce::String original = juce::SystemStats::getEnvironmentVariable("HOME", {});

    ScratchHome()
    {
        home.createDirectory();
        use(home.getFullPathName());
    }
    ~ScratchHome()
    {
        use(original);
        home.deleteRecursively();
    }

    static void use(const juce::String &folder)
    {
        setenv("HOME", folder.toRawUTF8(), 1);
        setenv("CFFIXED_USER_HOME", folder.toRawUTF8(), 1);
    }

    juce::File expected() const
    {
#if JUCE_MAC
        return home.getChildFile("Music").getChildFile(our_folder);
#else
        return home.getChildFile("Documents").getChildFile(our_folder);
#endif
    }
};
} // namespace

TEST_CASE("Files live in the Surge Synth Team folder", "[paths]")
{
    ScratchHome scratch;
#if !JUCE_MAC
    scratch.home.getChildFile("Documents").createDirectory();
#endif
    REQUIRE(get_app_folder() == scratch.expected());

    {
        std::unique_ptr<juce::AudioProcessor> plugin(createPluginFilter());
    }
    REQUIRE(scratch.expected().getChildFile("session").isDirectory());
    for (const auto *old : {"Music/B-Step Sequencer", "Documents/B-Step"})
    {
        REQUIRE_FALSE(scratch.home.getChildFile(old).exists());
    }
}

TEST_CASE("Files in the old folder are left alone", "[paths]")
{
    ScratchHome scratch;
#if JUCE_MAC
    const auto old = scratch.home.getChildFile("Music/B-Step Sequencer");
#else
    const auto old = scratch.home.getChildFile("Documents/B-Step");
#endif
    const auto mine = old.getChildFile("projects/mine.b2proj");
    REQUIRE(mine.create());
    REQUIRE(mine.replaceWithText("mine"));

    {
        std::unique_ptr<juce::AudioProcessor> plugin(createPluginFilter());
    }
    REQUIRE(mine.loadFileAsString() == "mine");
#if JUCE_MAC
    REQUIRE(get_app_folder() == scratch.expected());
#else
    // sst-plugininfra stays with a folder that is already there
    REQUIRE(get_app_folder() == old);
#endif
}

TEST_CASE("The user folder can be moved with an environment variable", "[paths]")
{
    ScratchHome scratch;
    const auto elsewhere = scratch.home.getChildFile("elsewhere");
    setenv("BSTEP_DOCUMENT_FOLDER", elsewhere.getFullPathName().toRawUTF8(), 1);
    const auto moved = get_app_folder();
    setenv("BSTEP_DOCUMENT_FOLDER", "not/absolute", 1);
    const auto ignored = get_app_folder();
    unsetenv("BSTEP_DOCUMENT_FOLDER");

    REQUIRE(moved == elsewhere.getChildFile(our_folder));
    REQUIRE(ignored == get_app_folder());
}

#endif
