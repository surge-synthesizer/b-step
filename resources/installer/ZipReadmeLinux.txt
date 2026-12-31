B-Step: a MIDI step sequencer from the Surge Synth Team

To install B-Step in your home directory, unzip the whole archive, open a
terminal in the unzipped folder, and run

    bash install-to-home.sh

Do not use sudo. This installs

    VST3               ~/.vst3/B-Step.vst3
    CLAP               ~/.clap/B-Step.clap
    LV2                ~/.lv2/B-Step.lv2
    Standalone         ~/.local/bin/B-Step

Then rescan plugins in your DAW. To upgrade, run the script from the newer
zip. To uninstall, run

    bash install-to-home.sh --uninstall

Your projects and settings, in the B-Step folder in Documents, are never
touched.

B-Step's binaries are distributed under the AGPL3, in the LICENSE file.
