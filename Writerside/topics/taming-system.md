# Taming

The player calms a wild creature with a timing minigame, or holds on to it while it struggles. Some species must first be approached crouched and fed. A tamed creature becomes a mount or a companion.

## Key classes

Paths are relative to `Plugins/GameFeatures/GF_PangeaTamingSystem/Source/PangeaTamingSystem/Public/`.

| Class | Header | Job |
|---|---|---|
| `UPangeaTamingComponent` | `Components/PangeaTamingComponent.h` | State, checks, result; added to creatures by the game feature |
| `UPangeaTamingFragment` | `Definitions/PangeaTamingFragment.h` | [Settings per species](taming-config.md), in the creature definition |
| `UPangeaTamingAbility` | `Abilities/PangeaTamingAbility.h` | Approach ability of the tamer |
| `FPangeaTamingRound` | `Minigame/PangeaTamingRound.h` | Minigame rules, without UI |
| `FPangeaStruggleRound` | `Minigame/PangeaStruggleRound.h` | Struggle rules, without UI |
| `APangeaTamingStruggle` | `Actors/PangeaTamingStruggle.h` | Struggle scene: bodies, animations and camera |
| `UTamingWidget` | `UI/TamingWidget.h` | Page of both minigames; the Blueprint is `WBP_TamingMinigame` |

States and roles (`ETameState`, `ETamedRole`) are in `Source/PangeaCore/Public/Types/TamingTypes.h`.

## Flow

1. The player interacts with a wild creature.
2. The component checks the requirements: tameable, not a species that is only raised from an egg (`bOnlyRaised`), no cooldown from a failed attempt, a free place among the companions (see [stable levels](breeding-system.md#places-and-stable-levels)), item in the inventory, stats. Species that need feeding also check that the player is crouched and that the last feeding was long enough ago. A failed check shows its reason as a notification.
3. Species without feeding play the approach ability first. If it is cancelled, nothing else happens. Species with feeding skip this step.
4. The minigame page opens and the AI of the creature pauses.
5. **Success with feedings left:** the item is consumed and the feeding counts. The creature stays wild.
6. **Success on the last feeding, or without feeding:** the item is consumed and the creature is tamed.
7. **Failure:** the player gets a cooldown tag, and the creature flees if the config says so. No item is consumed. Earlier feedings still count.

## Minigame

A marker sweeps across a bar. The player presses the shown key while the marker is in the green zone. Each hit makes the zone smaller (to 85 percent). The round is won after `HitsToCalm` hits. It is lost with more than `MistakesAllowed` misses, or when `TameDuration` runs out.

Species with a `StruggleClass` in their config use the struggle instead. All others use this minigame with their own numbers.

## Struggle

Meddylos uses it. The player crouches next to the creature, has the food, and interacts.

1. **Grab.** The hero lunges and holds the creature. Movement, looking around and actions are locked.
2. **Hold.** The creature pulls in one of four directions and a card shows the key against it: W, A, S, D or the arrow keys, on a gamepad the left stick or the D-pad. Each pull gives a little less time than the one before. The bar shows the grip. A wrong key or no answer costs grip.
3. **Won** after `HitsToCalm` right answers: the hero lets go and feeds the creature. The food is consumed and the creature is tamed.
4. **Lost** with more than `MistakesAllowed` mistakes: the creature throws the hero off and runs away. The food is kept.

The cancel key counts as lost. A hit on either of the two ends the scene at once, and everything is unlocked. When something solid stands between the two, the scene does not start and a message says so.

`APangeaTamingStruggle` only plays the scene. The taming component spawns it and decides about the result. It takes plain animation sequences and plays them in the slot `DefaultSlot`, so both animation Blueprints need that slot. `/Game/_Game/Characters/Dinosaurs/Meddylos/BP_Pangea_TamingStruggle_Meddylos` holds the clips and the distances.

## When a creature is tamed

The component sets the state and role tags, changes the team to `TamedTeamTag`, grants the configured abilities, applies the configured effects, switches to the AI controller of the role and gives the tamer experience.

There is no choice of role in the game. If the config allows one role, the creature gets it. If it allows both and the caller asks for none, it becomes a mount.

A tamed creature shares the experience of its tamer within 5000 cm. Orders, mounting and levels are described in [Dinosaurs and companions](dinosaur-ai.md).

## Saving and multiplayer

State, role and feeding progress are saved. After loading, the component applies the tamed state again without consuming items or repeating the one-time effects.

The server decides the result. The minigame page opens only for a local player. Taming on a dedicated server has no recorded test.

## Tests

`Pangea.ACF.Taming.*`

## Downed companions

A tamed creature does not die for good. At zero health it collapses, lies there for 20 seconds, then disappears. From the start it is "packed": `APDDinosaurBase::IsPacked` is true, `IsAlive` is false, and every system treats it as gone. It loses its workplace and gives no companion bonus. The companion list shows "Down. Rest at the camp".

Falling costs 10 percent of its experience (never a level) and 10 affection.

**On the spot:** while it lies there, the prompt "Revive" uses 3 herbs and it stands up with half its health.

**At the camp:** resting at `BP_Pangea_RestPoint` calls `UPangeaCompanionCommandComponent::RevivePackedCompanions`: every packed creature returns a few metres from the player with full health and follows. `PlaceNear` picks a spot where its body fits and that is not a closed pocket of the navmesh, for example inside a stake trap. The state is saved with the creature. Wild creatures die as before.

ACF leaves the mesh of a creature where its ragdoll fell. `APDDinosaurBase::Pack` puts it back a moment after the ragdoll ends; without that a revived creature stands in the ground.

## Affection

Every tamed creature has an affection from 0 to 100 and starts with 60.

- It rises by 1 per minute near the player and by 5 for petting, at most once per minute. The prompt "Pet" appears on companions.
- It falls by 10 when the creature goes down.
- Below 20 the creature takes no orders, and the companion list shows "Sulking".

Affection is saved with the creature. All numbers for falling and affection are in *Project Settings > Pangea > Companions*.

## Known limits

- A placed creature belongs to its map cell. The companion component keeps the home cells of tamed creatures loaded, so they stay when the player walks far away. Played with 900 m, saving and loading.
- The struggle was tested with simulated keys. A real gamepad was not used.
- `TameDifficultyCurve` and the `Tame.Attempt.Success` tag exist but nothing reads them.
