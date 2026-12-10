# Factorio Achievement Enabler

Lets modded Factorio games store and unlock achievements as if they were vanilla.

## Supported versions

| Factorio | Status |
|---|---|
| 2.1.25 (build 88022, incl. Space Age) | supported, patterns verified byte for byte |
| 2.1.7 and older | supported by the original generic patterns |
| anything newer | will try, but check `version_enabler.log` |

Support for 2.1.25 is an addition on top of the original patch set: the generic
patterns from v1.0.17 no longer describe the achievement code reliably, so this
fork carries exact patterns for the 2.1.25 layout and only falls back to the
generic ones when the exact set does not fully apply.

## Installation

Grab the latest `version.dll`:

- [Releases page](/../../releases) (preferred once an asset is attached), or
- the prebuilt copy committed in this repo:
  [`dist/version.dll`](dist/version.dll)
  direct download:
  `https://raw.githubusercontent.com/duktig666/FactorioAchievementEnabler/master/dist/version.dll`

Put it next to `factorio.exe` (`Factorio\bin\x64`). The matching SHA256 is in
[`dist/SHA256.txt`](dist/SHA256.txt).

If you use Steam, add `cmd /c start "" %command%` as the launch options under the
game properties.

![image](https://user-images.githubusercontent.com/65210810/190045080-6ef99754-1c7c-4064-b51e-8cefe155660e.png)

## Checking whether it worked

The DLL writes `version_enabler.log` next to `factorio.exe` every time the game
starts. A healthy 2.1.25 run looks like this:

```
Factorio Achievement Enabler (version.dll)
exe: ...\Factorio\bin\x64\factorio.exe

  patched 1 location(s): 2.1.25 1: achievement grant #1
  patched 1 location(s): 2.1.25 2: achievement grant #2
  patched 1 location(s): 2.1.25 3: achievement grant #3
  patched 1 location(s): 2.1.25 4: AchievementGUI modded banner
  patched 1 location(s): 2.1.25 5: achievements.dat choice
  patched 1 location(s): 2.1.25 6: achievementsAreModded flag
  (generic v1.0.17 patterns skipped: build-specific set is complete)

Summary: 6 pattern group(s) applied.
Done.
```

If it says `No pattern matched`, the game version has changed again and new
patterns are needed — please open an [issue](/../../issues/new) and attach that
log.

## What is actually patched (2.1.25)

| # | Purpose |
|---|---|
| 1-3 | the three achievement-granting paths: ignore the "this mod affects achievements" refusal |
| 4 | the achievement window banner "unofficial mods are enabled" — it re-runs the mod test inline instead of reading the modded flag |
| 5 | always use `achievements.dat`, never `achievements-modded.dat` |
| 6 | never set the internal "achievements are modded" flag |

Notes on the layout: `0x3067C0` is the shared `isVanilla()` helper; the mod test
`[mod+0x3E] && [mod+0x40] && ![mod+0x41]` is inlined at several call sites, so
each one needs its own signature.

## Notes

This won't enable achievements on saves where cheats or console commands have been
used, it only covers mods. Patches just pulled from IDA.

Map-settings restrictions (no enemies, peaceful mode, expansion, evolution,
pollution, ...) are a separate mechanism. The `Unrestricted Achievements`
(`cheevos_base`) mod flips `allowed_without_fight` for every achievement and
covers that part.

**Please do not submit any crash reports to the Factorio team with this active.
If you think you have found a base-game crash, verify with this patch removed
before submitting a possibly invalid bugreport.**

## Building

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Output: `build/main_dll/Release/version.dll`. The `DetourXS` submodule ships
`LDE64x64.lib` and refers to it as `DetourXS/LDE64x64.lib`, so
`main_dll/src` is added to the linker search path in `main_dll/CMakeLists.txt`.

# GNU/Linux
The method used by this project (byte patch via version.dll) is Windows specific. Builds will not work on GNU/Linux unless cross-compiled and will not apply to Factorio's native GNU/Linux port.

There is a Linux version by a different maintainer [here](https://github.com/UnlegitSenpaii/FAE_Linux)

# License

Released under the MIT license - http://opensource.org/licenses/MIT

Template thanks to [blaquee/dll-hijack](/../../../../../blaquee/dll-hijack)