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

Sight starts at the head and turns with it: a creature that looks aside sees less in front of its body. Raising or lowering the head does not change the view, so a grazing creature still sees what comes. The head is the first bone with "head" in its name. While a creature is off screen its head does not move, and it looks where its body points.

A creature turns its neck and head to whoever or whatever it has noticed: up to 60 degrees to the side and 30 degrees up or down. Its sight turns along, so it is harder to walk around a creature that already suspects something. It looks straight ahead when the target is behind it, and its attack and hit animations move the head on their own. `ABP_Pangea_HeadTurn` does this for every species whose head and neck bones have "head" and "neck" in their names. The limits and the speed are in **Project Settings > Pangea > Creature Senses > Head**.

Senses that agree add 0.1 each, up to 0.9. Without eyes, touch or pain a creature is never sure enough to attack.

The senses warn each other. A creature that already smelled, heard or lost somebody recognizes them `ExpectedNoticeBonus` (2.5) times faster once they come into view, and skips `ReactionSeconds`. As soon as it sees somebody it stops following their scent and deals with what it sees. Creatures also notice `CreatureNoticeSpeed` (1.5) times faster than people. Both values are in **Project Settings > Pangea > Creature Senses**.

## Scent and wind

Every living character gives off a puff of scent twice a second. The wind carries the puff over the ground. It grows and thins, and is gone after 14 seconds. In the normal breeze of 250 cm/s that makes a plume of about 35 m. A creature smells someone only while one of their puffs touches it, so approach against the wind, with the creature upwind of you. When the wind blows from the player to the creature, or turns that way, the creature notices.

The wind comes from a `WindDirectionalSource` in the level: 0.1 is a light breeze of 150 cm/s, 0.5 and more a strong wind of 750 to 800 cm/s. Without one a breeze turns slowly by itself. `SetWind` fixes it for a quest.

### Seeing the wind

Grass, plants and trees show the same wind. They bend to where it blows, and bend more in a stronger wind. Gusts travel over the grass exactly as fast as the scent does, so a wave that runs from you to a creature takes your scent along.

`UPangeaSensesSubsystem` writes the wind into `MPC_Pangea_Wind` every frame, and `MF_Pangea_Wind` bends the mesh. Both are in `Content/_Game/World/Wind`. The bend fades out before 28 m from the camera for plants and 180 m for trees, because painted grass stops to move at 30 m and alders at 200 m. That limit (`World Position Offset Disable Distance` of the foliage type) saves time on the graphics card. Cycads and pandanus have no such limit yet. In the Editor, without playing, they show a fixed breeze.

Leaves fly past the camera in the same direction and at the speed of the wind (`NS_Pangea_WindLeaves`). A stronger wind brings more of them, and without wind there are none. They only exist near the camera, so they cost about the same everywhere. They also fly under a roof: a level that plays indoors needs an empty `WindLeaves` setting or no wind.

To see it, press F7 while playing and choose **Wind north**, **east**, **south** or **west**. The name is the side the wind blows to. **Level wind** brings back the normal wind.

| Value | Where | Default |
|---|---|---|
| Time plants need to follow a new wind | `FoliageWindSeconds` in **Project Settings > Pangea > Creature Senses** | 3 s |
| Size of the gust pattern, about four gusts | `GustSize`, same page | 8000 cm, a gust every 20 m |
| Degrees of bend in the strongest wind | `Wind Bend` in the material | 50 grass and plants, 10 alder, 8 cycad and pandanus |
| Trembling of the leaves | `Wind Flutter` in the material | 2.5 cm plants, 4 cm alder |
| Effect with the flying leaves | `WindLeaves` in **Project Settings > Pangea > Creature Senses** | `NS_Pangea_WindLeaves` |
| Number of flying leaves | `SpawnRate` in the effect | 30 per second in a breeze, 63 in the strongest wind |

To add a plant, connect `MF_Pangea_Wind` to World Position Offset of its material. `Flex` is 0 at the root and 1 at the tips, from a vertex color. Without such a color use `MF_Pangea_WindFlexByHeight`, with the same height on trunk and leaves.

### Scent and species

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

The player sees the scent as drifting ribbons with the hunter senses once the [tracking skill](hunting-system.md#tracking-skill) is high enough. The awareness sign shows drifting wisps for a creature that only smells the player.

## Awareness sign

The ring over a creature fills with its certainty. The sign inside tells which sense gave the player away. Out of view, the ring sits at the edge of the screen with a pointer.

| Sign | Meaning |
|---|---|
| Eye that opens | It sees the player |
| Sound waves | It hears the player or feels the steps, and does not see them |
| Rising wisps | It only smells the player |
| `?` | It lost the player and searches |
| `!` | It attacks |

Teal means harmless: a calm creature that hears or smells the player, or a timid one about to run.

Sight wins over sound, and sound over scent. A calm creature also shows the sound waves for loud work close to the player, such as chopping or mining.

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

### Looking up

A calm creature stops and looks up when it notices the player by sight or hearing, and when it hears a loud noise. It looks again each time the player has halved the distance, for example at 20 m, 10 m and 5 m. Someone it has not noticed for half a minute counts as new. `GlanceSeconds` (2.5) sets how long; 0 switches it off. It turns at full speed towards something it sees or hears, and at half speed towards a scent.

### Hunting

| Setting | Default | Meaning |
|---|---|---|
| `bHunts` | on | Looks at suspicious signs and searches for enemies it lost |
| `HesitationSeconds` | 0.8 | Looks first, then walks. A quarter of it when it sees the target, and then it runs |
| `LookAroundSeconds` | 4 | Looks around at the place before it gives up |
| `SearchSeconds`, `SearchRadius` | 25, 1500 | How long and how far it searches |

### Stalking

| Setting | Default | Meaning |
|---|---|---|
| `bStalks` | off | Comes closer behind the target's back and stands still while it is watched |
| `AmbushDistance` | 800 | Attacks from here |
| `StaredownSeconds` | 1.5 | Attacks when it is stared at for this long |
| `MaxStalkSeconds` | 20 | Attacks at the latest after this time |

Prey that runs within 1.8 times `AmbushDistance` is attacked at once.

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

A creature that flees turns around at `FleeTurnSpeed` (2) times its turn rate and already runs through the second half of the turn. The value is in the Project Settings under Pangea, Creature Senses.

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

## See the ranges

Tick **Sense ranges** in the [Dev Menu](designer-guide.md) (F7), or type `Pangea.Senses.Ranges 1` in the console. It draws the senses of every wild creature within 80 m of the camera, for the player as they move right now. Crouch, and the green cone gets shorter; run, and the blue circle grows. Thick lines mean that this sense notices somebody.

| Shape | Meaning |
|---|---|
| Green cone | Sharp sight. The dark green parts beside it are the side view |
| Light blue circle | How far it hears your steps now. Nothing while you stand still |
| Dark blue circle | How far it hears a sprint |
| Orange circle | How far it feels running steps through the ground |
| Purple circles | Your scent in the wind. The darker, the fainter. A small one around a creature: it smells somebody |
| White arrow at the player | The wind; as long as the scent drifts in one second |
| Yellow, red, white circle | `TimidDistance`, `AmbushDistance`, `PackRange` |

Walls and cover are not drawn: they shorten hearing and block sight. Darkness makes a creature notice slower, not less far.

**Look lines** (`Pangea.Senses.Look 1`) draws a yellow line from each head to what the creature looks at.

## Light

The sun decides how dark it is. With a day and night actor in the level its sun counts, otherwise the directional light. Keep only one of them lit, or night looks brighter than it is for creatures; in `SC_Demo` the plain light is switched off. Below the horizon everybody is in the dark; behind a tree or rock you are in the shade. To test it, use **Morning**, **Noon**, **Evening**, **Night** and **Always in the shade** in the [Dev Menu](designer-guide.md).

## Tests

`Pangea.Senses.*`

## Known limits

- Beliefs and memories are not saved and not replicated. The server decides; clients see the result, except for the turned heads, which only the server shows.
- Tamed creatures and working dinosaurs have no senses of their own, so they do not turn their heads to anybody.
- People and other enemies that are not creatures keep the simpler [stealth](dinosaur-ai.md) rules.
- Speeds and turn rate are in the `Movement` fragment of the definition. Which attack a creature picks at which distance is in its ACF combat behavior asset, which the `ACFCombatBehaviourFragment` of the definition selects. Animations stay in the creature Blueprint.
- Creatures do not recognize disguises, echoes or radio messages.
