# Breeding

Two creatures of the same species and different sex can breed in a farm. The result is an egg that incubates and hatches into a child with inherited stats, traits and colours. Eggs can also be stolen from wild nests.

## Key classes

Paths are relative to `Plugins/GameFeatures/GF_PangeaBreedingSystem/Source/PangeaBreedingSystem/Public/`.

| Class | Header | Job |
|---|---|---|
| `UPangeaBreedingFragment` | `Definitions/PangeaBreedingFragment.h` | Breeding settings of a species |
| `UPangeaBreedableComponent` | `Components/PangeaBreedableComponent.h` | Sex, fertility, traits, parents |
| `APangeaBreedingFarmActor` | `Actors/PangeaBreedingFarmActor.h` | Farm with the breeding zone |
| `UPangeaBreedingFarmComponent` | `Components/PangeaBreedingFarmComponent.h` | Checks and starts a pairing |
| `APangeaEggActor` | `Actors/PangeaEggActor.h` | Incubation and hatching |
| `APangeaWildNest` | `Actors/PangeaWildNest.h` | Nest with an egg to steal |
| `UPangeaEggItem` | `Items/PangeaEggItem.h` | Egg in the inventory |
| `UPangeaBreedingFarmWidget` | `UI/PangeaBreedingFarmWidget.h` | Farm page, tag `UI.Widget.Pangea.Breeding` |

## Flow

1. The player opens the farm page and selects a male and a female.
2. `TryBreed` runs on the server. Both creatures must be inside the zone, fertile, of the same species and of different sex.
3. The egg appears. The creature definition and the breeding settings come from the mother.
4. The mother becomes infertile for the cooldown. The father does too when `bAffectsBothParents` is on.
5. The [inheritance](breeding-genetics.md) is rolled once, when the egg is created. Loading a save does not roll it again.
6. After the incubation time the egg hatches into the class of the offspring definition.

The farm does not check whether the creatures are tamed.

## Growing up

A creature whose definition has a `UPangeaGrowthFragment` is a hatchling. `CD_Triceratops_Child` has one.

| Setting | Value | Meaning |
|---|---|---|
| `AdultDefinition` | `CD_Triceratops` | What it becomes |
| `AdultStatsEffect` | `GE_Pangea_InheritedStatBonus` | Adds what the adult inherited beyond the stats of its species. Must be infinite and additive |
| `SecondsToGrowUp` | 600 s | Play time until it is an adult |
| `BirthStatShare` | 0.35 | Share of the inherited stats at birth |
| `SizeWhenGrown` | 2.6 | Size just before it becomes an adult |
| `bTameWhenGrown` | on | It becomes a tame creature and waits where it grew up |

The hatchling grows in steps of two seconds. At the end the adult takes its place, with the same sex, traits, colors and parents, and a message tells the player. `UPangeaBreedableComponent::Grow` speeds it up for tests.

## Wild nests

`APangeaWildNest` holds one egg item. Stealing it gives 60 experience and provokes the creatures of that species within `GuardRadius` (4000 cm). The nest gets a new egg after `RespawnSeconds` (600). The player carries the egg to a farm, which incubates it.

A stolen egg is not linked to the creatures that guard the nest. The egg item holds typical parent stats instead (`WildParentStats`) and varies them by `StatVariation` (10 percent).

`/Game/_Game/BreedingSystem/BP_Pangea_WildNest_Triceratops` is the nest in SC_Demo. `/Game/_Game/BreedingSystem/BP_Pangea_NestRaid` brings a Ceratosaurus to it.

## Set up a species

1. Add a `UPangeaBreedingFragment` to the creature definition.
2. Set the egg actor class and the offspring definition. The Triceratops uses a separate child definition, `CD_Triceratops_Child`.
3. Set the incubation time and the fertility cooldown. Both default to 120 seconds. The Triceratops uses 5 and 10 seconds, which are test values.
4. Add the stat rules and set the inherited stats effect. See [Inheritance](breeding-genetics.md).
5. Place a farm, breed a pair, and check the child after saving and loading.

To fix the sex of a placed Triceratops, give the actor the tag `Pangea.Male` or `Pangea.Female`. `BP_Pangea_Triceratops` reads these tags. Without a tag the sex is random, and both farm animals can be the same sex.

## Saving

Saved: growth, sex, fertility and remaining cooldown, traits, inherited stats and appearance, the ids of both parents, egg state and remaining incubation time, and whether a nest has its egg.

Timers pause while the game is closed. The wait for a new nest egg starts again after loading.

## Tests

`Pangea.ACF.Breeding.*`, `Pangea.Breeding.WildNest.*`. The design and the first test runs are in [Breeding persistence](acf-breeding-persistence.md).

## Known limits

- Only the Triceratops grows up. Feeding does not make it faster.
- Only the Triceratops has a wild nest.
