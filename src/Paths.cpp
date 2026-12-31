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

#include "App.h"

#include <iostream>
#include <stdexcept>

#include <sst/plugininfra/paths.h>

namespace
{
constexpr const char *vendor_name = "Surge Synth Team";
constexpr const char *product_name = "B-Step";

juce::File to_juce_file(const fs::path &path)
{
#if JUCE_WINDOWS
    return juce::File(juce::String(path.wstring().c_str()));
#else
    return juce::File(juce::String::fromUTF8(path.string().c_str()));
#endif
}

juce::File no_home_folder(const char *why)
{
    static const juce::File folder = [why] {
        const auto temp =
            to_juce_file(sst::plugininfra::paths::createTemporaryDirectory(product_name));
        std::cerr << "B-Step: " << why << ". Keeping user data in " << temp.getFullPathName()
                  << " until it is cleared." << std::endl;
        return temp;
    }();
    return folder;
}
} // namespace

juce::File get_app_folder()
{
    const auto override_folder =
        juce::SystemStats::getEnvironmentVariable("BSTEP_DOCUMENT_FOLDER", {});
    if (juce::File::isAbsolutePath(override_folder))
    {
        return juce::File(override_folder).getChildFile(vendor_name).getChildFile(product_name);
    }

    try
    {
        return to_juce_file(
            sst::plugininfra::paths::bestDocumentsVendorFolderPathFor(vendor_name, product_name));
    }
    catch (const std::runtime_error &e)
    {
        return no_home_folder(e.what());
    }
}
