# Hunting and tracking

Creatures leave tracks and clues. The player reads them with the hunter senses, follows them, and identifies creatures for the creature log. Story trails for quests use the same system.

## Key classes

Paths are relative to `Plugins/GameFeatures/GF_PangeaHuntingSystem/Source/GF_PangeaHuntingSystemRuntime/Public/`.

| Class | Header | Job |
|---|---|---|
| `UPangeaHunterSenseComponent` | `Components/PangeaHunterSenseComponent.h` | On the player: finds and shows tracks |
| `UPangeaTrackEmitterComponent` | `Components/PangeaTrackEmitterComponent.h` | On creatures: records tracks and clues |
| `UHuntSpeciesConfig` | `DataAssets/HuntSpeciesConfig.h` | Track settings of a species |
| `UPangeaHuntingFragment` | `Definitions/PangeaHuntingFragment.h` | Links a config to a creature definition |
| `APangeaHuntClueActor` | `Actors/PangeaHuntClueActor.h` | Placed clue |
| `APangeaTrackTrail` | `Actors/PangeaTrackTrail.h` | Authored story trail with a dung heap |
| `UPangeaCreatureLogComponent` | `Components/PangeaCreatureLogComponent.h` | Identifies creatures |
| `UPangeaCreatureLogData` | `DataAssets/PangeaCreatureLogData.h` | Entries of the creature log |

## Hunter senses

The player crouches and aims (right mouse button). Nearby tracks and clues appear. Keeping a footprint in focus for 1.25 seconds identifies it.

Only a pool of 48 visuals exists at a time, so a long trail does not show every print at once.

## Tracks and clues

A moving creature records a track point about every 150 cm. By default a creature keeps 32 points, each for 120 seconds, and the player can reveal them within 2500 cm.

| Clue | When |
|---|---|
| Footprint | While moving faster than 50 cm/s |
| Blood | At 55 percent health or less |
| Broken foliage | While sprinting |
| Eaten food, scent, droppings, custom | Placed or authored |

All numbers are in `UHuntSpeciesConfig`. `/Game/_Game/HuntingSystem/DA_HuntSpecies_Default` is the default asset.

## Creature log

To identify a creature, crouch and hold the hunter senses on it for 10 seconds, within 2000 cm. The ring on screen drains when the player looks away. Identifying a species gives 40 experience and sets its world-state flag, `Pangea.WorldState.Identified.<Species>`.

Once a species is identified, watching one of its creatures shows its name, health, strength and endurance. This helps the player choose parents for [breeding](breeding-system.md).

To add a species:

1. Add the flag tag to `Config/DefaultGameplayTags.ini`.
2. Add an entry to `/Game/Yarin/Creatures/DA_Pangea_CreatureLog`.

## Story trails

`APangeaTrackTrail` is an authored path that starts at a dung heap. The player scans the heap with the hunter senses to reveal the path.

| Setting | Default | Meaning |
|---|---|---|
| `ScanDistance` | 1500 cm | Farthest distance for scanning the heap |
| `TrackSpacing` | 150 cm | Distance between footprints |
| `BaseRevealSeconds` | 15 s | Time the path stays visible |
| `RevealSecondsPerProficiency` | 10 s | Extra time for each point of tracking proficiency |
| `SelfSufficientProficiency` | 5 | From here the path shows without the heap |
| `ProficiencyKey` | none | World-state counter for the proficiency |
| `InspectObjective`, `HalfwayObjective` | none | Quest objectives the trail completes |
| `StealthFlag` | none | Set to 1 if the player reaches the halfway point crouched, else 0 |

The Learn to Track quest uses two trails in SC_Demo. See [Quests and world state](quest-system.md).

## Saving and multiplayer

Track points are recorded on the server and replicated. The proficiency and the identified species are world-state values, so they are saved.

## Tests

`Pangea.ACF.Hunting.*`

## Known limits

- The dung heap is a placeholder mesh.
- The story trails end at the halfway point, because the Miro board has no content after it.
- Player stealth is only "crouched". There is no check whether a creature sees the player. See the [opening chapter backlog](opening-chapter-gaps.md).
