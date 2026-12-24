# Harvesting: open work

The core of the harvesting system is built and described in [Harvesting](harvesting-system.md). This page keeps the design for the parts that are not built. The three planned classes and the count key are not in the source yet.

Last checked against the source on 2026-12-24.

## Board rules still to serve

- `n_543736`, `n_767230`: if the Desperate Man's quest is done before the timber step, he has an axe and fewer timber are required. Today the count is always 4, and nothing reads `DesperateManHasAxe`.
- N0080: timber that is delivered feeds construction progress (camp safety, morale).

## Phase 2: depth

| Planned type | Kind | Job |
|---|---|---|
| `UPangeaHarvestSubsystem` | WorldSubsystem | Registry of harvestables and regrowth timers. Delegate `OnResourceHarvested(Instigator, ResourceTag, Item, Count)` |
| `UPangeaHarvestToolFragment` | ACF item fragment | Goes on tool items such as `BP_Pangea_Axe`. Holds tool tag (`Harvest.Tool.Axe`), tier and swing-speed multiplier, so better axes need no new code |

- **Regrowth:** stump, sapling, tree. Each harvestable saves its state and the seconds that remain. World time cannot be saved, because it restarts at 0 after a load.
- **Proficiency:** a world-state counter, `Pangea.WorldState.WoodcuttingProficiency`. It lowers the number of swings and raises the yield.
- **Bushes** that give sticks and resin, on the same base class.

Done when: save in the middle of felling, load, and the progress, the stump and the regrowth timer are restored.

## Phase 3: story and NPC

| Planned type | Kind | Job |
|---|---|---|
| Count key on `UPangeaItemCheckObjective` | Option on an existing objective | Reads the required count from world state when the objective starts |
| `UPangeaRemoveRequiredItemsAction` | AQS action | Removes the same count at the hand-in. The ACF action only takes a fixed count |

1. `Pangea.WorldState.TimberRequired` defaults to 4. Completing Headstones lowers it to 2, but only while Build a Palisade has not reached the timber step. This implements N0128 and `n_543736`.
2. The reward for the Desperate Man's help is the lower count, not timber in hand. He walks to the coppice and chops beside the player with the same harvester component. The trees he fells give no items, so nothing splits between two inventories.
3. Timber above the requirement stays in the player's inventory.
4. Huscarl's N0080 reacts to the timber count, and extra timber feeds the construction.

Done when: doing Headstones first needs 2 timber and the Desperate Man is seen chopping; otherwise 4 are needed.

## Constraints from phase 1

- ACF plays one interact montage for each press. The swing loop therefore lives in `UPangeaHarvesterComponent`, and the hit count on `APangeaHarvestable`. No vendor code changes.
- The swing must not trigger an ACF melee attack.
- ACF calls the save event on a worker thread. A save callback only copies values.
- The game feature depends on `PangeaQuests`, never the other way round.
- `APangeaInspectSpot` stays the bonus drop of a felled tree.
- New reflected types need a rebuild with the Editor closed.

## Open decisions

- Regrowth: timed (default), or a coppice that never comes back.
- Chop input: interact (built), or hitting the tree with the equipped axe.
