# SkipAlready

A Guild Wars 2 addon for [Raidcore Nexus](https://raidcore.gg/Nexus) that records your NPC interaction clicks and automatically replays them when you return to the same spot — so you never have to click through the same dialog again.

This addon will NOT let you macro combat. It's designed for NPC interactions, and macros will only fire when within close proximity of a recorded NPC location.

## AI Notice

This addon has been largely created using Claude. I understand that some folks have a moral, financial or political objection to creating software using an LLM. I just wanted to make a useful tool for the GW2 community, and this was the only way I could do it.

If an LLM creating software upsets you, then perhaps this repo isn't for you. Move on, and enjoy your day.

## Screenshots

![Options panel](screenshots/options.png)
![Macro editor](screenshots/edit.png)
![Autorun window](screenshots/autorun.png)

## Features

- **Macro recording** — approach an NPC, press Start Recording, click through the dialog, press Stop. The macro is saved and named automatically from your location.
- **Proximity trigger** — a small window appears when you step within range of a recorded NPC, letting you run the macro or interact normally.
- **Interact key trigger** — optionally fire the macro automatically when you press your interact key, with a configurable delay to let the dialog open first.
- **Macro editor** — edit macro names, proximity radius, repeat count, initial delay, and individual click positions and timings. Draggable numbered circles show each click on screen.
- **Repeats** — run a macro multiple times in one go (useful for Mystic Forge or bulk crafting).
- **Navigation** — easily find a previously recorded NPC using a compass with bearing and live distance readout
- **Settings grouped by map** — macros are listed under their expansion and map, and the current map is expanded automatically when you open settings.

## Requirements

- [Raidcore Nexus](https://raidcore.gg/Nexus) (API v6)

## Installation

Copy `SkipAlready.dll` to your GW2 Nexus addons directory:
```
<GW2>/addons/SkipAlready.dll
```

Macros and settings are stored in:
```
<GW2>/addons/SkipAlready/
```

## Building

Cross-compiled for Windows on Linux using MinGW:

```bash
cmake -B build -S .
cmake --build build
```

Output: `build/SkipAlready.dll`

## License

MIT

## Third-Party Licenses

- **[Dear ImGui](https://github.com/ocornut/imgui)** © 2014–2021 Omar Cornut — MIT License
- **[nlohmann/json](https://github.com/nlohmann/json)** © 2013–2025 Niels Lohmann — MIT License
- **[Nexus API](https://raidcore.gg/Nexus)** © Raidcore.GG — MIT License


