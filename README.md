# Frontiers Ghost Co-op

A Sonic Frontiers (Steam) code mod for [HedgeModManager](https://github.com/hedge-dev/HedgeModManager) that lets you see your friends running around the same island as ghost Sonics, live over the internet.

Each player plays their own game and their own save. Ghosts have no collision and don't affect gameplay; they mirror the other player's position and animations in real time.

## Features

- **Steam mode (default):** finds your Steam friends who are playing Sonic Frontiers and connects through Steam's relay servers. No IPs, ports or VPN.
- **Host / Client mode:** direct UDP connection by IP for players who aren't Steam friends (needs a port forward or a VPN).
- Full animation sync (state machine layers and blend variables), smoothed with snapshot interpolation.
- Ghosts appear only when you're on the same island or Cyber Space stage.
- Ghosts look like normal Sonic, or the blue boost aura if you prefer. If you wear a costume, ghosts still look like normal Sonic when the game has that model loaded.
- Solo echo test: a copy of yourself follows you 1 second behind.

## Install

1. Install HedgeModManager and point it at Sonic Frontiers.
2. Download the zip from [Releases](../../releases), then in HedgeModManager choose **Install mod** and pick the zip. Tick the mod.
3. Launch the game with **Play** in Steam.

Everyone needs the same version of the mod.

If the game says **"Steam is in offline mode"**, delete `steam_appid.txt` in the game folder and create an empty **folder** with that exact name instead. The mod loader recreates the file on every launch, and the folder stops it.

## Playing together

**Steam mode:** be friends on Steam, launch the game, and go to the same island. The mod connects automatically, and names come from your Steam profiles.

**Host / Client mode:** set the mode in HedgeModManager (right-click the mod, then **Configure**). The host needs UDP port 27420 reachable. Clients enter the host's IP as four numbers.

**Solo test:** turn on **Echo test** and load into an island.

Problems? Look at `FrontiersGhost.log` next to the mod's DLL. It records connections, which players are on your island, and which Sonic model is used for ghosts.

> HedgeModManager 8 beta crashes when typing in text fields of a mod's settings, so the settings only use numbers and dropdowns.

## Compatibility

Built against Sonic Frontiers v1.42 (Steam). Other game versions will likely crash, because the mod hooks fixed addresses.

## Building

Requirements: Visual Studio 2022 with the C++ workload (MSVC, CMake and Ninja come with it).

```
git clone --recursive https://github.com/AlbertoRoGlez/FrontiersGhost.git
cd FrontiersGhost
build.cmd "-DGAME_FOLDER=C:\Program Files (x86)\Steam\steamapps\common\SonicFrontiers"
```

`build.cmd` builds the DLL, stages the mod in `dist/FrontiersGhost`, and writes `dist/FrontiersGhost-v<version>.zip`. It also copies the mod into `<GAME_FOLDER>/Mods/FrontiersGhost`; pass `-DINSTALL_TO_GAME_FOLDER=OFF` to skip that. Extra arguments go to the CMake configure step. If Visual Studio isn't in the default Community location, adjust the path at the top of `build.cmd`.

## How it works

- Hooks `GameModeBoot::Initialize` to register a game update listener that runs every frame.
- Reads the local player's model transform, animator states and animation variables, and sends a 632-byte state packet up to 30 times per second.
- Remote players are spawned as a custom `GameObject` with a visual model and an animator. They borrow your own Sonic's model, skeleton and animation resources, and are driven by the received states.
- Steam networking goes through the game's own `steam_api64.dll` flat API (`ISteamNetworkingMessages`), so no extra Steam SDK is needed.

## Credits

- [angryzor/rangers-sdk](https://github.com/angryzor/rangers-sdk): reverse-engineered Sonic Frontiers SDK
- [microsoft/Detours](https://github.com/microsoft/Detours): function hooking
- [angryzor/sonic-frontiers-devtools](https://github.com/angryzor/sonic-frontiers-devtools) and [SFR-Team/revisited-custom](https://github.com/SFR-Team/revisited-custom): reference for custom game objects

Sonic Frontiers is a trademark of SEGA. This is a fan project and isn't affiliated with SEGA.

## License

[MIT](LICENSE)
