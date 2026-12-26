PLEROMA, the plugin

A grain synthesizer with no samples in it: 256 tiny sounds on a map. This is the
sound engine of the Pleroma firmware for the M-VAVE FM-1. You don't need an FM-1.


macOS 11 or later, Apple and Intel chips

Open Pleroma-...-macOS.pkg. It isn't signed with a paid Apple certificate, so the
first time macOS won't open it: press Done, then go to System Settings > Privacy &
Security, scroll down, and press Open Anyway next to its name.
It installs the Audio Unit (Logic, GarageBand), the VST3 (Ableton Live, Bitwig,
Cubase, Reaper, FL Studio ...) and an app that plays without a DAW.


Windows 10 or later, 64-bit

Copy the folder Pleroma.vst3 into  C:\Program Files\Common Files\VST3
then let your DAW scan for plugins again. Pleroma.exe is the same synth without a
DAW. Windows may warn that it doesn't know who made it: More info, Run anyway.


To begin

Hold a chord. Drag the cursor over the map: left is dark, right is bright, low is
calm, high is noisy. The arrows at the top go through 16 scenes. For chords from one
key, turn Progression.

Host tempo takes the tempo from your project and lays the steps on its beats.

Guide:   https://bestchickcorea.github.io/pleroma/manual/#plugin
Source:  https://github.com/BestChickCorea/pleroma

Pleroma's own source is under the Mozilla Public License 2.0. The plugin is built
with JUCE (https://juce.com), used under the GNU AGPL 3.0, so the plugin as a whole
is under the AGPL 3.0: https://www.gnu.org/licenses/agpl-3.0.html
VST is a registered trademark of Steinberg Media Technologies GmbH.
