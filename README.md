# UE4-Dumper

External runtime dumper for Unreal Engine (UE4 / UE5) Windows games (`x64` / `x86`), featuring automatic process detection, runtime Auto Offset Finder, text dumps, universal skeleton/bone dumping, and a multi-package Internal C++ SDK generator.

---

## Features

- **Automatic Target Detection**: Automatically detects running Unreal Engine game windows/processes, with manual selection by index, executable name (e.g., `Game-Win64-Shipping.exe`), or PID if needed.
- **Auto Offset Finder**: Dynamically resolves `GNames` / `FNamePool` (UE4 <4.23 & 4.23+/UE5), `GUObjectArray`, `UStruct` / `UField` / `FField` / `UProperty` layouts, `GWorld`, and `ProcessEvent` without manual hardcoding (`F9` to re-scan anytime).
- **Internal C++ SDK Generator**: Emits organized Dumper-7 style package C++ headers, structs, classes, enums, and function params under `SDK/`.
- **Universal Bone & Socket Dumper**: Extracts skeletal hierarchies, parent indices, and sockets across local pawns, world actors, `SkeletalMesh` / `SkinnedAsset`, and `Skeleton` objects (`BonesDump.txt`).
- **Text Dumps**:
  - `OffsetsDump.txt` — Resolved engine offsets
  - `FNameStrings.txt` — Global `FNamePool` / `TNameEntryArray` strings
  - `Objects.txt` — Full `GUObjectArray` object list
  - `SDK.txt` / `SDKW.txt` — Class/Struct dumps via `GUObjectArray` / `GWorld`
  - `ActorsDump.txt` — Active actors in `GWorld`

---

## Keybinds (`F1` – `F9`, `End`)

| Key | Action | Output |
| --- | --- | --- |
| `F1` | Dump Strings | `FNameStrings.txt` |
| `F2` | Dump Objects | `Objects.txt` |
| `F3` | Dump SDK TXT (`GUObjectArray`) | `SDK.txt` |
| `F4` | Dump SDKW TXT (`GWorld`) | `SDKW.txt` |
| `F5` | Dump Actors | `ActorsDump.txt` |
| `F6` | Dump Bones | `BonesDump.txt` |
| `F7` | Dump Internal C++ SDK | `SDK/` |
| `F8` | Dump All | All `.txt` files + `OffsetsDump.txt` + `SDK/` |
| `F9` | Re-run Auto Offset Finder | Updates resolved offsets and `OffsetsDump.txt` |
| `End` | Exit | Closes process handle and exits |

---

## Project Structure (`UE Dumper/`)

| File | Responsibility |
| --- | --- |
| `Includes.h` | Windows/STL headers and core runtime state (`Memory`, `TargetProcess`, `GameName`) |
| `Offsets.h` | Engine offset storage, defaults reset, summary formatting/saving |
| `Memory.h` | Process enumeration, `ReadProcessMemory` wrappers, and module lookup |
| `FNames.h` | `FString`, wide string decoding, and `FName` lookup/caching |
| `GUObjects.h` | Chunked and flat `GUObjectArray` enumeration and bulk reads |
| `Structures.h` | UE reflection object/field/property accessors |
| `PropertyFlags.h` | Text SDK property and function formatters |
| `OffsetFinder.h` | Runtime pattern and layout scanner for UE4/UE5 offsets |
| `SDKGenerator.h` | Multi-package Internal C++ SDK generator |
| `Dumper.h` | Dump routines (`DumpStrings`, `DumpObjects`, `DumpSDK`, `DumpSDKW`, `DumpActors`, `BonesDump`, `DumpInternalSDK`, `DumpAll`) |
| `Main.cpp` | Target process selection, initial offset discovery, and hotkey loop |

---

## Build (Visual Studio)

This project targets Windows using Visual Studio (`UE Dumper.slnx` / `UE Dumper.vcxproj`):

1. Clone the repository:
   ```bash
   git clone https://github.com/AscarreX/UE4-Dumper.git
   ```
2. Open `UE Dumper.slnx` in Visual Studio.
3. Select the build configuration and target architecture (`x64` or `x86`) matching the target game process.
4. Build the solution (`Build -> Build Solution`).
5. The compiled executable is placed in the solution output folder (e.g., `x64\Release`).

---

## Usage & Output Directory

1. Launch the target UE4/UE5 game and wait until it reaches the main menu or loads in-game.
2. Run the compiled `UE Dumper` executable (run as Administrator if `OpenProcess` / attaching fails).
3. Select the target Unreal process if prompted; `OffsetFinder` will run automatically and print resolved offsets.
4. Generated dumps are written to:
   ```text
   <exe_dir>\Dumped\<GameName>\
   ```
   If the game was still initializing at attach time, press `F9` once loaded to re-run `OffsetFinder`.

---

## Troubleshooting

- **Failed to attach / `No Unreal Engine process detected`**:
  - Run as Administrator and ensure the architecture (`x64` vs `x86`) matches the game binary.
  - Enter the exact `.exe` name or PID manually at the prompt if custom window/process naming is used.
- **Offsets failed to resolve at startup**:
  - Press `F9` after the game finishes loading into its menu or world.
  - Protected/custom-packed binaries with encrypted names or stripped headers may require manual offset configuration in `Offsets.h`.
- **Empty `SDKW.txt` / `ActorsDump.txt` / few bones**:
  - Load into an active level/world first so `GWorld`, `PersistentLevel`, and actors exist in memory, then dump (`F4` / `F5` / `F6`).

---

## Mobile Version

- An Android-oriented version is maintained separately: https://github.com/AscarreX/UE4-Mobile-Dumper

---

## Legal & Ethical Notice

This project is provided strictly for **educational purposes, debugging, and legitimate reverse-engineering** on software you own or have permission to analyze. Do not use it to gain unfair advantages in online games, tamper with protected binaries, or bypass licensing/anti-cheat systems. You are solely responsible for how you use it.
