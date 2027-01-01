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

#include <functional>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "DoYouKnow.h"
#include "MIDIIO.h"
#include "PluginProcessor.h"
#include "SliderValuePopup.h"
#include "UIHtmlView.h"
#include "UI_Slider.h"
#include "UI_Tools.h"
#include "UiEditorChords.h"
#include "UiEditorFileManager.h"
#include "UiEditorMidiLearn.h"
#include "UiEditorSettings.h"
#include "UiMainWindow.h"
#include "UiSettings.h"

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter();

namespace
{
void run_messages(int milliseconds)
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil(milliseconds);
}

bool run_until(const std::function<bool()> &done)
{
    for (int i = 0; i < 1000 && !done(); ++i)
    {
        run_messages(10);
    }
    return done();
}

struct Window
{
    std::unique_ptr<juce::AudioProcessor> plugin;
    std::unique_ptr<juce::AudioProcessorEditor> component;

    Window()
    {
        GLOBAL_VALUE_HOLDER::getInstance()->QUESTION_WAS_UP = true;
        plugin.reset(createPluginFilter());
        component.reset(plugin->createEditorIfNeeded());
        run_messages(200);
    }
    ~Window() { close(); }

    void close()
    {
        if (component)
        {
            plugin->editorBeingDeleted(component.get());
            component.reset();
        }
    }

    AppInstanceStore &store()
    {
        return dynamic_cast<GstepAudioProcessor &>(*plugin)._app_instance_store;
    }
    GstepAudioProcessorEditor &editor() { return *store().editor; }
    UiEditorFileManager *files() { return store().editor_config.file_manager.get(); }
};

template <class T> T *find_child(juce::Component &parent, const std::function<bool(T &)> &matches)
{
    for (auto *child : parent.getChildren())
    {
        if (auto *found = dynamic_cast<T *>(child); found && matches(*found))
        {
            return found;
        }
        if (auto *found = find_child<T>(*child, matches))
        {
            return found;
        }
    }
    return nullptr;
}

void click(juce::Component &parent, const juce::String &name)
{
    auto *button = find_child<juce::Button>(parent, [&](auto &b) { return b.getName() == name; });
    REQUIRE(button);
    button->triggerClick();
}

juce::AlertWindow *open_box()
{
    return dynamic_cast<juce::AlertWindow *>(
        juce::ModalComponentManager::getInstance()->getModalComponent(0));
}

// answers from a timer, so that a box that blocks fails a test and doesn't hang it
struct Answers : juce::Timer
{
    std::function<int(const juce::String &)> answer;
    juce::StringArray seen;
    juce::Component::SafePointer<juce::AlertWindow> last;

    explicit Answers(std::function<int(const juce::String &)> answer_) : answer(std::move(answer_))
    {
        startTimer(50);
    }
    void timerCallback() override
    {
        auto *box = open_box();
        if (box && box != last.getComponent())
        {
            last = box;
            seen.add(box->getName());
            box->exitModalState(answer(box->getName()));
        }
    }
    void wait(int boxes)
    {
        CHECK(run_until([&] { return seen.size() >= boxes; }));
        run_messages(300);
    }
};

juce::TreeViewItem *find_item(juce::TreeViewItem &parent, const juce::String &name)
{
    if (parent.getUniqueName() == name)
    {
        return &parent;
    }
    for (int i = 0; i < parent.getNumSubItems(); ++i)
    {
        if (auto *found = find_item(*parent.getSubItem(i), name))
        {
            return found;
        }
    }
    return nullptr;
}

void open_all(juce::TreeViewItem &item)
{
    item.setOpen(true);
    for (int i = 0; i < item.getNumSubItems(); ++i)
    {
        open_all(*item.getSubItem(i));
    }
}

void type_name(Window &window, Answers &answers, const juce::String &old_name,
               const juce::String &new_name)
{
    juce::TextEditor *field = nullptr;
    REQUIRE(run_until([&] {
        return field = find_child<juce::TextEditor>(
                   *window.files()->treeView, [&](auto &e) { return e.getText() == old_name; });
    }));
    // it only listens for return after a moment
    REQUIRE(run_until([&] {
        if (answers.seen.isEmpty())
        {
            field->setText(new_name, false);
            field->keyPressed(juce::KeyPress(juce::KeyPress::returnKey));
        }
        return !answers.seen.isEmpty();
    }));
}

struct ProjectFile
{
    juce::File file;

    ProjectFile(AppInstanceStore &store, const juce::String &name)
        : file(get_projects_folder(true).getChildFile(name + ".b2proj"))
    {
        REQUIRE(store.save_project(file) == "");
    }
    ~ProjectFile() { file.deleteFile(); }
};

void select(Window &window, const juce::String &name)
{
    auto *item = find_item(*window.files()->treeView->getRootItem(), name);
    REQUIRE(item);
    open_all(*window.files()->treeView->getRootItem());
    item->setSelected(true, true);
    run_messages(300);
}

void change_project(AppInstanceStore &store)
{
    auto &duration = store.pattern.bar(0).barstep(0).velocity;
    duration.set_value(duration.value() == duration.max_value() ? duration.min_value()
                                                                : duration.max_value());
}

// from a timer, so that a box that blocks fails a test and doesn't hang it
struct CloseOnBox : juce::Timer
{
    Window &window;
    juce::String shown;
    bool closed = false;
    bool stayed_open = false;
    bool done = false;

    explicit CloseOnBox(Window &window_) : window(window_) { startTimer(50); }
    void timerCallback() override
    {
        auto *box = open_box();
        if (closed)
        {
            stayed_open = box != nullptr;
            if (box)
            {
                box->exitModalState(0);
            }
            done = true;
            stopTimer();
        }
        else if (box)
        {
            shown = box->getName();
            closed = true;
            startTimer(200);
            window.close();
        }
    }
};

void close_window_during(const juce::String &title, const std::function<void(Window &)> &ask)
{
    Window window;
    CloseOnBox closer(window);
    ask(window);
    REQUIRE(run_until([&] { return closer.done; }));
    run_messages(100);

    CHECK(closer.shown == title);
    CHECK_FALSE(closer.stayed_open);
    window.plugin.reset();
    run_messages(100);
}
} // namespace

TEST_CASE("Closing the window dismisses the clear project question", "[window]")
{
    close_window_during("CLEAR WHOLE PROJECT?",
                        [](Window &window) { click(window.editor(), "Clear project"); });
}

TEST_CASE("Closing the window dismisses the clear midi mappings question", "[window]")
{
    close_window_during("Clear MIDI mappings?", [](Window &window) {
        auto &store = window.store();
        store.midi_io_handler.midi_learn_in.set_port_name(IN_HOST_MIDI_HANDLING, 0);
        store.midi_io_handler.midi_learn_in.open_port();
        window.editor().open_midi_learn_editor();
        click(*store.editor_config.midi_learn_editor, "Clear MIDI mappings");
    });
}

TEST_CASE("Closing the window dismisses the midi learn port hint", "[window]")
{
    close_window_during("NO MIDI LEARN IN PORT READY!",
                        [](Window &window) { window.editor().open_midi_learn_editor(); });
}

TEST_CASE("Closing the window dismisses the delete question", "[window]")
{
    Window other;
    ProjectFile project(other.store(), "Keep Me");
    close_window_during("DELETE FILE???", [](Window &window) {
        window.editor().open_writer(VIEW_TYPE::PROJECTS);
        select(window, "Keep Me");
        window.files()->delete_file->triggerClick();
    });
    CHECK(project.file.existsAsFile());
}

TEST_CASE("Closing the window dismisses the save first question", "[window]")
{
    close_window_during("SAVE CURRENT PROJECT FIRST?", [](Window &window) {
        window.store().update_loaded_project_cache();
        change_project(window.store());
        window.editor().open_reader(VIEW_TYPE::PROJECTS);
    });
}

TEST_CASE("Closing the window dismisses the manual question", "[window]")
{
    close_window_during("DOWNLOAD THE MANUAL?", [](Window &window) {
        auto &manual = window.store().editor_config.manual_editor;
        manual = std::make_unique<UIHtmlView>(&window.store());
        manual->try_open_question_mark();
    });
}

TEST_CASE("Clearing the project waits for a yes", "[window]")
{
    Window window;
    change_project(window.store());
    juce::XmlElement before("p");
    window.store().save_project(before);
    const auto still_the_same = [&] {
        juce::XmlElement now("p");
        window.store().save_project(now);
        return now.isEquivalentTo(&before, false);
    };

    const int answer = GENERATE(0, 1);
    Answers answers([&](auto &) { return answer; });
    click(window.editor(), "Clear project");
    answers.wait(1);

    CHECK(answers.seen.size() == 1);
    CHECK(still_the_same() == (answer == 0));
}

TEST_CASE("The midi learn port hint leads to the settings", "[window]")
{
    Window window;
    Answers answers([](auto &) { return 1; });
    window.editor().open_midi_learn_editor();
    answers.wait(1);

    CHECK(answers.seen.size() == 1);
    CHECK(window.store().editor_config.editor_settings);
}

TEST_CASE("Deleting a project removes its row", "[window]")
{
    Window window;
    ProjectFile project(window.store(), "Victim");
    window.editor().open_writer(VIEW_TYPE::PROJECTS);
    select(window, "Victim");

    // already gone, to not fill up the real trash
    Answers answers([&](auto &) {
        project.file.deleteFile();
        return 1;
    });
    window.files()->delete_file->triggerClick();
    answers.wait(1);

    CHECK(answers.seen == juce::StringArray{"DELETE FILE???"});
    CHECK_FALSE(find_item(*window.files()->treeView->getRootItem(), "Victim"));
}

TEST_CASE("Deleting a folder removes its row", "[window]")
{
    Window window;
    const auto folder = get_projects_folder(true).getChildFile("Old Songs");
    REQUIRE(folder.createDirectory());
    window.editor().open_writer(VIEW_TYPE::PROJECTS);
    select(window, "Old Songs");

    Answers answers([&](auto &) {
        folder.deleteRecursively();
        return 1;
    });
    window.files()->delete_file->triggerClick();
    answers.wait(1);

    CHECK(answers.seen == juce::StringArray{"DELETE A WHOLE FOLDER???"});
    CHECK_FALSE(find_item(*window.files()->treeView->getRootItem(), "Old Songs"));
}

TEST_CASE("Saving over another project waits for a yes", "[window]")
{
    Window window;
    ProjectFile project(window.store(), "Precious");
    const auto before = project.file.loadFileAsString();
    change_project(window.store());
    window.editor().open_writer(VIEW_TYPE::PROJECTS);
    select(window, "Precious");

    const int answer = GENERATE(0, 1);
    Answers answers([&](auto &) { return answer; });
    window.files()->save->triggerClick();
    answers.wait(1);

    CHECK(answers.seen == juce::StringArray{"OVERWRITE EXISTING FILE???"});
    CHECK((project.file.loadFileAsString() == before) == (answer == 0));
    CHECK((window.files() == nullptr) == (answer == 1));
}

TEST_CASE("Saving under a taken name waits for a yes", "[window]")
{
    Window window;
    ProjectFile project(window.store(), "Taken");
    const auto before = project.file.loadFileAsString();
    change_project(window.store());
    window.editor().open_writer(VIEW_TYPE::PROJECTS);
    auto *create =
        find_item(*window.files()->treeView->getRootItem(), "SAVE PROJECT UNDER NEW NAME");
    REQUIRE(create);
    dynamic_cast<juce::Button::Listener &>(*create).buttonClicked(nullptr);
    open_all(*window.files()->treeView->getRootItem());
    run_messages(300);

    const int answer = GENERATE(0, 1);
    Answers answers(
        [&](const juce::String &title) { return title.contains("ADDITIONAL") ? 0 : answer; });
    type_name(window, answers, "New Project", "Taken");
    answers.wait(1 + answer);

    CHECK(answers.seen[0] == "FILE ALREADY EXIST!!!");
    CHECK(answers.seen.size() == 1 + answer);
    CHECK((project.file.loadFileAsString() == before) == (answer == 0));
    CHECK((window.files() == nullptr) == (answer == 1));
}

TEST_CASE("The window can close while a name is typed", "[window]")
{
    Window window;
    ProjectFile project(window.store(), "Half Named");
    window.editor().open_writer(VIEW_TYPE::PROJECTS);
    select(window, "Half Named");
    auto *create =
        find_item(*window.files()->treeView->getRootItem(), "SAVE PROJECT UNDER NEW NAME");
    REQUIRE(create);

    window.files()->rename->triggerClick();
    dynamic_cast<juce::Button::Listener &>(*create).buttonClicked(nullptr);
    run_messages(500);
    window.close();
    run_messages(100);
    CHECK(project.file.existsAsFile());
}

TEST_CASE("Renaming over another project waits for a yes", "[window]")
{
    Window window;
    ProjectFile taken(window.store(), "Taken");
    change_project(window.store());
    ProjectFile renamed(window.store(), "Renamed");
    const auto before = taken.file.loadFileAsString();
    window.editor().open_writer(VIEW_TYPE::PROJECTS);
    select(window, "Renamed");

    const int answer = GENERATE(0, 1);
    Answers answers([&](auto &) { return answer; });
    window.files()->rename->triggerClick();
    run_messages(100);
    type_name(window, answers, "Renamed", "Taken");
    answers.wait(1);

    CHECK(answers.seen == juce::StringArray{"REPLACE FILE???"});
    CHECK((taken.file.loadFileAsString() == before) == (answer == 0));
    CHECK(renamed.file.existsAsFile() == (answer == 0));
}

TEST_CASE("Opening the reader offers to save a changed project", "[window]")
{
    Window window;
    window.store().update_loaded_project_cache();
    change_project(window.store());

    const int answer = GENERATE(0, 1);
    Answers answers([&](auto &) { return answer; });
    window.editor().open_reader(VIEW_TYPE::PROJECTS);
    answers.wait(1);

    CHECK(answers.seen == juce::StringArray{"SAVE CURRENT PROJECT FIRST?"});
    REQUIRE(window.files());
    CHECK(window.files()->_is_in_write_mode == (answer == 1));
    CHECK(window.files()->_was_a_reader_request);
    CHECK(window.files()->save->isVisible() == (answer == 1));
}

TEST_CASE("Closing the chord editor takes its value popup along", "[window]")
{
    Window window;
    window.store().do_you_know.import_by_default();
    Answers answers([](auto &) { return 1; });
    window.editor().open_chord_editor();
    run_messages(300);

    auto &chords = window.store().editor_config.chord_editor;
    REQUIRE(chords);
    auto *slider = find_child<UISlider>(*chords, [](auto &) { return true; });
    REQUIRE(slider);
    const auto now = juce::Time::getCurrentTime();
    const juce::MouseEvent event(juce::Desktop::getInstance().getMainMouseSource(), {5.f, 5.f}, {},
                                 juce::MouseInputSource::defaultPressure, 0.f, 0.f, 0.f, 0.f,
                                 slider, slider, now, {5.f, 5.f}, now, 1, false);
    dynamic_cast<juce::Component &>(*slider).mouseWheelMove(event,
                                                            {0.f, 0.3f, false, false, false});

    const auto popup = [&] {
        return find_child<SliderValuePopup>(window.editor(), [](auto &) { return true; });
    };
    for (int i = 0; i < 50 && !popup(); ++i)
    {
        run_messages(10);
    }
    REQUIRE(popup());

    chords.reset();
    window.component->createComponentSnapshot(window.component->getLocalBounds());
    run_messages(300);
    CHECK_FALSE(popup());
}
