# Hunting and tracking

Creatures leave tracks and clues. The player reads them with the hunter senses, follows them, and identifies creatures for the creature log. Story trails for quests use the same system.

## Key classes

Paths are relative to `Plugins/GameFeatures/GF_PangeaHuntingSystem/Source/GF_PangeaHuntingSystemRuntime/Public/`.

| Class | Header | Job |
|---|---|---|
| `UPangeaHunterSenseComponent` | `Components/PangeaHunterSenseComponent.h` | On the player: finds and shows tracks |
| `UPangeaTrackEmitterComponent` | `Components/PangeaTrackEmitterComponent.h` | On creatures: records tracks and clues |
| `UPangeaHuntingFragment` | `Definitions/PangeaHuntingFragment.h` | Track settings of a species, in its creature definition |
| `APangeaHuntClueActor` | `Actors/PangeaHuntClueActor.h` | Placed clue |
| `APangeaTrackTrail` | `Actors/PangeaTrackTrail.h` | Authored story trail with a dung heap |
| `UPangeaCreatureLogComponent` | `Components/PangeaCreatureLogComponent.h` | Identifies creatures |
| `UPangeaTrackingLibrary` | `Skill/PangeaTrackingLibrary.h` | The tracking skill |
| `UPangeaScentVisionComponent` | `Components/PangeaScentVisionComponent.h` | On the player: shows scent as smoke |
| `UPangeaCreatureLogFragment` | `Definitions/PangeaCreatureLogFragment.h` | Log entry of a species, in its creature definition |

## Hunter senses

The player crouches and aims (right mouse button). Nearby tracks and clues appear. Keeping a footprint in focus for 1.25 seconds identifies it.

Only a pool of 48 visuals exists at a time, so a long trail does not show every print at once.

## Tracking skill

The skill goes from 0 to 10 and grows by tracking. Level N needs N x N deeds in total, so 4 deeds give level 2 and 9 give level 3. The Creatures tab of the menu shows it.

| Deed | Worth |
|---|---|
| Identify a kind of clue of one creature, such as its footprints | 1 |
| Scan a dung heap for the first time | 1 |
| Identify a species | 2 |

| Skill | Unlocks |
|---|---|
| 1 and up | Scanned trails stay visible longer |
| 2 | The hunter senses show the player's own scent |
| 3 | They show the scent of animals too; enemies are red |
| 5 | Trails show without their dung heap |

`PracticeTracking` counts deeds and `GetTrackingSkill` reads the skill. Both are Blueprint functions.

## Scent vision

While the hunter senses are on, `UPangeaScentVisionComponent` draws the scent that creatures smell as drifting ribbons, for the nearest 10 characters at most. Where the player's ribbon goes, animals notice. It uses the plumes of the [senses system](creature-senses.md#scent-and-wind), so what the player sees is what the creatures get. Colors, view distance, mesh and material are properties of the component.

## Tracks and clues

A moving creature records a track point about every 150 cm. By default a creature keeps 32 points, each for 120 seconds, and the player can reveal them within 2500 cm.

| Clue | When |
|---|---|
| Footprint | While moving faster than 50 cm/s |
| Blood | At 55 percent health or less |
| Broken foliage | While sprinting |
| Eaten food, scent, droppings, custom | Placed or authored |

All numbers are in the `UPangeaHuntingFragment` of the creature definition. A creature without the fragment uses its defaults.

## Creature log

To identify a creature, crouch and hold the hunter senses on it for 10 seconds, within 2000 cm. The ring on screen drains when the player looks away. Identifying a species gives 40 experience and sets its world-state flag, `Pangea.WorldState.Identified.<Species>`.

Once a species is identified, watching one of its creatures shows its name, health, strength and endurance. This helps the player choose parents for [breeding](breeding-system.md).

To add a species:

1. Add the flag tag to `Config/DefaultGameplayTags.ini`.
2. Add a `UPangeaCreatureLogFragment` with that flag and the texts to the creature definition.
3. Add the definition to `Species` on `BPC_Pangea_CreatureLog`.

## Story trails

`APangeaTrackTrail` is an authored path that starts at a dung heap. The player scans the heap with the hunter senses to reveal the path.

| Setting | Default | Meaning |
|---|---|---|
| `ScanDistance` | 1500 cm | Farthest distance for scanning the heap |
| `TrackSpacing` | 150 cm | Distance between footprints |
| `BaseRevealSeconds` | 15 s | Time the path stays visible |
| `RevealSecondsPerProficiency` | 10 s | Extra time for each point of tracking proficiency |
| `SelfSufficientProficiency` | 5 | From here the path shows without the heap |
| `ProficiencyKey` | `Pangea.WorldState.TrackingProficiency` | World-state counter for the proficiency: the tracking skill |
| `InspectObjective`, `TrailObjective` | none | Quest objectives completed by scanning the heap and by taming the creature |
| `StealthFlag` | none | Set to 1 if the player drops the food crouched, to 0 if they scare the creature |

### The scene at the end of the trail

A trail with a `Creature` plays a short scene while one of its objectives is active.

1. The creature waits at the end of the trail, or hides in a container there (`bCreatureHides`).
2. A crouched player with the `BaitItem` drops it. The creature comes to it and the [taming](taming-system.md) starts.
3. A player who stands too close (`SpookDistance`, 1500 cm) or opens the container while standing scares it away. A failed taming does the same.
4. After an escape the next trail of the story becomes active and the map marker moves there. `EscapesKey` counts the escapes and is saved.
5. After the tame the quest objective completes, the creature is identified and the page `LogPageTag` opens.

| Setting | Default | Meaning |
|---|---|---|
| `BaitDistance` | 700 cm | Distance from the end of the trail to the spot where the food is dropped |
| `PerimeterIndex`, `PerimeterCount` | 0, 1 | Position of this trail in the story, and number of trails. They take turns |
| `PerimeterMarker` | none | Quest target that moves to the active trail |

Placed trails do not take over changed Blueprint defaults. Set the values on each trail in the level too.

The Learn to Track quest uses two trails in SC_Demo. See [Quests and world state](quest-system.md).

## Saving and multiplayer

Track points are recorded on the server and replicated. The proficiency and the identified species are world-state values, so they are saved.

## Tests

`Pangea.ACF.Hunting.*`, `Pangea.Hunting.*`

## Known limits

- The dung heap is a placeholder mesh.
- The scene only checks whether the player is crouched and how close they are. It does not use the [noticing system](dinosaur-ai.md#noticing-the-player).
