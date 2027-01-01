# Taming configuration

The taming rules of a species are in the `UPangeaTamingFragment` of its creature definition. A creature without that fragment cannot be tamed and shows no prompt. Neither does one that is hostile or in a fight.

## Current species

Read from the assets on 2026-12-28.

| Species | Role | Cost | Feedings | Hits | Mistakes | Zone | Marker speed | Time | Flees on failure |
|---|---|---|---|---|---|---|---|---|---|
| Triceratops | Mount | Only raised from an egg | - | - | - | - | - | - | - |
| Taco | Companion | 1 fruit each feeding | 2 | 2 | 3 | 0.32 | 0.7 | 10 s | No |
| Meddylos | Companion | 1 fruit | 1 | 6 | 2 | struggle | struggle | 1.4 s for each pull | Yes, always |
| Korro | Companion | 1 fruit each feeding | 2 | 3 | 2 | 0.30 | 0.7 | 10 s | No |
| Doro | Companion | 1 fruit each feeding | 2 | 3 | 2 | 0.30 | 0.7 | 10 s | No |

**A wild Triceratops cannot be tamed.** The prompt says "Too wild to tame", and trying it tells the player to steal an egg and raise it in the [stable](breeding-system.md). A Triceratops that hatched there is tame when it is grown. Its definition still holds the numbers of the old feeding rounds (3 feedings, 3 hits, zone 0.24); they work again when `bOnlyRaised` is turned off.

The Ceratosaurus cannot be tamed. Neither can the Doros of a quest raid: they use the definition `CD_Pangea_DoroRaider`, which has no taming fragment. Wild Doros use `CD_Pangea_Doro`.

## Settings

| Setting | Default | Meaning |
|---|---|---|
| `bCanBeMount`, `bCanBeCompanion` | on | Allowed roles |
| `TamedMountAIController`, `TamedCompanionAIController` | none | AI controller for each role |
| `bOnlyRaised` | off | On: wild ones cannot be tamed, only raised from an egg. On for the Triceratops |
| `RequiredTamingItem`, `RequiredItemCount` | none, 1 | Item consumed for each success |
| `StatRequirements` | empty | Minimum attribute values of the tamer |
| `FeedingsToTame` | 0 | Successful feedings needed; 0 means one round is enough |
| `FeedingInterval` | 4 s | Wait between feedings |
| `TameExperience` | 100 | Experience for the tamer |
| `TameDuration` | 5 s | Time limit of a round |
| `HitsToCalm`, `MistakesAllowed` | 3, 2 | Win and lose limits |
| `bLargeCreature` | off | On: the tamer's `LargeTaming` bonus forgives more mistakes, see [Stat modifiers](stat-modifiers.md). On for the Triceratops |
| `CalmZoneSize` | 0.28 | Width of the green zone, as a part of the bar |
| `MarkerSpeed` | 0.8 | Speed of the marker |
| `StruggleClass` | none | Scene of the [struggle](taming-system.md#struggle). Replaces the timing bar; keep `FeedingsToTame` at 1 |
| `SecondsPerPull` | 1.4 s | Struggle only: time to answer the first pull |
| `RetryTameCooldown` | 5 s | Wait after a failure |
| `bRunAwayOnFail`, `RunawayActionTag` | on, `Actions.Flee` | Reaction to a failure |
| `TameAbilityTag` | none | Approach ability of the tamer; every species uses `Actions.Tame` |
| `AbilitiesGrantedWhenTamed`, `EffectsOnTameSuccess` | empty | Extras on success |

## Gameplay tags

| Purpose | Tags |
|---|---|
| State | `Tame.State.*` |
| Role | `Tame.Role.Mount`, `Tame.Role.Companion` |
| Attempt | `Tame.Attempt.InProgress`, `Tame.Attempt.Fail` |
| Team when tamed | `Teams.Companions` |
| Team set by `InitializeWild` and `InitializeHostile` | `Teams.Neutral`, `Teams.Enemies` |

The two initialize functions are for Blueprints. No C++ code or project asset calls them today, so a wild creature normally keeps the team of its character profile, for example `Teams.Dinosaurs`.

Keep `TamedTeamTag` on `Teams.Companions`. With `Teams.Heroes`, tamed creatures attack every calm wild creature.

## Add a species

1. Add a `UPangeaTamingFragment` to the creature definition.
2. Allow one role and set its AI controller.
3. Set the item, the feedings and the minigame numbers.
4. Set `TameAbilityTag` to `Actions.Tame`.
5. In Play In Editor, check success, failure, the message for a missing item, and saving and loading.
