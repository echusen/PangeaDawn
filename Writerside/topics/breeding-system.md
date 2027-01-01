# Breeding

Two creatures of the same species and different sex can breed in a stable. The result is an egg that incubates and hatches into a child with inherited stats, traits and colours. Eggs can also be stolen from wild nests.

## Key classes

Paths are relative to `Plugins/GameFeatures/GF_PangeaBreedingSystem/Source/PangeaBreedingSystem/Public/`.

| Class | Header | Job |
|---|---|---|
| `UPangeaBreedingFragment` | `Definitions/PangeaBreedingFragment.h` | Breeding settings of a species |
| `UPangeaBreedableComponent` | `Components/PangeaBreedableComponent.h` | Sex, fertility, traits, parents |
| `APangeaBreedingStableActor` | `Actors/PangeaBreedingStableActor.h` | Stable: fence, gate, nest and breeding zone, all fitted to `StableSize` |
| `UPangeaBreedingStableComponent` | `Components/PangeaBreedingStableComponent.h` | Checks and starts a pairing |
| `APangeaEggActor` | `Actors/PangeaEggActor.h` | Incubation and hatching |
| `APangeaWildNest` | `Actors/PangeaWildNest.h` | Nest with an egg to steal |
| `UPangeaEggItem` | `Items/PangeaEggItem.h` | Egg in the inventory |
| `UPangeaBreedingStableWidget` | `UI/PangeaBreedingStableWidget.h` | Stable page, tag `UI.Widget.Pangea.Breeding` |
| `UPangeaStableRosterWidget` | `UI/PangeaStableRosterWidget.h` | *Creatures* tab of the stable page: who travels along, who lives at the stable, the upgrade |

## Flow

1. The player opens the stable page, sends creatures to the stable in the *Creatures* tab, and selects a male and a female in the *Breeding* tab.
2. `TryBreed` runs on the server. Both creatures must live at the stable, stand inside the zone, and be fertile, of the same species and of different sex. The stable needs a free place for the egg.
3. The egg appears. The creature definition and the breeding settings come from the mother.
4. The mother becomes infertile for the cooldown. The father does too when `bAffectsBothParents` is on.
5. The [inheritance](breeding-genetics.md) is rolled once, when the egg is created. Loading a save does not roll it again.
6. After the incubation time the egg hatches into the class of the offspring definition.

Only tame, grown creatures that live at the stable can breed. A companion that only walks through the yard does not count. The page says what is missing, for example a partner of the other sex. Creatures that wait after breeding show "Ready again in" with the time.

## Who lives at the stable

A tamed creature is either with the player or at the stable. The *Creatures* tab shows both lists with a button on each row: *Send to stable* and *Take along*. A row that cannot move says why, for example when the other side is full.

A creature at the stable:

- walks through the yard and picks a new spot now and then (`StrollSeconds`)
- gets no orders, gives no companion bonus, and is not in the list on the HUD
- is safe behind the fence: predators outside ignore it, and it ignores them
- fights an enemy that got into the yard, and outside the yard only what comes within *Stable Guard Distance* (1200 cm)
- comes along when the player rides it, if there is a free place

One that is more than 3000 cm away when it is sent appears in the yard. A closer one walks in through the gate.

### Places and stable levels

Places are limited. Creatures that are down keep their place. At the stable, eggs and hatchlings need one too.

| Level | With the player | At the stable | Cost |
|---|---|---|---|
| 1 | 3 | 4 | none |
| 2 | 4 | 6 | 10 Branch, 10 Stone |
| 3 | 5 | 8 | 6 Timber, 15 Stone |

The numbers are in Project Settings > Pangea > Companions > *Stable Levels*. Add a row for another level.

- With no free companion place, the player cannot tame a creature.
- With no free place at the stable, a carried egg stays in the inventory.
- A save from before this rule can have more creatures than places. Nobody is removed; no new one fits until there is room.

## The stable in the level

`Pangea_BP_Stable_Base` is the breeding area. A fence runs along a closed spline with round corners. **`StableSize` drives everything:** select the stable and use the scale tool, or type a size. The fence, the gate and the breeding zone follow, and every post stands on the ground below it.

| Setting | Meaning |
|---|---|
| `StableSize` | Length and width |
| `CornerRadius` | How round the corners are |
| `PostSpacing`, `RailHeights` | Look of the fence |
| `GatePosition` | Place of the gate along the fence, 0 to 1 |
| `GateWidth`, `GateHeight` | Opening. The Triceratops needs about 400 cm |
| `GateOpenDistance`, `GateSwingSeconds` | When the gate opens (450 cm) and how long it swings (0.9 s) |
| *Rebuild Fence* button | Fits the fence again after the landscape changed |

The player uses the stable at the stand beside the gate (`KeeperSpot`), which moves with the gate. A floating sign there shows what happens in the stable, for example "Egg hatches in 0:44". It appears within `LabelDistance` (2800 cm) and hides while a menu shows the mouse cursor.

### The gate

The gate is shut and opens by itself for:

- the player, on foot or riding
- a tamed creature that walks up to it from outside, or a companion that leaves
- a wild creature that is inside, so that it can leave again

It stays shut for wild creatures outside, for creatures of the stable that walk through the yard, and for a tamed creature in a fight. It never closes on someone who stands in it. The wings are built from the rail mesh and fit any `GateWidth`. They do not touch the navmesh, so creatures can plan their way through the shut gate.

A shut gate alone does not protect anyone, because the bite of a Ceratosaurus reaches through the rails. So the stable also tells its creatures twice a second whether the yard is safe (`APDDinosaurBase::IsSheltered`). While it is, the [senses](creature-senses.md) of wild creatures skip them. An enemy in the yard ends the shelter, and all creatures of the stable attack it.

The fence holds creatures and cuts the navmesh, so they leave through the gate. Large creatures climb steps of 220 cm, so the fence parts allow no step up and do not count as floor. A new fence mesh needs simple collision that was made in the Static Mesh editor. Without it, creatures plan their paths straight through the fence.

## Growing up

A creature whose definition has a `UPangeaGrowthFragment` is a hatchling. `CD_Triceratops_Child` has one.

| Setting | Value | Meaning |
|---|---|---|
| `AdultDefinition` | `CD_Triceratops` | What it becomes |
| `AdultStatsEffect` | `GE_Pangea_InheritedStatBonus` | Adds what the adult inherited beyond the stats of its species. Must be infinite and additive |
| `SecondsToGrowUp` | 600 s | Play time until it is an adult |
| `BirthStatShare` | 0.35 | Share of the inherited stats at birth |
| `SizeWhenGrown` | 2.6 | Size just before it becomes an adult |
| `bTameWhenGrown` | on | It becomes a tame creature that lives at the stable |

The hatchling grows in steps of two seconds. At the end the adult takes its place, with the same sex, traits, colors and parents, and a message tells the player. `UPangeaBreedableComponent::Grow` speeds it up for tests.

## Wild nests

`APangeaWildNest` holds one egg item. Stealing it gives 60 experience and provokes the creatures of that species within `GuardRadius` (4000 cm). The nest gets a new egg after `RespawnSeconds` (600). The player carries the egg to a stable, which incubates it.

A stolen egg is not linked to the creatures that guard the nest. The egg item holds typical parent stats instead (`WildParentStats`) and varies them by `StatVariation` (10 percent).

`/Game/_Game/BreedingSystem/BP_Pangea_WildNest_Triceratops` is the nest in SC_Demo. `/Game/_Game/BreedingSystem/BP_Pangea_NestRaid` brings a Ceratosaurus to it.

## Set up a species

1. Add a `UPangeaBreedingFragment` to the creature definition.
2. Set the egg actor class and the offspring definition. The Triceratops uses a separate child definition, `CD_Triceratops_Child`.
3. Set the incubation time and the fertility cooldown. Both default to 120 seconds. The Triceratops uses 60 and 120 seconds.
4. Add the stat rules and set the inherited stats effect. See [Inheritance](breeding-genetics.md).
5. Place a stable, breed a pair, and check the child after saving and loading.

To fix the sex of a placed Triceratops, give the actor the tag `Pangea.Male` or `Pangea.Female`. `BP_Pangea_Triceratops` reads these tags. Without a tag the sex is random. An egg that is brought to the stable gets the sex that is missing there.

## Saving

Saved: who lives at the stable and the stable level, growth, sex, fertility and remaining cooldown, traits, inherited stats and appearance, the ids of both parents, egg state and remaining incubation time, and whether a nest has its egg.

Timers pause while the game is closed. The wait for a new nest egg starts again after loading.

ACF calls the save event on a worker thread, where reading a timer crashes the game. The egg and the creature therefore save the value of their last update: at most 0.1 seconds old for an egg, 1 second for a cooldown.

## Tests

`Pangea.ACF.Breeding.*`, `Pangea.Breeding.WildNest.*`, `Pangea.Breeding.Stable.*`. The design and the first test runs are in [Breeding persistence](acf-breeding-persistence.md).

## Known limits

- Only the Triceratops grows up. Feeding does not make it faster.
- Only the Triceratops has a wild nest.
- The stable is open from the start. Its levels are its own and not part of the settlement levels.
- An upgrade adds places, but the yard keeps its size.
- All stables share one herd and one level. The game has one stable today.
- Only species with a breeding fragment can breed. A Doro or a Taco can live at the stable, but the *Breeding* tab does not list it.
- The page was not tested with a gamepad.
