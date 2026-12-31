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

#define CATCH_CONFIG_RUNNER
#include <catch2/catch2.hpp>

#include <cstdlib>
#include <juce_gui_basics/juce_gui_basics.h>

int main(int argc, char *argv[])
{
    // b-step writes to its folder, so keep it out of the real home
    const juce::File home = juce::File::createTempFile("bstep-tests");
    home.createDirectory();
#if JUCE_WINDOWS
    // its known folders ignore the environment
    _putenv_s("BSTEP_DOCUMENT_FOLDER", home.getFullPathName().toRawUTF8());
#else
    unsetenv("BSTEP_DOCUMENT_FOLDER");
    for (const char *name : {"XDG_DATA_HOME", "XDG_CONFIG_HOME"})
    {
        unsetenv(name);
    }
    setenv("HOME", home.getFullPathName().toRawUTF8(), 1);
    setenv("CFFIXED_USER_HOME", home.getFullPathName().toRawUTF8(), 1);
#endif

    int result = 0;
    {
        juce::ScopedJuceInitialiser_GUI init;
        result = Catch::Session().run(argc, argv);
    }

    home.deleteRecursively();
    return result;
}
