# Inheritance

An egg stores one result for the child, rolled once when it is created. It has three parts: stats, traits and appearance. All settings are in `UPangeaBreedingFragment`.

## Stats

Only stats with a rule in `InheritedStatRules` are inherited. For each rule:

1. Take the average of both parents.
2. Move it towards the better parent by `BestParentBias` (default 0.65).
3. With a chance of `MutationChance` (default 0.15), change it by a random amount between `MutationPercentMin` and `MutationPercentMax` (default -5 to +8 percent).
4. Limit it to `MinValue` and `MaxValue`.

Example without mutation: parents with 400 and 500 health, bias 0.65. The average is 450, and the child gets 450 + 0.65 × (500 − 450) = 482.5.

The values reach the child through `InheritedStatsGameplayEffect`. It must be an infinite effect. The Triceratops uses `/Game/_Game/Core/Attributes/GE_Pangea_InheritedStatTargets` and has two rules:

| Stat | Minimum | Maximum |
|---|---|---|
| `RPG.Statistics.Health` | 20 | 1000 |
| `RPG.Statistics.Equilibrium` | 20 | 50 |

A maximum that is too low silently limits every child. Check it when the base stats of a species change.

## Traits

Traits are named numbers, such as a size factor. `UPangeaGeneticStrategy` combines them: the average of both parents, with a random change of up to 5 percent.

To use another rule, make a Blueprint or C++ child of `UPangeaGeneticStrategy`, override `CombineTraits`, and set it as `GeneticStrategyClass` in the fragment. The class in the fragment wins over the one on the stable.

## Appearance

Colours and numbers of the parent materials are blended.

| Setting | Meaning |
|---|---|
| `bInheritParentMaterials` | Turns material inheritance on |
| `InheritanceMaterialSlot` | Mesh material slot to read and write (default 1) |
| `MaterialColorGroups` | Colour parameters that are inherited together |
| `MaterialScalarGroups` | Number parameters that are inherited together |
| `ParentBiasPower` | Shape of the blend between the parents (default 0.8) |
| `VisualMutationChance`, `VisualMutationIntensity` | Chance and strength of a colour mutation (default 0.25 and 0.1) |

Parameters in one group use the same blend, so a pattern keeps its matching colours. `MaterialGeneticGroups` is the older form of these settings. Use the colour and scalar groups for new species.

## Code

- Rules and structs: `Plugins/GameFeatures/GF_PangeaBreedingSystem/Source/PangeaBreedingSystem/Public/Definitions/PangeaBreedingFragment.h`
- Saved and replicated data: `Source/PangeaCore/Public/Types/BreedingTypes.h`
- The roll: `APangeaEggActor`, when the egg is initialised

See also [Breeding](breeding-system.md).
