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
#include <set>

#include <juce_audio_processors/juce_audio_processors.h>

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter();

TEST_CASE("Editor opens, paints and reopens", "[editor]")
{
    std::unique_ptr<juce::AudioProcessor> plugin(createPluginFilter());
    for (int i = 0; i < 2; ++i)
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(plugin->createEditorIfNeeded());
        REQUIRE(editor);
        REQUIRE(editor->getWidth() > 0);
        REQUIRE(editor->getHeight() > 0);

        const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        std::set<juce::uint32> colours;
        for (int x = 0; x < image.getWidth(); x += 3)
        {
            for (int y = 0; y < image.getHeight(); y += 3)
            {
                colours.insert(image.getPixelAt(x, y).getARGB());
            }
        }
        REQUIRE(colours.size() > 10);
        plugin->editorBeingDeleted(editor.get());
    }
}
