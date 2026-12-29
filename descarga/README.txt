GB-1, by Garyware
=================

A synth with two 6-operator FM engines, side A and side B.
VST3 and standalone, for 64-bit Windows. Free.

En español: LEEME.txt


What's in this folder
---------------------
GB-1.vst3     the plugin, for your DAW (it is a folder: copy it whole)
GB-1.exe      the same synth on its own, without a DAW
LICENSE.txt   the license (GNU GPL v3)
NOTICES.txt   where each part comes from, and its license


Install the plugin
------------------
1. Extract the ZIP and close your DAW.
2. Copy the whole GB-1.vst3 folder to:
      C:\Program Files\Common Files\VST3
   Windows will ask for administrator permission.
3. Open your DAW and rescan plugins. In FL Studio:
   Options > Manage plugins > Find plugins.
4. It shows up as "GB-1", by "Garyware", among the instruments.

To update, do the same and replace the old folder.


If Windows shows a warning
--------------------------
GB-1 is not code-signed. When you open GB-1.exe, Windows may say it
"protected your PC". If you downloaded it from the link Garyware
shared, click "More info" and then "Run anyway".


First steps
-----------
1. Click the cream-colored screen at the top: 64 performances are
   already inside.
2. Move the four macros, at the bottom left. Their names tell you
   what they do.
3. "Presets", under A or B, changes the voice on that side. Three
   cartridges are included, and you can open your own DX7 .syx files.
4. "Save" keeps your version. The factory performances cannot be
   overwritten: give yours another name.

GB-1.exe: choose your audio device and MIDI keyboard in
Options > Audio/MIDI Settings.


Where your sounds are saved
---------------------------
Paste this into the address bar of a Windows folder:
   %APPDATA%\Garyware

   GB-1 Performances    your performances
   GB-1 Voices          your voices
   GB-1 Shapes          your LFO shapes

New cartridges go to the folder of the last cartridge you opened,
or to "GB-1 Cartridges" in Documents.


Uninstall
---------
Delete GB-1.vst3 from C:\Program Files\Common Files\VST3, and
GB-1.exe. Your sounds stay in the folders above.


Good to know
------------
- Tested on Windows 11 with FL Studio 20 and REAPER 7. Other DAWs
  may work, but are untested.
- Not tested yet: aftertouch, and the standalone version with a real
  MIDI keyboard. If you try them, tell Gary how it went.
- Found a bug? Send your DAW, your Windows version and the steps to
  repeat it.


License and source code
-----------------------
GB-1 is free software under the GNU GPL v3 (see LICENSE.txt), with
no warranty. Source code of this version:
   @CODIGO@

GB-1 is an independent project, not affiliated with or endorsed by
Yamaha Corporation. DX7 is mentioned only to describe the cartridge
format and the type of synthesis.
