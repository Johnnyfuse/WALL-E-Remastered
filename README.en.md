# WALL-E Remastered

[Русский](README.md) · **English**

## 0.25.0 · Vulkan Preview

[**Download 0.25.0 for Windows x64**](preview/WALL-E-Vulkan-Preview-Setup.exe?raw=true) · [SHA-256](preview/SHA256.txt)

Choose a resolution on the developer panel and click **Тест Vulkan**. Four scenes stress geometry, lighting and particles. The standalone Rust renderer saves screenshots, graphs and CSV files. To measure gameplay, start a chapter from the same panel and read the `DevStats` entries in `Remastered/render.log`. [Methods and results](docs/VULKAN.md)

This branch builds on 0.23.2. It lets you try the current mod effects with Vulkan through [DXVK 3.2.1](https://github.com/doitsujin/dxvk/releases/tag/v3.2.1). [Build and test instructions](docs/VULKAN.md)

Click **DirectX 9** at the top of the launcher and start the game. Click **Vulkan · тест** to switch back. The selection persists across quality presets. If the DXVK preflight fails, the launcher selects DirectX 9 for that session. Check the latest `Backend=` entry in `Remastered/render.log` for the selected renderer.

The preview replaces the installed mod. To return to the stable release, remove the preview with its installer and install the stable version. Removing the mod also removes the optional ×4 texture pack.

## Stable release and general instructions

**Unofficial graphics mod for WALL-E (2008) on PC · 0.23.2 Universal**

WALL-E Remastered keeps the original texture artwork and changes how surfaces respond to light. On Earth, lamps bring out the dents in metal panels. Aboard the Axiom, polished floors reflect objects in view. The launcher lets you adjust the graphics, preview stickers on WALL-E and EVE, or jump straight to a chapter.

> **Created with AI assistance.** The project uses OpenAI Codex (GPT-6) and Universal Modder for development and testing. The project creator directed the work, chose the visual changes, tested builds, and reported bugs. [Read the full credits](#ai-assistance-and-credits).

[**Download for Windows x64**](https://github.com/Johnnyfuse/WALL-E-Remastered/releases/latest/download/WALL-E-Remastered-Setup.exe) · [SHA-256](https://github.com/Johnnyfuse/WALL-E-Remastered/releases/latest/download/SHA256.txt) · [All releases](https://github.com/Johnnyfuse/WALL-E-Remastered/releases) · [Player guide (RU)](docs/PLAYER-GUIDE.md) · [Changelog (RU)](CHANGELOG.txt) · [Build from source (RU)](docs/BUILD.md)

**Steam hotfix · 0.23.2**

If 0.23.1 stopped at `DATAS\SHARED.DPC`, close the old installer and run 0.23.2. Select the folder containing WALL-E.exe. Setup recognizes both the tested stock Steam textures and the earlier localized set. Keep your language and game files. Reinstalling preserves a compatible 4× pack.

## 4× texture pack and game settings

In the launcher, click **Установить пакет ×4** (Install 4× pack). This offline step needs another 7.7 GiB. The launcher builds 4,128 maps from your installed game. Four AI-generated detail textures add surface variation to 3,859 eligible maps. The game uses its own utility maps and fonts. Without the pack, the renderer reconstructs surfaces on demand.

[Download the four DDS detail textures](download/WALL-E-HD-Materials.zip) · The installer already includes them. **Настройки игры** (Game settings) provides adapter, resolution, anti-aliasing, texture quality, filtering, anisotropy and keyboard bindings for both players. Use the original GameSetup for language and controllers if available.

## Original vs. Remastered

The original Steam release is on the left and the mod is on the right. Click a screenshot to open the **2560 × 1440** PNG. The screenshots come from separate play sessions, so WALL-E’s pose, particle effects, and camera position may vary slightly.

| Original Steam release | WALL-E Remastered |
| :---: | :---: |
| [![A corridor aboard the Axiom in the original game](docs/screenshots/axiom-steam.jpg)](docs/screenshots/full/axiom-steam.png) | [![The same corridor with floor reflections and soft shadows](docs/screenshots/axiom-018.jpg)](docs/screenshots/full/axiom-018.png) |
| **Axiom** · Corridor | **0.18** · Floor reflections and shadows under the tracks |
| [![WALL-E near the windows on Earth in the original game](docs/screenshots/earth-steam.jpg)](docs/screenshots/full/earth-steam.png) | [![WALL-E on Earth with updated surface materials](docs/screenshots/earth-016.jpg)](docs/screenshots/full/earth-016.png) |
| **Earth** · Platform by the windows | **0.16** · Floor detail and lighting on WALL-E’s body |

[**Open the gallery (RU)**](docs/GALLERY.md) for EVE in flight, tunnel lighting, stickers on both robots, and a side-by-side look at 2× textures.

## Launcher and workshop

![Launcher 0.19.1 showing WALL-E in the workshop, graphics presets, and the Steam play button](docs/launcher.png)

## Features

| Feature | What you’ll see |
| --- | --- |
| Lighting and shadows | Contact-hardening shadows (PCSS), shadow maps for up to two lamps at once, ambient occlusion (GTAO or SSAO), volumetric lighting, and light from the ten nearest lamps. |
| Surface detail and materials | The installer generates 4,128 sets of material maps from the original textures. These control surface relief, gloss, roughness, metallic appearance, and glow. |
| Screen-space reflections (SSR) | Reflective surfaces show objects visible on screen. On the Axiom, the mod hides two types of simulated reflections when SSR renders successfully. |
| Screen-space global illumination (SSGI) | Light bouncing off a surface casts some of its color onto nearby objects. Stabilization reduces flicker in indirect lighting and reflections as you move. |
| Texture scale | Economy 1×, Balanced 2×, Full 4×. Custom supports all four options including 3×. |
| Workshop | Rotate and zoom in on 3D models of WALL-E and EVE. Choose from five sticker designs or import a PNG, then pick a side and adjust the size. |
| Developer panel | Choose from 37 starting points, including 27 story chapters. Search by map or mission, select one of nine character models, set starting health and laser charge, or skip cutscenes. |

The launcher and installer use Russian labels. Start with **Balanced** (Баланс). Choose **Full** (Полный) for global illumination. For a higher frame rate, try **Economy** (Экономный) or turn off volumetric lighting and reflections under **Custom** (Свой). Changes take effect the next time you launch the game.

**Lighting in 0.22.0.** Look under crates and along the seams where walls meet the floor. Ground-truth ambient occlusion (GTAO) estimates how much light nearby surfaces block. Screen-space global illumination (SSGI) now uses 50 samples instead of 32 and checks for blockers at four points instead of two. Full enables both effects. Balanced keeps GTAO without SSGI, and Economy retains SSAO. Custom lets you toggle the effects independently.

**Materials in 0.21.0.** Look at WALL-E’s body or floor panels from an angle to see the new surface depth. Parallax occlusion mapping (POM) lets raised details hide parts of nearby recesses. Balanced uses four steps, while Full and Custom use up to eight. Surfaces without suitable maps keep the previous shading. Lamp highlights now respond to surface gloss. Enabling 2× textures also enables up to 16× anisotropic filtering on supported GPUs.

**Shadows in 0.20.0.** Full and Custom use a 2048 × 2048 sun shadow map and can capture shadows from off-screen objects for up to two lamps at once. At 1440p, the native shadow mask increases from 640 × 360 to 1280 × 720. Balanced uses PCSS with one shadow-mapped lamp. Economy retains the previous map sizes and fixed filtering.

## Compatibility

You’ll need your own installed copy of WALL-E for Windows. Make sure the original game runs before installing the mod. The mod does not include the game. Any disc or client requirements for your edition still apply.

| Edition | Testing status |
| --- | --- |
| Steam, App ID 331750, build 534809 | Primary development platform. Tests for 0.19.1 covered installation on a copy of the game files, selection of the Steam launch method, file restoration, and removal. |
| Russian DVD (2008) | Tests for 0.19.0 covered mod installation, the desktop shortcut, and the workshop. The game requested the original disc, so level loading remains unverified. The files for this edition were checked again for 0.19.1. |
| Other 32-bit PC editions | Experimental. The installer checks the archives, shaders, and executable format. Tests confirmed which executable the launcher selects for direct launch. Compatibility varies by build. |

For 0.22.0, we tested installation and removal on test copies. At 2560 × 1440 on Steam, we checked the opening scenes on Earth and the Axiom with the Full preset, plus Balanced settings on the Axiom and Economy settings on Earth. We have not tested a full playthrough.

## Installation

1. Make sure you have Windows 10 or 11 (x64), .NET Framework 4.8, the DirectX 9 components required by the game, and at least **1,550 MiB** of free disk space. Close the game and launcher.
2. Download [WALL-E-Remastered-Setup.exe](https://github.com/Johnnyfuse/WALL-E-Remastered/releases/latest/download/WALL-E-Remastered-Setup.exe). The installer and launcher are unsigned. You can verify the download against the [published SHA-256 checksum](https://github.com/Johnnyfuse/WALL-E-Remastered/releases/latest/download/SHA256.txt).
3. Check the detected folder. If needed, click **Browse** (Обзор…) and select the folder containing `WALL-E.exe` or its parent folder. The parent folder should also contain `LibPc_Common\shaders`.
4. Leave the desktop shortcut option checked and click **Install** (Установить). Wait for the installer to generate the material maps. It places the mod in a `Remastered` folder next to `WALL-E.exe`.
5. Open the desktop shortcut or run `Remastered\WALL-E-Launcher.exe`. Choose a preset and click **Play** (Играть). To jump straight to a mission, open **Developer** (Разработчик).

### How the mod handles game files

During a session, the launcher places a local Direct3D 9 module (`d3d9.dll`) next to the game executable and temporarily replaces 11 shaders. Selecting a chapter also changes game scripts for that session. A separate process restores the original files when you exit. Wait for it to finish before launching the game again.

- **After a crash**, close the game and click **Restore files** (Восстановить файлы). If the problem persists, keep the `Remastered\Session` folder intact for troubleshooting.
- **To update or uninstall**, run the same installer, select the existing game folder, and click **Reinstall** (Переустановить) or **Remove mod** (Удалить мод). Your personal settings are preserved.
- **If another mod uses a local `d3d9.dll`**, disable it first using its own instructions. The installer will leave the existing file untouched.
- **If the game executable changes**, reinstall the mod for the new build. If required game resources fail validation, verify the original game files.

## Limitations and bug reports

SSR and SSGI rely on what the camera can see. Some reflections and indirect lighting may disappear as you turn the camera. Texture scaling preserves the original artwork but cannot recover missing detail. Missions can override your choice of character or abilities. Network play and split-screen modes are untested.

When [reporting a bug](https://github.com/Johnnyfuse/WALL-E-Remastered/issues), include the mod version, game edition, Windows version, GPU, graphics preset, level name, and steps to reproduce the problem. Attach a screenshot or the relevant lines from `Remastered\render.log` and `session-status.log`. The [player guide (RU)](docs/PLAYER-GUIDE.md) lists the session log location. Remove personal information from paths and logs before posting.

## AI assistance and credits

This project was **created with AI assistance**. [Johnnyfuse](https://github.com/Johnnyfuse) proposed the remaster, set priorities, reviewed the visuals, and helped test the game. OpenAI Codex (GPT-6) assisted with programming, shaders, the user interface, builds, diagnostic tools, and documentation. Universal Modder helped with game analysis and testing.

The launcher and installer use C# and WPF. The graphics module and material map generator use C++, Direct3D 9, and HLSL. The installer generates material maps locally from your installed game.

This independent project has no affiliation with Disney, Pixar, THQ, or Valve. All names, characters, and original game assets belong to their respective rights holders.
