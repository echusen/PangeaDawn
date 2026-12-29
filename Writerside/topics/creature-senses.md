# Creature senses

`GF_PangeaSensesSystem` gives wild creatures eyes, ears, a nose and a memory. A creature builds a belief about everyone around it, decides whether to investigate, search, stalk or flee, and hands an enemy it is sure of to ACF. ACF does the fighting.

## Key classes

Paths are relative to `Plugins/GameFeatures/GF_PangeaSensesSystem/Source/PangeaSensesSystem/`.

| Class | Header | Job |
|---|---|---|
| `UPangeaSensesFragment` | `Public/Definitions/PangeaSensesFragment.h` | Settings of a species, in its creature definition |
| `UPangeaSensesComponent` | `Public/Components/PangeaSensesComponent.h` | Beliefs, memory, emotions and decisions of one creature |
| `UPangeaSensesSubsystem` | `Public/Subsystems/PangeaSensesSubsystem.h` | Wind, light, scent, noises, trace budget |
| `UPangeaCreatureStateSelector` | `Public/AI/PangeaCreatureStateSelector.h` | Chooses the ACF AI state |
| `UPangeaInvestigateState`, `UPangeaSearchState`, `UPangeaStalkState`, `UPangeaFleeState` | `Public/AI/PangeaCreatureStates.h` | The four ACF AI states |
| `UPangeaSenseZoneComponent` | `Public/Components/PangeaSenseZoneComponent.h` | Tall grass, caves, waterfalls |
| `UPangeaEvidenceComponent` | `Public/Components/PangeaEvidenceComponent.h` | Bait and other things worth a look |
| `UPangeaNoiseLibrary` | `Source/PangeaCore/Public/Senses/PangeaNoiseLibrary.h` | `MakeNoise` for any feature |

## Senses

| Sense | What counts | Best certainty alone |
|---|---|---|
| Sight | Distance, sharp and side view, five points of the body, light, posture, movement | 1 |
| Hearing | Steps, fights, chopping, charges, `MakeNoise`; walls muffle it | 0.7 |
| Smell | A puff of scent that touches the creature, see [Scent and wind](#scent-and-wind) | 0.45 |
| Vibration | Running, and heavy bodies more | 0.5 |
| Touch | Contact; in a fight, anything within 350 cm | 1 |
| Pain | A hit | 1 |
| Told | The pack, a quest (`Tell`), or an ACF threat from elsewhere | up to 1 |

Senses that agree add 0.1 each, up to 0.9. Without eyes, touch or pain a creature is never sure enough to attack.

## Scent and wind

Every living character gives off a puff of scent twice a second. The wind carries the puff over the ground. It grows and thins, and is gone after 14 seconds. In the normal breeze of 250 cm/s that makes a plume of about 35 m. A creature smells someone only while one of their puffs touches it, so approach against the wind, with the creature upwind of you. When the wind blows from the player to the creature, or turns that way, the creature notices.

The wind comes from a `WindDirectionalSource` in the level: 0.1 is a light breeze of 150 cm/s, 0.5 and more a strong wind of 750 to 800 cm/s. Without one a breeze turns slowly by itself. `SetWind` fixes it for a quest.

| Setting of the species | Default | Meaning |
|---|---|---|
| `Nose` | 1 | How thin a scent the creature still notices. 0 has no nose |
| `ScentReaction` | Follow | What it does about someone it smells but neither sees nor hears |
| `WatchSeconds` | 6 | How long a watching creature stares |
| `CuriousRange` | 1500 | How far from home a peaceful creature follows a scent |
| `OwnScent` | 1 | How strongly it smells itself. A person has 1 |

| `ScentReaction` | Behavior |
|---|---|
| Ignore | Nothing |
| Watch | Turns to where the scent came from and waits for a while |
| Follow | Walks to where the scent came from, then follows the trail on the ground |
| Flee | Runs across the wind, out of the scent |

A calm creature loses interest once it has looked, or once it sees that the person is harmless, so taming stays possible. Being below half health makes a character smell 1.5 times as strongly. Swimming gives off no scent. A sense zone changes it with `SmellScale`.

The player sees the scent as drifting ribbons with the hunter senses once the [tracking skill](hunting-system.md#tracking-skill) is high enough. The awareness sign shows `~` for a creature that only smells the player.

## Beliefs

| State | Meaning | Creature with `bHunts` |
|---|---|---|
| Suspected | Something is there (from 0.2) | Looks, then walks there |
| Detected | Someone is there (from 0.5) | Looks, then runs there |
| Tracked | It knows where the target is (from 0.95) | Stalks or attacks |
| Lost | Contact is broken | Runs to the last place, follows the scent, looks around nearby |
| Remembered | The search is over | Goes home; notices this target sooner next time |

A creature only knows the last place where it sensed the target, not where the target is. Line of sight therefore matters: behind a rock the player is lost after about 1.5 seconds, unless the creature hears or smells them.

It remembers whom it met and who hurt it for `MemorySeconds`. A familiar target is noticed up to 2.25 times as fast.

## Behavior

Everything below is in the `Senses` fragment of the creature definition. A change also works while the game runs in the Editor, so you can tune a creature in play.

### Hunting

| Setting | Default | Meaning |
|---|---|---|
| `bHunts` | on | Looks at suspicious signs and searches for enemies it lost |
| `HesitationSeconds` | 1.2 | Looks first, then walks |
| `LookAroundSeconds` | 4 | Looks around at the place before it gives up |
| `SearchSeconds`, `SearchRadius` | 25, 1500 | How long and how far it searches |

### Stalking

| Setting | Default | Meaning |
|---|---|---|
| `bStalks` | off | Comes closer behind the target's back and stands still while it is watched |
| `AmbushDistance` | 800 | Attacks from here |
| `StaredownSeconds` | 2.5 | Attacks when it is stared at for this long |
| `MaxStalkSeconds` | 20 | Attacks at the latest after this time |

### Fear

A timid creature that sees a person or an enemy within `TimidDistance` stops, stares and gets nervous. The awareness ring fills meanwhile. When it is full, the creature runs. It runs at once from someone who comes running.

| Setting | Default | Meaning |
|---|---|---|
| `bTimid` | off | Switches this on |
| `TimidDistance` | 700 | Nobody farther away makes it nervous |
| `NerveUpright`, `NerveCrouched` | 1.2, 4 | Seconds it bears the sight at that distance; a quarter of it right in front |
| `CalmDownSeconds` | 3 | Calms down when nobody frightens it |
| `KeepAwaySeconds` | 20 | Stays away and looks back after it ran from somebody |
| `bTrustsWhoFedIt` | on | A crouched person who has fed it does not frighten it |
| `FleeBelowHealth` | 0 | Runs from a fight below this share of its health |
| `FleeDistance`, `MaxFleeSeconds` | 2000, 15 | Stops running at this distance, or after this time |

### Pack

| Setting | Default | Meaning |
|---|---|---|
| `PackRange` | 0 | Others of the species within this distance hear about a find; they search and stalk from different sides |
| `PackTrust` | 0.8 | Below `TrackAt` they only come to look; from there on they attack at once |
| `PackReportSeconds` | 3 | Whoever sees the enemy repeats where it is |
| `bAttacksAsGroup` | on | ACF's group alarm: when one of a spawned group attacks, all do. For a pack that relies on its own senses, switch it off |

ACF's home distance always wins. A peaceful creature follows a scent only within `CuriousRange` of its home.

Tamed and ridden creatures use ACF's own perception. While taming pauses the creature, its senses pause too.

### Recipes

| Creature | Settings |
|---|---|
| Skittish prey | `bTimid` on, `bHunts` off, `ScentReaction` Flee |
| Calm giant | `bTimid` and `bHunts` off, `ScentReaction` Watch |
| Lone ambusher | `bHunts` and `bStalks` on, high `Nose`, `PackRange` 0 |
| Pack hunter | `bHunts` on, `PackRange` 2500, `bAttacksAsGroup` on |

## Add senses to a species

1. Add a `Senses` fragment to the creature definition.
2. Set the AI states asset to `/Game/_Game/Characters/Dinosaurs/Shared/DA_Pangea_CreatureAIStates`.
3. Set the ranges and the behavior. Start from a [recipe](#recipes). Data validation reports settings that contradict each other.
4. In Play In Editor, type `Pangea.Senses.Debug 1` in the console. It shows what every wild creature believes, why, and where it thinks its targets are.

## Tests

`Pangea.Senses.*`

## Known limits

- Beliefs and memories are not saved and not replicated. The server decides; clients see the result.
- People and other enemies that are not creatures keep the simpler [stealth](dinosaur-ai.md) rules.
- Speeds and turn rate are in the `Movement` fragment of the definition. Which attack a creature picks at which distance is in its ACF combat behavior asset, which the `ACFCombatBehaviourFragment` of the definition selects. Animations stay in the creature Blueprint.
- Creatures do not recognize disguises, echoes or radio messages.
