**This preview fixes a fault in the Preview 1 plugins.** If you use the CLAP or VST3 plugin, please update.

## What was fixed

A project saved with Preview 1 could reopen with Terrarium's settings wrong or back at their defaults, with no error shown. It could hit any of the eleven settings, in CLAP and VST3, on Windows, Mac and Linux. LV2 and the desktop and Pico apps were never affected. The plugin now restores every setting however your DAW reads the project.

## If one of your projects was affected

1. Close your DAW and install the plugins below.
2. Open the project again. Your saved file was right all along, so it now opens with the right settings.
3. If a project opened wrong and you saved it like that, the wrong settings are what it now holds. Open an earlier copy or your DAW's backup instead.

## Downloads

| | Desktop and Pico apps | Plugins |
| --- | --- | --- |
| **Windows** x64 | [Terrarium-Windows.zip]({{BASE}}/Terrarium-Windows.zip) · extract it all, then open Terrarium.exe or Terrarium-Pico.exe | [Terrarium-Plugins-Windows.zip]({{BASE}}/Terrarium-Plugins-Windows.zip) · extract it, then run Install.cmd |
| **Mac** Apple silicon and Intel | [Terrarium-Mac.zip]({{BASE}}/Terrarium-Mac.zip) · open Install Terrarium.command | [Terrarium-Plugins-Mac-AU.zip]({{BASE}}/Terrarium-Plugins-Mac-AU.zip) · open Install Plugins.command |
| **Linux** x86-64 | [Terrarium-Linux-x86_64.tar.gz]({{BASE}}/Terrarium-Linux-x86_64.tar.gz) · needs SDL2, then run terrarium or terrarium-pico | [Terrarium-Plugins-Linux.zip]({{BASE}}/Terrarium-Plugins-Linux.zip) · extract it, then run `sh install.sh` |
| **Any browser** | [Terrarium-Living-World-Studio.html]({{BASE}}/Terrarium-Living-World-Studio.html) · save it, then open it | |

[Source code]({{BASE}}/Terrarium-source.tar.gz) · [SHA256SUMS.txt]({{BASE}}/SHA256SUMS.txt)

Close your DAW before installing, rescan afterwards, and send Terrarium's MIDI to a synth. The Mac downloads build on your own Mac and need Apple's Command Line Tools; the installer asks for them if they're missing.

## New: the Living World Studio

One page that works offline. It plays any of the nine worlds through 44 instruments and eight drum kits, with 11 ready-made ensembles, a mixer, a cell-by-cell explorer that goes fullscreen, saved mixes, and a button that renders a minute of stereo WAV.

## Also fixed

- **Sky world:** the clouds no longer turn when the wind changes heading. They keep their shape and only drift.
- **Mac:** the plugin installer no longer stops with "AU validation failed" after a good install.
- **Linux:** the downloads now run on Ubuntu 22.04 and Debian 12 as well as newer systems.
- **CLAP and VST3:** a project file that was cut short is refused instead of half opening.

## How it was checked

Every download was built, installed and tested on Linux, Windows, an Apple silicon Mac and an Intel Mac. Each installed CLAP and VST3 plugin restored its settings in every piece size a DAW could use, along with projects saved by Preview 1. clap-validator, pluginval and Apple's auval all passed. The Studio's instruments, kits, controls and WAV export were run with a real audio engine, and the page was used in Chromium.

## Still to know

- Those checks use validators, not a full session in a DAW, so try it in a new project before live use.
- The new sky hasn't been run on a Raspberry Pi yet.
- The Studio hasn't been tried in Firefox, Safari or on a phone. Its engine comes from the Preview 1 code, so its own sky still turns, and the files that build it aren't in the source archive yet.
- The modulation matrix, voices and mixer come from a patch file on your computer, not from the DAW project.
- Mac builds aren't notarized. LV2 has no picture. AAX isn't available.

<details><summary>Checksums (SHA-256)</summary>

```
{{CHECKSUMS}}
```

Built from {{COMMIT}}.
</details>
