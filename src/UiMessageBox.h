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

#ifndef UIMESSAGEBOX_H_INCLUDED
#define UIMESSAGEBOX_H_INCLUDED

#include "App.h"

#include <functional>

// boxes never block, and close unanswered when their owner is deleted
void show_box(juce::Component *owner_, const juce::MessageBoxOptions &options_,
              std::function<void(int)> on_answer_);

void show_question(juce::Component *owner_, juce::MessageBoxIconType icon_,
                   const juce::String &title_, const juce::String &message_,
                   const juce::String &yes_, const juce::String &no_,
                   std::function<void(bool)> on_answer_);

void show_message(juce::Component *owner_, juce::MessageBoxIconType icon_,
                  const juce::String &title_, const juce::String &message_,
                  const juce::String &button_, std::function<void()> on_close_ = nullptr);

#endif // UIMESSAGEBOX_H_INCLUDED
