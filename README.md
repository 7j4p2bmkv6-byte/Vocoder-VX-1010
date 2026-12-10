# VX-1010 Vocoder - Norrsken instrument suite

A playable channel vocoder: sing or talk into a mic, play the keyboard, and the built-in synth "speaks".
Builds as **VST3 instrument** and a **Standalone app** (Windows), styled in the Norrsken aurora look.

## Repository layout (upload exactly like this)
```
.github/workflows/build.yml
CMakeLists.txt
README.md
Source/   (8 files: VxDsp.h, CarrierSynth.h, VocoderEngine.h, NorrskenLook.h, PluginProcessor.h/.cpp, PluginEditor.h/.cpp)
installer/VX1010.iss
Resources/norrsken_logo.png   (optional - your Norrsken logo; used in the header and as app icon)
```

## Quick start
* **Standalone:** start *VX-1010 Vocoder*, open **Options > Audio/MIDI Settings**, pick the mic as input and your MIDI keyboard.
  JUCE mutes the input on first start to avoid feedback - untick **Mute audio input** (use headphones).
* **In a DAW:** load VX-1010 on an instrument track and route the mic to the plug-in's *Voice* input.
  Hosts that only give instruments a sidechain (e.g. Cubase): route the mic to the sidechain and set **Voice Input = Sidechain In**.

## Features
| Section | Controls |
|---|---|
| Carrier | Synth / External / Synth+Ext / Noise (whisper); Saw, Square, PWM pulse, 7-voice Super saw; Sub, Noise, Octave, Fine, Bend range |
| Pitch source | Keyboard (16-voice poly), **Voice Track** (follows your sung pitch, snapped to scale & key), **Robot** (fixed note, no keyboard needed) |
| Play | ADSR, Glide, Mono legato, delayed Vibrato, VC-10 style **Accent bend**, **Chord Memory** (one key = chord), **Hold** latch |
| Vocoder | 8-40 bands, Low/High range, Width, Retro (2-pole) / Precise (4-pole) filters, envelope Attack/Release, **Formant shift** +/-12 st, **Band Shift**, **Flip**, **Enhance** (carrier whitening), **Sibilance** detector + level |
| Mic & Output | Mic gain, Gate, Dry voice, BBD-style **Ensemble**, odd/even band **Stereo Spread**, Carrier bleed, Output, **FREEZE** (holds the current vowel as a pad) |
| Display | Live band spectrum, **drawable band-level curve** (drag; double-click resets), mic/out meters, Unvoiced / Frozen / tracked-note badges |
| Presets | 14 factory presets (Robot Voice, Space Choir, Vintage Ten Band, Disco Talker, Whisper, Talkbox Funk, Harmony Tracker, Freeze Pad, ...) |
