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

#include "UiMessageBox.h"

namespace
{
class OwnedBox : juce::ComponentListener
{
    juce::Component &_owner;
    std::function<void(int)> _on_answer;
    juce::ScopedMessageBox _box;

    void componentBeingDeleted(juce::Component &) override { delete this; }

    void answered(int answer_)
    {
        const auto on_answer = std::move(_on_answer);
        // the answer may delete the owner
        delete this;
        if (on_answer)
            on_answer(answer_);
    }

  public:
    OwnedBox(juce::Component &owner_, const juce::MessageBoxOptions &options_,
             std::function<void(int)> on_answer_)
        : _owner(owner_), _on_answer(std::move(on_answer_))
    {
        _owner.addComponentListener(this);
        _box = juce::AlertWindow::showScopedAsync(options_,
                                                  [this](int answer_) { answered(answer_); });
    }
    ~OwnedBox() override { _owner.removeComponentListener(this); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OwnedBox)
};
} // namespace

void show_box(juce::Component *owner_, const juce::MessageBoxOptions &options_,
              std::function<void(int)> on_answer_)
{
    juce::Component::SafePointer<juce::Component> owner(owner_);
    const auto show = [owner, options_, on_answer_] {
        if (owner)
            new OwnedBox(*owner, options_, on_answer_);
    };

    if (juce::MessageManager::existsAndIsCurrentThread())
        show();
    else
        juce::MessageManager::callAsync(show);
}

void show_question(juce::Component *owner_, juce::MessageBoxIconType icon_,
                   const juce::String &title_, const juce::String &message_,
                   const juce::String &yes_, const juce::String &no_,
                   std::function<void(bool)> on_answer_)
{
    show_box(
        owner_,
        juce::MessageBoxOptions::makeOptionsOkCancel(icon_, title_, message_, yes_, no_, owner_),
        [on_answer_](int answer_) { on_answer_(answer_ == 1); });
}

void show_message(juce::Component *owner_, juce::MessageBoxIconType icon_,
                  const juce::String &title_, const juce::String &message_,
                  const juce::String &button_, std::function<void()> on_close_)
{
    show_box(owner_,
             juce::MessageBoxOptions::makeOptionsOk(icon_, title_, message_, button_, owner_),
             [on_close_](int) {
                 if (on_close_)
                     on_close_();
             });
}
