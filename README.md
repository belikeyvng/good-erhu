# Erhu Physical  (VST3 instrument, physical-modelling bowed string)

Monophonic erhu: bowed-string waveguide + skin/soundbox resonator + a performance layer
(legato portamento, scoops, fall-offs, tremolo, vibrato, expression, human imperfections).

## Build on Windows (Visual Studio 2022, CMake, Git installed)
    cmake -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release
The first configure downloads JUCE 8.0.4 automatically (internet needed, a few minutes).
Result:  build\ErhuPhysical_artefacts\Release\VST3\Erhu Physical.vst3
Copy that folder to  C:\Program Files\Common Files\VST3\  (needs admin), then in FL Studio:
Options > Manage plugins > Find plugins (or "Verify plugins"). It appears as an instrument.
A standalone app is built too (build\ErhuPhysical_artefacts\Release\Standalone) for quick testing.

## Build in the cloud instead (nothing big to install)
1. Make a free GitHub account, create a new repository, upload everything in this folder
   (including the hidden .github folder - drag the whole folder onto the upload page).
2. Open the repository's Actions tab. "Build Windows VST3" runs by itself (about 5-10 minutes).
3. Click the finished run, download the artifact "ErhuPhysical-VST3" (a small zip), unzip it, and
   copy "Erhu Physical.vst3" to C:\Program Files\Common Files\VST3\ .
If the run fails, open it, copy the red error lines, and send them over.

## Playing it
Notes D4 (MIDI 62) to A6 (MIDI 93) are the real erhu range. Below D4 or above ~A6 the string can
jump an octave. Overlapping notes = legato (slide). Separate notes = new bow stroke.

Keyswitches (FL Studio naming, C5 = middle C; they make no sound):
    C2  Sustain      C#2 Tremolo      D2  Scoop       D#2 Fall-off     E2  Staccato
(you can also click the articulation buttons in the plugin)

MIDI:  velocity = bow dynamics & attack softness   CC1 = vibrato depth   CC11 = expression (crescendo)
       pitch bend = glide (range set by the BEND knob)   CC123 = all notes off

## Offline engine tests (no JUCE needed; any C++17 compiler)
    g++ -O2 -std=c++17 Tests/test_sweep.cpp -o test_sweep && ./test_sweep 44100 0.8 0.35
Also test_onset, test_rates, and test_engine (renders WAVs of MIDI-style scenarios).

## Layout
    Source/ErhuEngine.h      the whole instrument (header only, no JUCE; real-time safe)
    Source/Plugin*.{h,cpp}   JUCE wrapper: MIDI, keyswitches, parameters, editor
    reference/erhu_proto.py  the Python prototype the engine was ported from
