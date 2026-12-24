# Base upgrades

The settlement has levels. Each level costs items and completes milestones. A milestone checks requirements and runs actions, such as showing a group of buildings or unlocking a mine.

## Key classes

Paths are relative to `Plugins/GameFeatures/GF_PangeaBaseSystem/Source/PangeaBaseUpgradeSystem/Public/`.

| Class | Header | Job |
|---|---|---|
| `AVillageBase` | `Actors/VillageBase.h` | The settlement actor the player interacts with |
| `UPangeaUpgradeSystemComponent` | `Components/UpgradeSystemComponent.h` | Checks, pays and applies upgrades |
| `UPangeaFacilityManagerComponent` | `Components/FacilityManagerComponent.h` | Which facilities are on |
| `AFacilityGroup` | `Actors/FacilityGroup.h` | A group of buildings and characters |
| `UFacilitySlotComponent` | `Components/FacilitySlotComponent.h` | One thing in a group |
| `UBaseUpgradeDefinition` | `DataAssets/BaseUpgradeDefinition.h` | Data asset with all levels |
| `UVillageUpgradeMenuWidget` | `UI/VillageUpgradeMenuWidget.h` | Settlement page, tag `UI.Widget.Pangea.Village` |

## The definition

`UBaseUpgradeDefinition` has a `VillageTag` and four kinds of fragments:

| Fragment | Holds |
|---|---|
| `UBaseProgressionFragment` | The levels. Exactly one is required. Levels count up from 1 without gaps |
| `UBaseFacilityCatalogFragment` | Display names of the facilities |
| `UBasePresentationFragment` | The interaction text |
| `UBaseSaveRulesFragment` | Whether completed milestones run again after loading (default on) |

A level has a perk text, item costs and milestones. Each milestone needs a unique `MilestoneTag` and can have [requirements and actions](base-upgrade-requirements-actions.md).

## Current settlement

`/Game/_Game/BaseUpgradeSystem/BUD_Village`, read on 2026-12-24.

| Level | Cost | Milestones | Result |
|---|---|---|---|
| 1 | 4 stone, 4 branches | `Village.Milestone.Hearth`, `Village.Milestone.Blacksmith` | Hearth for resting, blacksmith |
| 2 | 10 stone, 8 branches | `Village.Milestone.Outskirts`, `Village.Milestone.Mine` | More tents, the [iron mine](mining-system.md) |

## How an upgrade runs

1. The server checks the requirements, then whether every action can run, then the costs. If one check fails, nothing changes.
2. The actions run. The component records a receipt for each one that succeeded.
3. The items are taken. ACF cannot take several items in one safe step, so a failure here is not retried.
4. The milestones and the level are saved as completed.

`TryUpgradeChecked` returns the outcome:

| Result | Meaning |
|---|---|
| `Succeeded` | Done |
| `NotAuthority` | Not called on the server |
| `Busy` | Another upgrade is running |
| `InvalidDefinition` | The data asset has an error |
| `RequirementsNotMet`, `ActionNotReady`, `InsufficientItems` | A check failed; nothing was taken |
| `RecoveryRequired` | An action or the payment failed in the middle. The settlement refuses every further upgrade until a save from before the failure is loaded |

## Facilities

1. Place an `AFacilityGroup` in the level and attach it to the village.
2. Set its `FacilityTag`, for example `Village.Facility.Hearth`.
3. Add a `UFacilitySlotComponent` for each building or character. A slot can stay hidden until the facility is unlocked, and it can snap to the ground.
4. Add a `UUA_EnableFacility` action with the same tag to a milestone.

There must be exactly one loaded group for each tag.

## Saving

The upgrade component and the facility component save the level, the completed milestones, the receipts and the unlocked facilities. After loading, the facilities are built again from this state. One-time rewards are not granted again.

## Tests

`Pangea.ACF.Base.*`. The design and the first test runs are in [Base-upgrade safety](acf-base-upgrade-safety.md).

## Known limits

- The page and the upgrade call work for the local player on the server. There is no routing for remote clients.
- There are only two levels.
- The page shows no settlement statistics.
- The interaction prompt says "Upgrade Village 2".
