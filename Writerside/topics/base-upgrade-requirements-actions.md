# Requirements and actions

A milestone has a list of requirements that must be met, and a list of actions that run when it completes. Both are objects that you add directly in the `UBaseUpgradeDefinition` asset.

## Requirements

| Class | Met when |
|---|---|
| `UReq_HasItems` | The player holds the items. They are only checked; use the level cost to take items |
| `UReq_QuestCompleted` | The player has completed all listed quests |
| `UReq_PlayerLevel` | The player has reached the level |
| `UReq_FacilityUnlocked` | A facility is on |
| `UReq_MilestoneCompleted` | Another milestone is completed |

## Actions

| Class | Does |
|---|---|
| `UUA_EnableFacility` | Turns a facility on or off. The mode `Toggle` is rejected, because running it twice would undo it |
| `UUA_GrantInventory` | Gives items to the player |
| `UUA_UnlockMiningSite` | Unlocks a [mining](mining-system.md) discovery node. It is part of the mining plugin |

## Write a requirement

Make a child of `UUpgradeRequirement` in C++ or Blueprint:

- `IsRequirementMet` returns the result. In C++, override `IsRequirementMetForContext` when you need the player or the village.
- `GetRequirementDescription` returns the text for the settlement page.
- `GetFailureMessage` (C++ only) returns the text for a failed check.

A requirement must not change anything. It also runs when the page opens.

## Write an action

Make a child of `UUpgradeAction` in C++ or Blueprint. The base class refuses to run, so an action with missing functions fails its check instead of doing half of its work.

| Function | Rule |
|---|---|
| `ValidateConfiguration` | Return false for a wrong setup, such as a missing tag |
| `CanExecuteUpgrade` | Return whether the action can run now. Change nothing |
| `TryExecuteUpgrade` | Do the work and return whether it succeeded |
| `CanReconstructOnLoad` | Return true only if running it again gives the same state. "Turn the forge on" qualifies. "Give 5 stone" does not |
| `GetUnlockedFacilityTag` | Return the tag of the facility it unlocks, for the page |

Put the work in `TryExecuteUpgrade`. `Execute` is an older entry point.

## Headers

Under `Plugins/GameFeatures/GF_PangeaBaseSystem/Source/PangeaBaseUpgradeSystem/`:

- `Public/Objects/UpgradeRequirement.h`, `Public/Objects/UpgradeAction.h`
- `Public/Objects/Requirements/`, except `UReq_PlayerLevel`, which is in `Private/Objects/Requirements/Req_PlayerLevel.h`
- `Public/Actions/`

`UUA_UnlockMiningSite` is in `Plugins/GameFeatures/GF_PangeaMiningSystem/Source/GF_PangeaMiningSystemRuntime/Public/Actions/UA_UnlockMiningSite.h`.

See also [Base upgrades](base-upgrade-system.md).
