# B-Step Sequencer

The B-Step Sequencer is a midi generating plugin and program which was originally authored by
Monoplugs and its principal Thomas Arndt. In March of 2022, after he had open sourced Monique
with the Surge team, Thomas donated the B-Step source to the Surge Synth Team.

If you are a developer and would like to work on B-Step, please do get in touch!

# How to build B-Step

```bash
git clone https://github.com/surge-synthesizer/b-step
cd b-step
git submodule update --init --recursive
cmake -Bignore/build -DCMAKE_BUILD_TYPE=Debug
cmake --build ignore/build --target bstep-staged
```

This puts the plugins and the standalone in `ignore/build/bstep_products`. The `bstep-installer`
target builds an installer for your platform.

To build and run the tests, configure with `-DBSTEP_BUILD_TESTS=ON` and build `bstep-tests`.

# Where B-Step keeps your files

Your projects, snapshots, chord sets, colours and settings are in `Surge Synth Team/B-Step`:

| | |
|---|---|
| macOS | `~/Music`, or `~/Documents` if the folder is already there |
| Windows | `Documents` |
| Linux | `~/Documents`, or `~/.Surge Synth Team` if you have none |

Before version 3 they were in `~/Music/B-Step Sequencer` on macOS and `Documents\b-step` on Windows. B-Step leaves that
folder alone. To keep using those files, quit B-Step and copy what is inside it into the new folder. On Linux, a
`~/Documents/B-Step` folder that is already there is still used, so there is nothing to copy.

To keep them somewhere else, set `BSTEP_DOCUMENT_FOLDER` to a full path.

# An important note about licensing

Just like with the rest of our team projects, we welcome any and all contributions from anyone who wants
to work on open source music software.

At the initial open-sourcing, the copyright to the B-Step source was held by Thomas. When open sourcing,
we had several projects - including a potential iOS port - which meant we had to think hard about licensing.

As such, we have decided that B-Step's source should be dual licensed GPL3 and MIT. That is unchanged.

The binaries we distribute for linux, mac and windows are licensed under the AGPL3, because they include
JUCE 8, which we use under the AGPL3. If you want to use B-Step's source under GPL3 or MIT without the AGPL3
applying to your binary, you need to make your own arrangements for JUCE.

As a result, we are asking individual contributors who want to contribute to B-Step to sign a CLA.
We have used the Canonical/Harmony 1.0 CLA http://selector.harmonyagreements.org with the following choices:

1. You retain copyright to your code. *We do not need you to assign copyright to us*.
2. You grant us a license to distribute your code under GPL3 or MIT; and your content under CC3 attribution

You can read the entire document [here](BStepCLA.pdf).

To agree to this document,
please add your name to the `AUTHORS` list in a git transaction where you indicate in the git log message
that you consent to the CLA. You only need to do this once, and you can do it in your first commit to the repo.
