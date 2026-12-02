# good-erhu
Physical-modelling Chinese erhu VST3 instrument: a bowed-string waveguide with a skin/soundbox body, legato slides, scoops, tremolo, vibrato and human imperfections. Built with JUCE.

A monophonic VST3 instrument that models the Chinese erhu with physical modelling instead of samples. The aim is a thin, sharp, graceful tone, with the slides, vibrato and bowing noises of a real player.

# How it works

String: a digital waveguide with a stick-slip bow-friction model. The bow tracks the vibrating length of the string, as a real player's does, so even very soft playing stays stable.
Body: parallel resonators stand in for the python-skin membrane and soundbox. These are placeholder values for now, to be fitted against real erhu recordings.
Performance layer: legato portamento, scoops, fall-offs, tremolo (rapid bow reversals), vibrato, expression, and humanizing (timing and tuning drift, bow-change thumps, finger rustle, occasional scratchy attacks).

# Playing it

Velocity sets bow dynamics and attack softness.
CC1 sets vibrato depth and CC11 shapes crescendos.
Pitch bend glides.
Overlapping notes slide into each other, and separate notes start a new bow stroke.
Five articulations, switched by silent keyswitch notes or the on-screen buttons: Sustain, Tremolo, Scoop, Fall-off, Staccato.
The real erhu range is D4–A6; the plugin is not reliable outside it.

Interface: 17 knobs for bow pressure, bow position, brightness, body, noise, humanize, vibrato, portamento, scoop, tremolo speed, pitch-bend range, attack, release and master level. There is also a legato switch.

Status: early prototype. The sound engine has been tested offline for pitch accuracy and string stability across the range. The JUCE plugin shell was written but not yet compiled, and the sound has not been compared with real erhu recordings. The 95%-realism target is still ahead of us.

Building: CMake and JUCE 8, with a GitHub Actions workflow that builds the Windows VST3 in the cloud.
