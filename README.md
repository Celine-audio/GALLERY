<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/icons/logo.svg">
    <img alt="Céline" src="docs/readme/logo-light.svg" width="200">
  </picture>
  <br><br>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/gallery.svg">
    <img alt="GALLERY" src="docs/readme/gallery-light.svg" width="300">
  </picture>
</p>

<p align="center">
  <b>Four-cabinet impulse response loader.</b><br>
  Load up to four cabinets, blend them on one pad, and compare them side by side.
</p>

<p align="center">
  <a href="https://github.com/Celine-audio/GALLERY/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/Celine-audio/GALLERY?color=7647c0&label=release"></a>
  <img alt="VST3, AU, CLAP, LV2" src="https://img.shields.io/badge/VST3%20·%20AU%20·%20CLAP%20·%20LV2-37364a">
  <img alt="macOS, Windows, Linux" src="https://img.shields.io/badge/macOS%20·%20Windows%20·%20Linux-37364a">
  <a href="COPYING"><img alt="AGPLv3" src="https://img.shields.io/badge/licence-AGPLv3-37364a"></a>
</p>

<p align="center">
  <a href="https://github.com/Celine-audio/GALLERY/releases/latest"><b>Download</b></a> ·
  <a href="https://celine-audio.github.io/CelineWebsite/">Website</a>
</p>

<p align="center">
  <img alt="GALLERY's editor with four cabinets loaded: the library on the left listing a folder of 4x12 captures, the blend pad below it, the four spectra drawn in teal, red, purple and gold over their combined blend in white, and a row per cabinet underneath with switches, file, resolution, alignment, pan and cuts." src="docs/screenshots/interface.png" width="900">
</p>

## How it works

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/readme/load.svg" width="40" alt=""><br>
      <b>1 · Load</b><br>
      <sub>Drag up to four captures from the library, or drop files from your desktop.</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/readme/blend.svg" width="40" alt=""><br>
      <b>2 · Blend</b><br>
      <sub>Align, blend, and pan up to four cabinets on one XY pad, always summing to unity.</sub>
    </td>
  </tr>
</table>

## Features

<table>
  <tr><td width="48" align="center"><img src="docs/readme/library.svg" width="24" height="24" alt=""></td><td><b>Library</b></td><td>Point it at your capture folder once. It lists every subfolder, searches all of them, and remembers the folder between sessions.</td></tr>
  <tr><td width="48" align="center"><img src="docs/readme/routing.svg" width="24" height="24" alt=""></td><td><b>Routing</b></td><td>Four cabinets in parallel, two parallel chains of two, or all four in series.</td></tr>
  <tr><td width="48" align="center"><img src="docs/readme/eq.svg" width="24" height="24" alt=""></td><td><b>Cuts</b></td><td>Per-cabinet low and high cuts (6 to 24 dB/oct).</td></tr>
  <tr><td width="48" align="center"><img src="docs/readme/resolution.svg" width="24" height="24" alt=""></td><td><b>Resolution</b></td><td>Normal (2048 samples, 43 ms), High (8192 samples, 171 ms), or Ultra (54000 samples, 1.125 s) at 48 kHz, per cabinet.</td></tr>
  <tr><td width="48" align="center"><img src="docs/readme/export.svg" width="24" height="24" alt=""></td><td><b>Export</b></td><td>Render the active blend with routing, cuts, pan, and alignment as a 24-bit WAV impulse response.</td></tr>
  <tr><td width="48" align="center"><img src="docs/readme/passthrough.svg" width="24" height="24" alt=""></td><td><b>Safe when empty</b></td><td>Passes audio through untouched when no captures are loaded, so inserting it never mutes a track.</td></tr>
</table>

Every capture is level-matched so its loudest frequency sits at unity, letting you audition
cabinets for tone rather than loudness. Stereo captures prompt you to pick a channel.

## Install

| | Formats |
|---|---|
| **macOS** 11+ | VST3 · AU · CLAP · LV2 |
| **Windows** | VST3 · CLAP · LV2 |
| **Linux** | VST3 · CLAP · LV2 |

On macOS, open the `.dmg` and drag each format onto the corresponding folder. On Windows, run the
`-Setup.exe` installer. The `.zip` files contain the individual files for installing by hand.

> [!NOTE]
> The builds are not code-signed, so Gatekeeper and SmartScreen will warn on first run.
> On macOS, clear each file you install with:
> ```bash
> xattr -d com.apple.quarantine <file_path>
> ```

<p>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/logos/VST.png">
    <img alt="VST Compatible. VST is a registered trademark of Steinberg Media Technologies GmbH" src="docs/logos/VST_2.png" height="78">
  </picture>
  &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/logos/AU-onwhite.svg">
    <img alt="Audio Units" src="docs/logos/AU.svg" height="78">
  </picture>
  &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/logos/CLAP-white.png">
    <img alt="CLAP" src="docs/logos/CLAP.svg" height="70">
  </picture>
  &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/logos/lv2_white.svg">
    <img alt="LV2" src="docs/logos/lv2_black.svg" height="52">
  </picture>
</p>

## Build

Needs **CMake 3.25+** and a **C++23** compiler. The submodules are required (JUCE, the
shared interface, the shared CMake modules and the CLAP wrapper):

```bash
git clone --recursive https://github.com/Celine-audio/GALLERY.git
cmake -B Builds -DCMAKE_BUILD_TYPE=Release
cmake --build Builds
ctest --test-dir Builds --output-on-failure
```

If you cloned without `--recursive`, run `git submodule update --init --recursive`.
Add `-G Ninja` if available. On macOS, `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` builds a
universal binary.

Built on [JUCE](https://juce.com) 9, with the build system derived from
[Pamplejuce](https://github.com/sudara/pamplejuce) and CLAP from
[clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions).

## Licence

<img alt="Licensed under the GNU AGPL v3" src="docs/logos/AGPLv3.svg" height="48" align="right">

GALLERY is free software under the [GNU AGPL v3](COPYING), inherited from JUCE's free licence.
The full notices are in [`LICENSE`](LICENSE) and [`THIRD-PARTY-NOTICES`](THIRD-PARTY-NOTICES),
and in the plugin under **Settings → About**.

Using it costs nothing and obliges nothing. The audio you record and the blends you export
are yours. You may fork and modify it, provided you do so under the AGPLv3.

Provided as-is, without warranty of any kind. No liability can be claimed for any harm or
damage caused by its use.

**AI disclosure.** GALLERY contains no AI. AI assistants were used alongside the authors
during development. GALLERY remains the authors' work.

<details>
<summary><b>Credits</b></summary>

- Build system derived from [Pamplejuce](https://github.com/sudara/pamplejuce), © 2022 Sudara Williams, MIT
- Icons from [Font Awesome Free](https://fontawesome.com), © Fonticons, Inc., under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)
- Typeface [Inter](https://github.com/rsms/inter), © 2016 The Inter Project Authors, under the SIL OFL 1.1
- Typefaces [Jura](https://github.com/ossobuffo/jura),
  [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) and
  [Nico Moji](https://fonts.google.com/specimen/Nico+Moji), under the SIL OFL 1.1
- VST® is a registered trademark of Steinberg Media Technologies GmbH

</details>
