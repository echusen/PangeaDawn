# Mining

The player founds a mine at a discovery node and upgrades it. Workers then produce metal, which is stored in a chest and sent to the settlement. A tamed creature can work in the mine and raise the output.

The state is a prototype. Rules, saving and pages work. The bodies and many assets are placeholders, and most assets in `/Game/_Game/MiningSystem/` have a `_Test` suffix.

## Key classes

The runtime classes are in `Plugins/GameFeatures/GF_PangeaMiningSystem/Source/GF_PangeaMiningSystemRuntime/Public/`.

| Class | Header | Job |
|---|---|---|
| `AMiningDiscoveryNodeActor` | `Actors/MiningDiscoveryNodeActor.h` | Place where a mine can be founded |
| `AMiningSiteActor` | `Actors/MiningSiteActor.h` | The mine |
| `UMiningSiteComponent` | `Components/MiningSiteComponent.h` | Level, production, storage, workers |
| `UMiningSiteDefinition` | `DataAssets/MiningSiteDefinition.h` | Data asset with the levels |
| `AMiningSiteChestActor` | `Actors/MiningSiteChestActor.h` | Storage at the mine |
| `AMiningSettlementStockpileActor` | `Actors/MiningSettlementStockpileActor.h` | Storage at the settlement |
| `UPangeaMiningTransportComponent` | `Components/PangeaMiningTransportComponent.h` | Records of goods on the way |
| `UPangeaMiningConvoyComponent` | `Components/PangeaMiningConvoyComponent.h` | Visible convoy near players |
| `UMiningSitePresentationCoordinatorComponent` | `Components/MiningSitePresentationCoordinatorComponent.h` | Spawns and places workers and guards |

The plugin has three more modules: `MiningSystemPresentation` (characters), `MiningSystemUI` (pages) and `MiningSystemEditor` (tests). The pages use the tags `UI.Widget.Pangea.MiningSite`, `UI.Widget.Pangea.MiningChest` and `UI.Widget.Pangea.Stockpile`.

## Flow

1. A settlement milestone unlocks the discovery node. In SC_Demo this happens at settlement level 2.
2. The player founds the mine at the node. It starts at level 0.
3. The player pays for upgrades on the mine page. Each level can add storage, workers, guards and transport.
4. Production fills the storage while the game runs.
5. Shipments move goods from the mine to the settlement stockpile.

## Levels

`/Game/_Game/MiningSystem/DA_Pangea_MiningSite_HybridPrototype`, read on 2026-12-24.

| Level | Cost | Storage | Metal per day | Workers | Guards | Units per shipment | Shipment loss |
|---|---|---|---|---|---|---|---|
| 0 | none | 0 | 0 | 0 | 0 | none | none |
| 1 | 6 branches, 6 stone | 50 | 0 | 0 | 0 | 25 | 25 % |
| 2 | 12 branches, 10 stone | 150 | 50 | 2 | 0 | 50 | 25 % |
| 3 | 12 branches, 40 metal | 250 | 50 | 2 | 1 | 50 | 25 % |
| 4 | 16 branches, 80 metal | 350 | 100 | 2 | 1 | 100 | 25 % |
| 5 | 16 stone, 150 metal | 450 | 100 | 2 | 2 | 100 | 5 % |

A mining day in this asset lasts 300 seconds, and shipments leave every 60 seconds. The class default for a day is 86400 seconds.

## Rules

- Time counts only while the game runs. Nothing is produced offline.
- Parts of a unit are kept until they add up to a whole one.
- Production stops when the storage is full.
- An upgrade first settles the production at the old rate.
- At the end of each day a worker can die, but only if no player was within `WorkerAttendanceRadius` (5000 cm). The chance is 25 percent at level 2 and 10 percent from level 3.
- An empty worker place stays empty until the player pays for a new worker: 5 fruit.
- The player must stand within 600 cm to use the mine.

## A creature in the mine

The mine page lists the tamed creatures within 6000 cm that can work. A working creature does not follow or fight.

| Creature | Bonus |
|---|---|
| Triceratops | +50 % |
| Korro | +40 % |
| Triceratops hatchling, others | +10 % |

Each point of strength adds 1 percent. The total is limited to 100 percent. The values are set in `CreatureBonus` on the mining definition. The assignment is saved.

## Transport

With `bUseHybridTransport` on, a shipment is a record with a phase: outbound, waiting to unload, returning. Near a player a convoy walks the route. Without a player nearby only the time is counted, so goods arrive in both cases.

At levels 4 and 5 a Korro pulls a cart at 450 cm/s. The cart is cosmetic: it has no trailer physics and nobody rides it. The handler walks.

The handler loads at `CourierRouteA` beside the mine and leads. The Korro follows, the cart rolls behind it like a trailer, and each escort keeps a place beside the cart. Members match their pace to their distance, and the handler waits when the Korro falls behind. After unloading the handler leads them round in a half circle; where the navmesh has no room for it they turn on the spot. While the cart swings, the escorts wait on the side of the road where it does not come back: the one on the inner side first walks round the back of the standing cart. When the cart passes them they join it again, one of them by crossing behind it. This is laid out for two escorts; larger groups crowd together at the turn. The distances are under **Project Settings > Pangea > Mining**.

The Korro of a convoy is marked as domestic (`bDomestic`): it ignores its wild senses, so the scent of a player does not lead it away from its work.

Workers, guards and couriers use Smart Objects and ACF routine jobs.

## Texts

Signs, prompts and menus read their texts from **Project Settings > Pangea > Mining > Texts**. The test `Pangea.ACF.Mining.Settings.TextPlaceholders` finds a mistyped placeholder.

The texts can be translated, but the project has no localization target yet. A target for them must gather the plugin `Source` folder and also `Config` with the file filter `*.ini`, because a changed text is stored in `DefaultGame.ini`.

The two debug buttons (`Pangea.Mining.ShowDebugButtons`) and the messages for a mine without data stay in code.

## Set up a mine

1. Create a `UMiningSiteDefinition` and fill the levels.
2. Place a discovery node. Set the definition, the site class, the `FacilityTag` and the settlement stockpile.
3. Turn `bUnlocked` off on the placed node. It is on by default, so the mine would be open from the start. Then add a `UUA_UnlockMiningSite` action with the same tag to a [settlement milestone](base-upgrade-system.md).
4. Check that the navigation mesh connects the mine and the stockpile.
5. Test founding, one upgrade, one shipment, and saving and loading.

## Saving

Saved: level, storage, production remainder, day progress, vacancies, shipments and the working creature. The characters at the mine are not saved. The site spawns them again. ACF saves on a worker thread, so the mine does not count production there; the save holds the state of the last second.

## Tests

`Pangea.ACF.Mining.*`. The design records are [Timing](acf-mining-timing.md), [Smart Object APIs](acf-mining-public-apis.md) and [ACF routines](acf-mining-routines.md).

## Known limits

- Not tested: dedicated server, players who join late, high latency, packaged builds, several mines at once.
- Saves from before 2026-12-23 that contain workers can crash while loading.
- Placeholder bodies and animations.
