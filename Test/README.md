# Tests

These compile the mod's source against small fakes and run it, without Unreal or the game. You need Bash and `g++` 11 or later, or a recent `clang++`.

```
./run.sh                  # everything
./run.sh tubes preview    # only these
```

| Folder | Covers |
|---|---|
| `Tubes` | `HypertubeJoin` and `HypertubeLine`: cutting tubes and closing gaps. |
| `Preview` | `HypertubeRegulatorHologram` and `HypertubeOtherPreviews`: where the build gun places things. |
| `Rides` | `HypertubeRegulator`: speed rules, power, length, model, and rides through regulators. |

The window, the build menu and multiplayer are not covered. Test those [in the game](InGame.md).

## Setup

On Windows, use WSL, or Git Bash with the "C++ Clang Compiler for Windows" component of Visual Studio:

```
export CXX="/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin/clang++.exe"
```

`Rides` uses the route planner of [Hypertube Stations](https://ficsit.app/mod/HypertubeDestinations), which has its own author and license and isn't included. Put its source next to this repository as `HypertubeDestinations`, or set `STATIONS` to its folder. Otherwise these tests are skipped.

## Fakes

Each `Game.h` replaces the parts of Unreal and the game that the mod uses. `run.sh` generates a header for every game include that just includes `Game.h`, so the mod's source is compiled unchanged.

The fakes only do what we know about the game, so passing tests don't guarantee that the mod works in it. When you find a bug in the game that the tests missed, first fix `Game.h` so that a test fails, then fix the mod.
