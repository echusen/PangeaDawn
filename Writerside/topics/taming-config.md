# Taming configuration

`UTameSpeciesConfig` is a data asset with the taming rules of one species.

## Which config a creature uses

The taming component takes the first one it finds:

1. `TameSpeciesConfig` set on the component.
2. The config in the `UPangeaTamingFragment` of the creature definition.
3. The entry for the class, or its nearest parent class, in `OwnerClassConfigMap` on the component.

## Current species

Read from the assets on 2026-12-24.

| Species | Role | Cost | Feedings | Hits | Mistakes | Zone | Marker speed | Time | Flees on failure |
|---|---|---|---|---|---|---|---|---|---|
| Triceratops | Mount | 1 fruit each feeding | 3 | 3 | 2 | 0.24 | 0.9 | 10 s | No |
| Taco | Companion | 1 fruit each feeding | 2 | 2 | 3 | 0.32 | 0.7 | 10 s | No |
| Meddylos | Companion | 1 fruit each feeding | 2 | 3 | 2 | 0.28 | 0.85 | 10 s | No |
| Korro | Companion | 1 fruit each feeding | 2 | 3 | 2 | 0.30 | 0.7 | 10 s | No |
| Ceratosaurus | Mount | 20 arrows, and 100 health as a requirement | none | 5 | 2 | 0.20 | 1.1 | 14 s | Yes |

The Ceratosaurus cost looks like a placeholder. The health is only checked, not taken.

Assets:

- `/Game/Yarin/Creatures/DA_Pangea_Tame_Triceratops`
- `/Game/Yarin/Creatures/Taco/DA_Pangea_Tame_Taco`
- `/Game/Yarin/Creatures/Meddylos/DA_Pangea_Tame_Meddylos`
- `/Game/_Game/Characters/Dinosaurs/Mounts/Korro/DA_Pangea_Tame_Korro`
- `/Game/_Game/Characters/Dinosaurs/Mounts/Cerato/DA_Pangea_Tame_Cerato`
- `/Game/_Game/Characters/Dinosaurs/DA_Pangea_Tame_Config` (generic)

## Settings

| Setting | Default | Meaning |
|---|---|---|
| `bCanBeMount`, `bCanBeCompanion` | on | Allowed roles |
| `TamedMountAIController`, `TamedCompanionAIController` | none | AI controller for each role |
| `RequiredTamingItem`, `RequiredItemCount` | none, 1 | Item consumed for each success |
| `StatRequirements` | empty | Minimum attribute values of the tamer |
| `FeedingsToTame` | 0 | Successful feedings needed; 0 means one round is enough |
| `FeedingInterval` | 4 s | Wait between feedings |
| `TameExperience` | 100 | Experience for the tamer |
| `TameDuration` | 5 s | Time limit of a round |
| `HitsToCalm`, `MistakesAllowed` | 3, 2 | Win and lose limits |
| `CalmZoneSize` | 0.28 | Width of the green zone, as a part of the bar |
| `MarkerSpeed` | 0.8 | Speed of the marker |
| `RetryTameCooldown` | 5 s | Wait after a failure |
| `bRunAwayOnFail`, `RunawayActionTag` | on, `Actions.Flee` | Reaction to a failure |
| `TameAbilityTag` | none | Approach ability of the tamer; the species assets use `Actions.Tame` |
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

1. Create a `UTameSpeciesConfig` named `DA_Pangea_Tame_<Species>` under `/Game/Yarin`.
2. Allow one role and set its AI controller.
3. Set the item, the feedings and the minigame numbers.
4. Set `TameAbilityTag` to `Actions.Tame`.
5. Link the config with one of the three ways above.
6. In Play In Editor, check success, failure, the message for a missing item, and saving and loading.
