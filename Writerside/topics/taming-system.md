# Taming

The player calms a wild creature with a timing minigame. Some species must first be approached crouched and fed. A tamed creature becomes a mount or a companion.

## Key classes

Paths are relative to `Plugins/GameFeatures/GF_PangeaTamingSystem/Source/PangeaTamingSystem/Public/`.

| Class | Header | Job |
|---|---|---|
| `UPangeaTamingComponent` | `Components/PangeaTamingComponent.h` | State, checks, result; added to creatures by the game feature |
| `UTameSpeciesConfig` | `DataAssets/TameSpeciesConfig.h` | [Settings per species](taming-config.md) |
| `UPangeaTamingFragment` | `Definitions/PangeaTamingFragment.h` | Links a config to a creature definition |
| `UPangeaTamingAbility` | `Abilities/PangeaTamingAbility.h` | Approach ability of the tamer |
| `FPangeaTamingRound` | `Minigame/PangeaTamingRound.h` | Minigame rules, without UI |
| `UTamingWidget` | `UI/TamingWidget.h` | Minigame page; the Blueprint is `WBP_TamingMinigame` |

States and roles (`ETameState`, `ETamedRole`) are in `Source/PangeaCore/Public/Types/TamingTypes.h`.

## Flow

1. The player interacts with a wild creature.
2. The component checks the requirements: tameable, no cooldown from a failed attempt, item in the inventory, stats. Species that need feeding also check that the player is crouched and that the last feeding was long enough ago. A failed check shows its reason as a notification.
3. Species without feeding play the approach ability first. If it is cancelled, nothing else happens. Species with feeding skip this step.
4. The minigame page opens and the AI of the creature pauses.
5. **Success with feedings left:** the item is consumed and the feeding counts. The creature stays wild.
6. **Success on the last feeding, or without feeding:** the item is consumed and the creature is tamed.
7. **Failure:** the player gets a cooldown tag, and the creature flees if the config says so. No item is consumed. Earlier feedings still count.

## Minigame

A marker sweeps across a bar. The player presses the shown key while the marker is in the green zone. Each hit makes the zone smaller (to 85 percent). The round is won after `HitsToCalm` hits. It is lost with more than `MistakesAllowed` misses, or when `TameDuration` runs out.

All species use this minigame. Only the numbers differ.

## When a creature is tamed

The component sets the state and role tags, changes the team to `TamedTeamTag`, grants the configured abilities, applies the configured effects, switches to the AI controller of the role and gives the tamer experience.

There is no choice of role in the game. If the config allows one role, the creature gets it. If it allows both and the caller asks for none, it becomes a mount.

A tamed creature shares the experience of its tamer within 5000 cm. Orders, mounting and levels are described in [Dinosaurs and companions](dinosaur-ai.md).

## Saving and multiplayer

State, role and feeding progress are saved. After loading, the component applies the tamed state again without consuming items or repeating the one-time effects.

The server decides the result. The minigame page opens only for a local player. Taming on a dedicated server has no recorded test.

## Tests

`Pangea.ACF.Taming.*`

## Known limits

- `TameDifficultyCurve` and the `Tame.Attempt.Success` tag exist but nothing reads them.
- A tamed creature that dies cannot be brought back.
