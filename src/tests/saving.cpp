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

#include "CoreCopy.h"
#include "PluginProcessor.h"
#include "UI_Tools.h"

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter();

namespace
{
struct Plugin
{
    std::unique_ptr<juce::AudioProcessor> processor{createPluginFilter()};

    AppInstanceStore &store()
    {
        return dynamic_cast<GstepAudioProcessor &>(*processor)._app_instance_store;
    }
};

juce::File session_file(const char *extension)
{
    return get_session_folder(true).getChildFile(juce::String("last-session") + extension);
}

void write_last_project(const juce::File &project)
{
    juce::XmlElement xml(APPDEFF::define_file_version);
    xml.setAttribute("LastProject", project.getFullPathName());
    REQUIRE(xml.writeTo(session_file(APPDEFF::define_file_extension)));
}

juce::File read_last_project()
{
    const auto xml = juce::parseXML(session_file(APPDEFF::define_file_extension));
    return xml ? xml->getStringAttribute("LastProject") : juce::String();
}

juce::File project_file(const juce::String &name)
{
    return get_projects_folder(true).getChildFile(name);
}

void set_everything(Bar &bar)
{
    const auto set = [](const auto &params) {
        for (int i = 0; i < params.size(); ++i)
        {
            auto &param = *params[i];
            param.set_value(param.value() == param.max_value() ? param.min_value()
                                                               : param.max_value());
        }
    };
    set(bar.parameter_list);
    for (int step = 0; step < SUM_STEPS; ++step)
    {
        set(bar.barstep(step).parameter_list);
        for (int cc = 0; cc < BarStep::appdeff_t::SUM_CC_VALS; ++cc)
        {
            set(bar.barstep(step).cc_val(cc).parameter_list);
        }
    }
    for (int string = 0; string < SUM_STRINGS; ++string)
    {
        set(bar.barstring(string).parameter_list);
        for (int step = 0; step < SUM_STEPS; ++step)
        {
            set(bar.barstring(string).step(step).parameter_list);
        }
    }
    for (int cc = 0; cc < Bar::appdeff_t::SUM_CC_SETS; ++cc)
    {
        set(bar.cc_set(cc).parameter_list);
    }
}

juce::String text(const Bar &bar)
{
    juce::XmlElement xml("test");
    bar.export_to(xml, false);
    return xml.toString();
}
} // namespace

TEST_CASE("Closing a plugin leaves the standalone's session alone", "[session]")
{
    const auto project = session_file(APPDEFF::project_file_extension);
    const auto setup = session_file(APPDEFF::setup_file_extension);
    project.replaceWithText("project");
    setup.replaceWithText("setup");
    write_last_project(project_file("Song.b2proj"));

    Plugin();

    CHECK(project.loadFileAsString() == "project");
    CHECK(setup.loadFileAsString() == "setup");
    CHECK(read_last_project() == project_file("Song.b2proj"));

    project.deleteFile();
    setup.deleteFile();
}

TEST_CASE("The standalone remembers its last project", "[session]")
{
    session_file(APPDEFF::setup_file_extension).deleteFile();
    {
        Plugin plugin;
        plugin.store().save_project(session_file(APPDEFF::project_file_extension));
    }
    const auto song = project_file("Song.b2proj");
    write_last_project(song);

    for (int run = 0; run < 2; ++run)
    {
        juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
        Plugin standalone;
        juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
        CHECK(standalone.store().last_loaded_project == song);
    }
    bstepIsStandalone = false;

    CHECK(session_file(APPDEFF::project_file_extension).existsAsFile());
    CHECK(read_last_project() == song);
}

TEST_CASE("Saving keeps every dot in the name", "[files]")
{
    Plugin plugin;
    const auto song = project_file("Song 1.b2proj");
    song.replaceWithText("mine");

    REQUIRE(plugin.store().save_project(project_file("Song 1.5")) == "");
    CHECK(song.loadFileAsString() == "mine");
    CHECK(project_file("Song 1.5.b2proj").existsAsFile());

    REQUIRE(plugin.store().save_project(project_file("Song 2.b2proj")) == "");
    CHECK(project_file("Song 2.b2proj").existsAsFile());
}

TEST_CASE("A typed name becomes one file in the folder", "[files]")
{
    const auto folder = get_projects_folder(true);
    const auto name = [&](const char *typed) {
        const auto file = get_file_for_name(folder, typed, ".b2proj");
        CHECK((file == juce::File() || file.getParentDirectory() == folder));
        return file.getFileName();
    };
    CHECK(name("Song 1") == "Song 1.b2proj");
    CHECK(name("Song 1.5") == "Song 1.5.b2proj");
    CHECK(name("Song.b2proj") == "Song.b2proj");
    CHECK(name(" a/b ") == "ab.b2proj");
    CHECK(name("..") == "...b2proj");
    CHECK(name("") == "");
    CHECK(name("  ") == "");
    CHECK(name("/") == "");
    CHECK(name(".b2proj") == "");
}

TEST_CASE("Saving asks before replacing another project", "[files]")
{
    Plugin plugin;
    auto &store = plugin.store();
    const auto mine = project_file("Mine.b2proj");
    const auto other = project_file("Other.b2proj");
    REQUIRE(store.save_project(mine) == "");
    REQUIRE(store.save_project(other) == "");

    // nothing loaded yet
    CHECK(store.would_replace_another_file(mine));
    CHECK(!store.would_replace_another_file(project_file("New.b2proj")));

    REQUIRE(store.load_project(mine) == "");
    CHECK(!store.would_replace_another_file(mine));
    CHECK(store.would_replace_another_file(other));

    mine.deleteFile();
    CHECK(store.would_replace_another_file(other));
}

TEST_CASE("Copying a bar copies all of it", "[bars]")
{
    Plugin plugin;
    auto &store = plugin.store();
    auto &source = store.pattern.bar(0);
    auto &target = store.pattern.bar(5);
    const auto empty = text(Bar(0));
    set_everything(source);
    REQUIRE(text(source) != empty);
    REQUIRE(text(target) != text(source));

    SECTION("straight to another bar")
    {
        target = source;
        CHECK(text(target) == text(source));
    }
    SECTION("through a clipboard slot and a snapshot file")
    {
        Bar slot(0), loaded(0);
        slot = source;
        CHECK(text(slot) == text(source));

        const auto file =
            project_file("snapshot").withFileExtension(APPDEFF::snapshot_file_extension);
        REQUIRE(store.save_snapshot(file, slot) == "");
        REQUIRE(store.load_snapshot(file, loaded) == "");
        CHECK(text(loaded) == text(source));

        BarCopySourceData drag(&loaded, false);
        CoreCopy::bar_from_clipboard(target, &drag);
        CHECK(text(target) == text(source));
    }
    SECTION("and the eraser resets all of it")
    {
        source = Bar(0);
        CHECK(text(source) == empty);
    }
}

TEST_CASE("A 1.2 project only solos a bar that exists", "[files]")
{
    Plugin plugin;
    const int solo = GENERATE(-2, -1, 0, 15, 16, 256, 100000);
    juce::XmlElement xml("b-step-1.2");
    xml.setAttribute("Sequencer-solo-bar", solo);
    REQUIRE(plugin.store().load_project(xml) == "");

    INFO("solo bar " << solo);
    for (int bar = 0; bar < SUM_BARS; ++bar)
    {
        CHECK(plugin.store().pattern.bar(bar).solo == (bar == solo));
    }
}
