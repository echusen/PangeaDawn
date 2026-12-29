# Harvesting

The player gathers timber, stone, branches, fruit and iron by hand. A swing counts as one hit; after enough hits the player gets the item.

## Key classes

Paths are relative to `Plugins/GameFeatures/GF_PangeaHarvestingSystem/Source/GF_PangeaHarvestingSystemRuntime/Public/`.

| Class | Header | Job |
|---|---|---|
| `UPangeaHarvestableDefinition` | `DataAssets/PangeaHarvestableDefinition.h` | Tool, swings, yield, effects |
| `APangeaHarvestable` | `Actors/PangeaHarvestable.h` | Base class: counts hits and gives the yield |
| `APangeaHarvestableTree` | `Actors/PangeaHarvestableTree.h` | Falls over; can leave a spot with extra items |
| `APangeaResourceNode` | `Actors/PangeaResourceNode.h` | Node that disappears when it is harvested |
| `APangeaResourceSpawner` | `Actors/PangeaResourceSpawner.h` | Keeps an area filled with nodes |
| `APangeaBreakableBoulder` | `Actors/PangeaBreakableBoulder.h` | Breaks only from a mounted charge |
| `UPangeaHarvesterComponent` | `Components/PangeaHarvesterComponent.h` | On the player: repeats the swing while E is held |
| `UPangeaHarvestBarWidget` | `UI/PangeaHarvestBarWidget.h` | Progress bar |

## Flow

1. The player presses or holds E at a node.
2. If the player does not carry the required tool, `MissingToolMessage` appears.
3. Each swing registers one hit on the server. Progress stays when the player stops.
4. After `SwingsToHarvest` hits the player receives the item and experience.

## Current resources

Read from the assets on 2026-12-24. They are in `/Game/_Game/HarvestingSystem/`.

| Definition | Tool | Swings | Yield | Experience |
|---|---|---|---|---|
| `DA_Pangea_Harvest_CycadTree` | Axe | 3 | 1 timber | 5 |
| `DA_Pangea_Harvest_Stone` | none | 3 | 2 to 3 stone | 5 |
| `DA_Pangea_Harvest_Iron` | none | 4 | 4 to 6 metal | 20 |
| `DA_Pangea_Harvest_Branch` | none | 4 | 2 to 3 branches | 5 |
| `DA_Pangea_Harvest_Fruit` | none | 4 | 1 to 2 fruit | 5 |
| `DA_Pangea_Harvest_StoneChunk` | none | 1 | 1 to 2 stone | 3 |

## Boulders

A boulder needs a charging mount, which today means a Triceratops. It breaks into Chaos pieces and leaves four stone chunks to gather. Chunks that nobody gathers disappear after 300 seconds.

## Add a resource

1. Create a `UPangeaHarvestableDefinition` named `DA_Pangea_Harvest_<Name>` with the item, yield and swings.
2. Create a Blueprint child of `APangeaResourceNode`, set its mesh and the definition.
3. Place it by hand, or add the class to the `NodeClasses` of a `BP_Pangea_ResourceSpawner`. Add a class twice to make it twice as common.

A spawner keeps `NodeCount` nodes (default 5) at least `MinSpacing` apart (400 cm), and replaces a harvested node after `RespawnSeconds` (180).

## Saving and multiplayer

The hit count is replicated. Trees save it, so a felled tree stays down after loading. Spawners have no save code: they fill their area again when the map loads.

## Tests

`Pangea.Harvesting.*`

## Known limits

- Trees do not grow back.
- There is one tool, the axe, and no tool quality.
- There is no pickaxe model, so stone and iron are mined with empty hands.
- Extra items lying at a felled tree are not saved.

The design for regrowth, proficiency and tool quality is in [Harvesting: open work](harvesting-system-plan.md).
