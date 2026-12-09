# Mister Liquid (rebuild)

Re-creation of DarkWare's 2005 SynthEdit effect MISTER LIQUID as a native JUCE plugin
(VST3 + AU + Standalone). All 128 patch slots from MISTERLIQUID.FXB are included
(16 named, the rest blank "Patch 17-128"), and the original background art is used.

## Easiest: build in the cloud (no Xcode needed)
1. Make a free GitHub account, create a new repository, and upload everything in this folder
   (including the hidden .github folder).
2. Open the repo's Actions tab, choose "Build Mac plugin", press Run workflow.
3. When it finishes (about 10 minutes), download the MisterLiquid-mac artifact: it holds
   Mister Liquid VST3.zip and Mister Liquid AU.zip (Intel + Apple Silicon, macOS 10.13+).
4. Unzip into ~/Library/Audio/Plug-Ins/VST3 and ~/Library/Audio/Plug-Ins/Components, then run the
   xattr commands in step 3 below.

## Build on a Mac yourself
1. Install Xcode (or Command Line Tools), CMake and git.
2. In this folder:
       cmake -B build -G Xcode
       cmake --build build --config Release
   The VST3 and AU are copied to ~/Library/Audio/Plug-Ins/ automatically.
3. Unsigned plugins are quarantined by macOS. If your DAW will not load them:
       xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Mister Liquid.vst3"
       xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Mister Liquid.component"

The project uses JUCE 7.0.12, which supports older macOS than JUCE 8. Drop arm64 from CMAKE_OSX_ARCHITECTURES
on an Intel-only toolchain.

## Test the DSP without JUCE
       g++ -std=c++17 -O2 test/render.cpp -o render && ./render out.wav
Renders the 16 named patches (a decaying 220 Hz tone through each) to a WAV and checks
for NaN/overs.

## Layout
- Source/MisterLiquidDSP.h  framework-free DSP (hydroverb, LFOs, Freeverb-style reverb, clipper)
- Source/Patches.h          generated from the FXB by tools/gen_patches.py
- Source/Plugin*.{h,cpp}    JUCE wrapper and editor
- tools/fxb.json            decoded FXB (names + per-parameter patch values)

## How it maps to the original controls (per channel, L and R)
Splash = hydroverb feedback ("Feedback" slider), Ripple = LFO modulation depth (negative
inverts), Viscosity = LFO speed, Wave = LFO shape, Reverb = normal reverb amount,
Reverb On = the reverb I/O switch. The patch values are exact; the sound is an
approximation, because the original used third-party modules (UD-Reverb, EVM LFO, EVM
SB-Clipper) whose internals I don't have. LFO wave order and the speed/depth/level scalings
are tuned guesses; adjust in Source/MisterLiquidDSP.h (Channel::process, Lfo::tick).
