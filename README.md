# Hypertube Regulator

A Satisfactory mod that adds a building to boost or slow down players in a hypertube. The tube stays connected, so junctions and route planners like [Hypertube Stations](https://ficsit.app/mod/HypertubeDestinations) can see through it.

## Use

The regulator unlocks with hypertubes in Tier 4. Build it on a hypertube, or directly on an entrance, junction, branch or another regulator. The tube is shortened to make space, and closes again if you dismantle the regulator.

It needs 10 MW. On an entrance, or in a row that starts at one, it is powered through the entrance and needs no power line. Without power it acts like a normal piece of tube, so brakes stop working in a power failure.

Interact with the regulator to choose a mode:

| Mode | Result | Range |
|---|---|---|
| At Least | Boosts slower players to the set speed. | 20 to 600 km/h |
| At Most | Slows faster players to the set speed. | 20 to 600 km/h |
| Exactly | Everyone leaves at the set speed. | 20 to 600 km/h |
| Multiply | Multiplies your speed. Values below 1 slow you down. | 0.1 to 10 |

New regulators multiply your speed by 2. On an entrance, they do this on the way in and slow you to 20 km/h on the way out. If you build the entrance later, regulators you haven't changed switch to this too.

Select "Per Direction" to configure each direction separately. If a pasted configuration is the wrong way around, use "Swap Directions".

## Build

Set up the modding environment from [docs.ficsit.app](https://docs.ficsit.app), then:

1. Copy this folder into the `Mods` folder of the SML project, but not into `Mods/GameFeatures`.
2. Generate the project files and compile the Development Editor target.
3. Package the mod with Alpakit in the editor.

The [tests](Test/README.md) run without Unreal or the game.

Don't rename `AHypertubeRegulator`, its `Settings` property, or the properties in `HypertubeRegulatorSettings.h`. Save games contain these names.

All models, sounds and UI images are loaded from the game by path. If an update moves one, look for `LogHypertubeRegulator` errors in the log.

## For other mods

`GetExitSpeed(EntrySpeed, EnteredThrough)` returns the speed after the regulator in cm/s, taking power into account. `EnteredThrough` is the connection where the player comes in. You can look the function up by name, without a dependency on this mod.

## License

The code is under the [MIT](LICENSE) license. The game assets it uses belong to Coffee Stain Studios and are not included here.
