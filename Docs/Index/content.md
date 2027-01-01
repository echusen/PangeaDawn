# Content and gameplay tag index

Part of `Docs/Index/INDEX.md`. Asset names only; no `.uasset` was opened in the Editor.
Object path form: `Content/_Game/X.uasset` is `/Game/_Game/X`.

## 1. Content folders

| Folder | Assets | Owner |
|---|---|---|
| `Content/FullSample` | 4,939 | Vendor sample, read only |
| `Content/Environment` | 601 | Not verified (looks like art or sample packs) |
| `Content/Entities` | 260 | Not verified |
| `Content/Characters` | 258 | Not verified |
| `Content/_Game` | 315 | Project; every finished asset |
| `Content/Yarin` | 10 | Inbox for new assets, see section 3 |
| `Content/Animation`, `MSPresets`, `Landscape_Master`, `Audio`, `Input`, `GASP`, `Blueprints` | 45, 43, 33, 17, 9, 7, 1 | Not verified |
| `Content/Maps` | 19 | Project maps |
| `Content/Variant_Combat`, `Variant_SideScrolling`, `Variant_Platforming`, `ThirdPerson`, `Mannequin`, `LevelPrototyping` | 29, 19, 11, 5, 17, 26 | Engine template samples |

## 2. `Content/_Game/` (all project assets)

Everything the project owns lives here since the move of 2026-12-28. Asset names did not change, only folders. `Content/Yarin` is only the inbox for new assets (section 3).

| Folder | Tag | Assets |
|---|---|---|
| `Core` | | `DA_PangeaTeamConfig` |
| `Core/GameMode`, `Core/GameState` | `#player` | `BP_Pangea_GameMode`, `BP_Pangea_GameState` |
| `Core/BridgeAssets` | `#acf-bridge` | `BP_Bridge_GASGameMode`, `BP_Bridge_GASHUD`, `BP_Bridge_GameState`, `BP_Bridge_GasPlayer`, `BP_Bridge_PlayerController`, `BP_Bridge_SpectatorController` |
| `Core/Components` | `#taming` | `BP_TamingComponent` |
| `Core/Attributes` | `#dino` | `DT_Pangea_CreatureAttributes` (rows Triceratops_Adult, Triceratops_Child, Doro, Korro, Cerato, Taco, Meddylos; every dinosaur needs a row or it keeps 10 stamina and cannot attack), `CT_Pangea_AttributeScaling` (attribute curves of player and dinosaurs; ACF copy with corrected poise), `DT_Pangea_PlayerStartAttributes` (Persuasion 10), `DT_Pangea_SerializableAttributes` (saved for every character; only attributes that all of them have), `GE_Pangea_AttributeDependencies`, `GE_Pangea_StatInit`, `GE_Pangea_InheritedStatTargets`, `GE_Pangea_InheritedStatBonus` (additive; keeps inherited stats when a hatchling becomes an adult), `GE_Pangea_Bonus_LargeTaming`, `GE_Pangea_Bonus_Looting` (+1 on `UPangeaAttributeSet`, given by Taco and Meddylos) |
| `Core/Skills` | `#core`, `#ui` | `DA_Pangea_SkillTree_Survival` (28 skills, 42 links), 26 effects `GE_Pangea_Skill_*`; rules in `stat-modifiers.md` |
| `Core/GameFeatures` | `#mining`, `#senses` | `GF_PangeaMiningSystem`, `GF_PangeaSensesSystem` (feature data; each plugin points at its asset in `Config/Settings.ini`) |
| `Characters/Player` | `#player` | `DA_Pangea_AS_Player`, `GA_Pangea_Player_Command_FollowMe`, `GA_Pangea_Jump`, `Retargeter/` (3) |
| `Characters/Player/Blueprints` | `#player` | `BP_Pangea_Player`, `BP_Pangea_PlayerController`, `BP_Pangea_FullPlayerControllerBase`, `BP_Pangea_UltimatePlayerControllerBase` |
| `Characters/Player/Animations` | `#player`, `#harvesting`, `#taming` | `ABPPangea_GenericRetargeter`; `Work/`: `AM_Pangea_FellTree` (plays `AS_Pangea_ChopLoop`), `AM_Pangea_MineRock` (stone and iron, plays `AS_Pangea_PickaxeSwing`), `ANS_Pangea_HoldMeleeWeapon` (puts the axe in the hand during a chop; the hands stay empty when another weapon is equipped); `Prone/`: `AS_Pangea_Prone_*Loop`; `Wrestle/`: `AS_Pangea_Wrestle_*` (player side of the taming struggle) |
| `Characters/NPC` | `#quest` | `BP_Pangea_NPC` (all SC_Demo villagers; team `Teams.Neutral` so they neither fight nor get hurt; re-binds ACF's dialogue-end handler on every dialogue start, see E2-15), `ABP_Pangea_NPC`, `DA_Pangea_Huscarl`, `_Elder`, `_Druwid`, `_Daughter`, `_DesperateMan`, `_ScaredWoman`, `DA_Pangea_NoAbilities` (empty ability set; without it ACF logs an error per villager) |
| `Characters/Dinosaurs` | `#dino`, `#taming` | `BP_Pangea_DinosaurBase`, `ABP_Pangea_HeadTurn` (turns every creature's head to what it noticed; `#senses`) |
| `Characters/Dinosaurs/Abilities` | `#dino` | `GA_Dinosaur_Attack`, `GA_Dinosaur_Flee`, `GA_Pangea_Charge`, `CS_Pangea_ChargeImpact` |
| `Characters/Dinosaurs/Shared` | `#dino` | `BP_Pangea_AIGroupSpawner` (DoroSpawner, DoroAmbushSpawner, DoroCampSpawner; spawns four `BP_Pangea_Doro` with `CD_Pangea_DoroRaider`), `DA_Pangea_CreatureAIStates`, `AN_Pangea_Footfall` (footstep sound and camera shake, on the mount walk and run clips), `M_Pangea_CreaturePlaceholder` (one colour, for creatures without textures) |
| `Characters/Dinosaurs/Korro` | `#dino` | `BP_Pangea_Korro`, `CD_Korro`, `DA_Pangea_Korro_AS`; `Animations/`: `ABP_Pangea_Korro`, `BS_Korro_WalkRun`, `AM_Pangea_Korro_Bite`, `AM_Pangea_Korro_Hit` |
| `Characters/Dinosaurs/Doro` | `#dino` | `BP_Pangea_Doro`, `CD_Pangea_Doro` (wild: calm, can be tamed; two in SC_Demo, `Doro_Wild_1` and `Doro_Wild_2`), `CD_Pangea_DoroRaider` (quest raids: enemy team, flees when hurt or surprised, cannot be tamed; same species id), `DA_Pangea_Doro_AS`, `DA_Pangea_DoroCB` (combat behaviour), `ABP_Pangea_Doro`, `MI_Pangea_Doro` (one colour, the model has no textures yet), `PHYS_Pangea_Doro` (ragdoll: a `ROOT` body and jointed feet); `Animations/`: `BS_Pangea_Doro_WalkRun`, `AM_Pangea_Doro_*` (Headbutt, Hit, Death), `AS_Pangea_Doro_Headbutt` (copy of the befriending clip with root motion). Model and clips: `Content/Entities/Creatures/Companion/Doro` |
| `Characters/Dinosaurs/Cerato` | `#dino` | `BP_Pangea_Cerato`, `CD_Pangea_Ceratosaurus`, `DA_Pangea_Cerato_AS`, `PHYS_Pangea_Ceratosaurus` (death ragdoll: small feet and a `Root` body); `Animations/`: `ABP_Pangea_Cerato`, `BS_Cerato_IdleWalkRun` |
| `Characters/Dinosaurs/Taco` | `#dino`, `#taming` | `BP_Pangea_Taco`, `CD_Pangea_Taco`, `DA_Pangea_Taco_AS`, `ABP_Pangea_Taco`, `MI_Pangea_Taco`; `Animations/`: `BS_Pangea_Taco_WalkRun`, `AM_Pangea_Taco_*` (Bite, Hit) |
| `Characters/Dinosaurs/Meddylos` | `#dino`, `#taming` | `BP_Pangea_Meddylos`, `CD_Pangea_Meddylos`, `DA_Pangea_Meddylos_AS`, `ABP_Pangea_Meddylos`, `MI_Pangea_Meddylos`, `BP_Pangea_TamingStruggle_Meddylos` (scene of its taming struggle); `Animations/`: `BS_Pangea_Meddylos_WalkRun`, `AM_Pangea_Meddylos_*` (Bite, Hit, Death), `AS_Pangea_Meddylos_*` (creature side of the struggle) |
| `Characters/Dinosaurs/Triceratops` | `#dino`, `#breeding` | `BP_Pangea_Triceratops`, `BP_Pangea_TriceratopsChild`, `CD_Triceratops`, `CD_Triceratops_Child`, `DA_Pangea_Triceratops_AS`; `Animations/`: `ABPPangea_Triceratops`, `BS_Triceratops_WalkRun`, `ABP_Pangea_TriceratopsChild`, `BS_Pangea_TriceratopsChild_WalkRun` (hatchling) |
| `BaseUpgradeSystem` | `#base` | `BUD_Village`, `Blueprints/BP_Village`, `Blueprints/BP_FG_Blacksmith`, `Blueprints/BP_PangeaBaseUpgradeComponent`, `UI/WBP_VillageUpgradeMenu`, `UI/WBP_FacilityUnlockEntry`, `UI/WBP_RequirementEntry` |
| `Settlement` | `#base` | `BP_FG_Pangea_Hearth`, `BP_FG_Pangea_Outskirts` (facility groups), `BP_Pangea_RestPoint` (resting also revives packed companions), `BP_Pangea_Blacksmith`, `DLG_Pangea_Blacksmith` (greeting by `FatherTreatment`, crafting, shop) |
| `BreedingSystem` | `#breeding` | `Pangea_BP_Stable_Base` (meshes `SM_Pangea_StableFence_Post`, `_Rail`, `_GatePost`, sign material `M_Pangea_StableSign`; floating label `UI/WBP_Pangea_StableSign`), `BP_Egg`, `BP_Pangea_WildNest_Triceratops`, `BP_Pangea_NestRaid` (a Ceratosaurus on `Teams.Predators` attacks its `Defenders` when the player comes near), `SM_Pangea_Egg`, `SM_Pangea_Nest` (`MI_Pangea_NestBark`: cycad bark that does not sway), `M_Pangea_Egg` |
| `HuntingSystem` | `#hunting` | `BP_HuntClueActor`, `M_HuntBlood_Decal`, `M_HuntBrokenFoliage_Decal`, `M_HuntTrack_Visual`, `BPC_Pangea_CreatureLog`, `M_Pangea_ScentSmoke`, `T_Pangea_ScentSmoke` |
| `HarvestingSystem` | `#harvesting` | `DA_Pangea_Harvest_*`, `BP_Pangea_Node_*` (`_StoneChunk` is the rubble of a boulder), `BP_Pangea_ResourceSpawner`, `BP_Pangea_BreakableBoulder` with `GC_Pangea_Boulder` (16 Chaos pieces), `M_Pangea_Boulder`, `NS_Pangea_StoneChips` (chips and a dust cloud, `M_Pangea_BoulderDust`), `NS_Pangea_WoodChips` with `M_Pangea_WoodChip` (hit effect of the trees) |
| `MiningSystem` | `#mining` | `DA_Pangea_MiningSite_HybridPrototype`, `BP_Pangea_MiningSite_HybridPrototype`, `BP_Pangea_MiningDiscovery_HybridPrototype`, `BP_Pangea_MiningStockpile_HybridPrototype`, `BP_Pangea_MiningChariot`, `BP_Pangea_MiningRoutineController`, `BP_Pangea_KorroDraft` (uses `CD_Korro`), `BP_MiningSiteChest_Clean`. Still used by the C++ tests: `BP_MiningSite_Test`, `BP_MiningSiteVisual_Test`, `BP_MiningDiscoveryNode_Test`, `DA_MiningSite_Iron_Test`, `DA_MiningSitePresentation_Test`, `BP_Mining<Role>Actor_Test` |
| `MiningSystem/AI` | `#mining` | Per role (Worker, Guard, Courier): `BP_Mining<Role>AIController_Test`, `GI_BD_Mining<Role>_Test`, `SO_Mining<Role>_Test`, `ST_Mining<Role>_Test`, `ST_GI_Mining<Role>_Test` |
| `MiningSystem/Animations` | `#mining` | `ABP_Pangea_MiningLocomotion`, `ABP_Pangea_MiningUnarmedMoveset`, `BS_Pangea_MiningLocomotion`, `AS_Pangea_MinerDeposit`, `AS_Pangea_MinerRetrieve`, `AS_Pangea_MiningStrike` |
| `MiningSystem/UI` | `#mining` | `WBP_MiningSiteMenu_Test`, `WBP_MiningSettlementStockpile_Test` |
| `Items` | `#harvesting`, `#quest`, `#breeding` | Weapons: `BP_Pangea_Axe` (`ACFAxeBP` child on `Moveset.Greatsword`; quest reward and felling tool), `BP_Pangea_IronSword`, `BP_Pangea_HuntingBow`, `BP_Pangea_HuntingBowActor`, `BP_Pangea_Shield`, `BP_Pangea_Item_Arrow` (copies of the ACF samples, made at the blacksmith). Materials: `BP_Pangea_Item_Stone`, `_Branch`, `_Fruit`, `_Timber` (`ACFWoodBP` child; harvesting yield), `_TriceratopsEgg`. Side quests: `_Headstone`, `_Parchment_WoundDressing`, `_Parchment_Fever`, `_Herb`, `_RiverbankWeed`, `_WaterReeds`, `_ColourfulFeathers` |
| `Items/Recipes` | `#base` | `DA_Pangea_Recipe_Axe`, `_Shield`, `_HuntingBow`, `_Arrows`, `_IronSword` |
| `Input` | `#taming`, `#ui` | `IA_Pangea_CompanionCommands` and `IMC_Pangea_Companions` (Left Ctrl, left shoulder; loaded for every player through `DefaultMappingContexts` in `Config/DefaultInput.ini`. Priority 10: ACF's own mapping also claims these keys, and at equal priority it blocks ours), `IA_Pangea_Prone` (Z, in the same context), `IA_Pangea_SkillTree` (K, in the same context; opens `UI.Widget.SkillTree` from `BP_Pangea_UltimatePlayerControllerBase`) |
| `World` | `#world` | `BP_Pangea_RevivalStone` (flag `Pangea.WorldState.ShrineBuilt`), `BP_Pangea_DangerZone` |
| `World/Wind` | `#senses` | `MPC_Pangea_Wind` (wind and gusts, written by `UPangeaSensesSubsystem`), `MF_Pangea_Wind` (bends a mesh downwind), `MF_Pangea_WindFlexByHeight` (for meshes without flex vertex colors), `NS_Pangea_WindLeaves` with `M_Pangea_WindLeaf` (leaves that fly past the camera; user variable `Wind`). Used by the masters `M_MS_Foliage`, `MA_Foliage`, `MM_FoliageANDLeaves`, `MM_Bark`, `MA_Pandanus` |
| `UI` | `#ui` | `DA_PangeaUITheme`, `DA_PangeaWidgetRegistry`, `WBP_Pangea_InGameMenu` (tabs Inventory, Quests, Creatures, Status, Map, Skills), `WBP_Pangea_Quests` (mission log with the filter All, Active, Finished), `WBP_Pangea_CreatureLog`, `WBP_Pangea_CreatureLogEntry`, `WBP_PangeaCreatureLogPage` (opens after a story tame), `WBP_Pangea_HarvestBar`, `WBP_Pangea_MinimalDialogue` (registry `UI.Widget.DialogueWidget`; copy of ACF_MinimalDialogue_WB with wrapped answers and an Accept guard so the answer key cannot skip the NPC reply), `WBP_BreedableEntry`, `WBP_BreedingStablePanel` (tab Creatures: `WBP_Pangea_StableRoster` with a `WBP_Pangea_StableRosterEntry` per creature), `WBP_EggEntry`, `WBP_TamingMinigame` |
| `UI/HUD` | `#ui` | `BP_Pangea_HUD`, `WBP_Pangea_AttributeBars`, `WBP_Pangea_StatBar` and `WBP_Pangea_ExpBar` (project copies of the ACF player bars, used by `Pangea_HUD_WB`), `Pangea_HUD_WB` (tracks the next in-progress quest when the tracked one ends), `WBP_PangeaHUDRoot` (holds the notification cards, the companion list, the command wheel, the stealth rings and `CreatureAbilityBar`), `WBP_Pangea_CreatureAbilitySlot` (one ability of the ridden creature with its key and cooldown; shows only when the creature has the ability) |
| `UI/Pages`, `UI/SkillTree` | `#ui` | `WBP_PangeaBreedingPage`, `WBP_PangeaMiningChestPage`, `WBP_PangeaMiningSitePage`, `WBP_PangeaStockpilePage`, `WBP_PangeaVillagePage` (all five and `WBP_PangeaCreatureLogPage` derive from `UPangeaNavPageWidget`, which makes them usable by keyboard and gamepad); `WBP_Pangea_SkillInfo`, `WBP_Pangea_SkillNode` (one skill icon; project copy of the ACF button, used by the canvas and the tree), `WBP_Pangea_SkillTreeCanvas` (child of the ACF tree; focus goes to the skill under the mouse, else to the first skill), `WBP_Pangea_SkillTrees` (also the Skills tab of the menu), `WBP_Pangea_SkillTreesNavigation` (page of the K key) |
| `UI/MainMenu` | `#ui` | `WBP_PangeaMainMenuPage` (registry `UI.Widget.MainMenu`), `T_Pangea_Logo` (logo from the Steam page of the game, app 3332760), `M_Pangea_MenuGround` |
| `UI/Theme` | `#ui` | Expedition Roman look used by `DA_PangeaUITheme`: fonts `F_Pangea_Title` (Cinzel) and `F_Pangea_Body` (Alegreya Sans) with their `FF_Pangea_*` faces, `T_Pangea_UI_Panel` (navy panel, 9-slice), `T_Pangea_UI_Plate` (button plate, tinted per state). Font licences: `Docs/Licenses/` |
| `UI/Icons`, `UI/Maps` | `#ui` | `T_Pangea_Icon_*` (items, creatures, egg, abilities); `T_Pangea_Map_Demo` (picture for `MapArea_Demo` in SC_Demo) |
| `GameplayTags` | `#gameplay-tags` | `DT_Pangea_GameplayTags` |

### `Content/_Game/Quests/` (`#quest`)

SC_Demo helpers: `TP_Pangea_HuscarlAtElder` (target point, Huscarl's walk destination), `AxeSearchArea_West`/`_East` (`APangeaSearchArea`).

| Folder | Assets |
|---|---|
| root | `DT_Pangea_Quests` (quest registry, row struct `AQSQuestData`), `DA_Pangea_VoicesConfig`, `DA_Pangea_DialogueMediumShot` (speaker camera, set per line in `DLG_Pangea_Elder_CS4`) |
| `Tutorial/` | `AQS_Pangea_Tutorial`, `DLG_Pangea_Huscarl_CS1`, `DLG_Pangea_Huscarl_CS2`, `WDLG_Pangea_Tutorial_Attack`, `_Move`, `_MultiAttack`, `_Roll`, `_Sneak`, `_Sprint`, `_Weapon` |
| `ClearTheArea/` | `AQS_Pangea_ClearTheArea`, `DLG_Pangea_Huscarl_CS3`, `DLG_Pangea_Daughter_N0028`, `DLG_Pangea_ScaredWoman_N0029`, `DLG_Pangea_DesperateMan_N0030` |
| `MeetTheElder/` | `AQS_Pangea_MeetTheElder`, `DLG_Pangea_Elder_CS4`, `DLG_Pangea_Elder_CS5` |
| `BuildPalisade/` | `AQS_Pangea_BuildPalisade`, `DLG_Pangea_Huscarl_N0067`, `DLG_Pangea_Huscarl_N0080`, `WDLG_Pangea_Palisade_NoAxe`, `_Ambush`, `_AxeFound`, `_Dismissed` (placeholder bark), `BP_Pangea_AxePickup` (`ACF_WorldItem_BP` child holding `BP_Pangea_Axe`, shown by an `AxeMesh` skeletal component because the item has no world mesh; target `Location.AxePickup` + compass pin; spawned by FindAxe), `BP_Pangea_FellableTree` (`APangeaHarvestableTree` child, definition `/Game/_Game/HarvestingSystem/DA_Pangea_Harvest_CycadTree`; target `Location.FellableTree`, montage `AM_Pangea_FellTree`), `BP_Pangea_FallenBranches`, `BP_Pangea_Palisade`, `BP_Pangea_DoroFleeComponent` |
| `LearnToTrack/` | `AQS_Pangea_LearnToTrack`, `WDLG_Pangea_Track_Taco`, `WDLG_Pangea_Track_Meddylos`, `_TacoSighted`, `_TacoSpooked`, `_MeddylosSpooked`, `_TameFailed`, `BP_Pangea_TrackTrail` (dung heap and trail), `MI_Pangea_DungPlaceholder`; in SC_Demo the actors `TrackPerimeter_Taco`, `TrackPerimeter_Meddylos`, `TrackTrail_Taco`, `TrackTrail_Taco_2`, `TrackTrail_Meddylos`, `TrackTrail_Meddylos_2`, `HidingBarrel_A`/`_B` and `HidingChest_A`/`_B` (folder `Quests/LearnToTrack`). `PlayerStart_Camp` (folder `Quests`) is the SC_Demo spawn point |
| `TamedCompanion/` | `AQS_Pangea_TacoCompanion`, `AQS_Pangea_MeddylosCompanion` (started by the tame in LearnToTrack), `DLG_Pangea_Elder_CS6` (both), `DLG_Pangea_Elder_CS8` (Taco); in SC_Demo the actor `DoroCampSpawner` (folder `Quests/TamedCompanion`) |
| `SideQuests/` | S5.1 to S5.3. Quests `AQS_Pangea_ScaredWoman`, `_ScaredWomanFeathers`, `_DesperateMan`, `_Headstones`, `_Daughter`, `_HerbalRemedy`, `_WaterReeds` (all started by MeetTheElder objective 2). Dialogues `DLG_Pangea_ScaredWoman_N0081`, `_ScaredWoman_Feathers` (placeholder line), `DLG_Pangea_DesperateMan_N0115`, `_N0124`, `DLG_Pangea_Daughter_N0090`, `_N0103`, `_N0111`; barks `WDLG_Pangea_Remedy_N0100`, `_N0104`, `_N0105`. `BP_Pangea_QuestPickup` (`ACF_WorldItem_BP` child, interact prompt, quest target + compass pin; set `Object Mesh` per instance with `bUseWorldMeshFromFirstItem` off, because ACF only shows an item world mesh that is already loaded). In SC_Demo (folder `Quests/SideQuests`): `FeathersPickup`, `HeadstonePickup_1`..`_3`, `ParchmentPickup_WoundDressing`, `ParchmentPickup_Fever`, `HerbPickup`, `RiverbankWeedPickup`, `WaterReedsPickup` |

SC_Demo actors: `Settlement/` `FG_Hearth`, `FG_Outskirts`, `Pangea Prototype - Mining Discovery` (locked until settlement level 2, `Test.Village.Mine`), `Pangea Prototype - Settlement Stockpile`; `Gathering/` `Gathering_North`, `Gathering_East`, `Gathering_West`, `Gathering_DangerZone_Iron`, `Boulders_NorthWest`, `Boulders_East`; `Creatures/` `Taco_Wild`, `Meddylos_Wild` (at the ends of their quest trails); `Creatures/WildNest/` `WildNest_Triceratops`, `WildTriceratops_Mother`, `WildTriceratops_Father`, `NestRaid_Triceratops`; `World/Revival/` `RevivalStone_East`; `World/DangerZone/` `DangerZone_Miasma_*` ×4, `Miasma_01` to `_10`.

Creature Blueprints must set `PelvisBone` of the ACF ragdoll component to a bone of their rig (`Root_M` for Triceratops, `Root` for Ceratosaurus and Korro, `ROOT` for Doro). The bone must own the root body of the physics asset. With any other bone a ragdolled creature flies up or falls through the ground. They die as a ragdoll (`DeathType`) when they have no death animation (Doro and Meddylos have one), and vanish after 6 seconds (`bAutoDestroyOnDeath`).

Creature attack montages (`AM_Triceratops_Attack`, `AM_Creat_Ceratosaurus_Attack`, `AM_Pangea_Korro_Bite`, `AM_Pangea_Doro_Headbutt`) carry a `MotionWarping` notify named `Target`. Its static warp point holds the reach of the creature **and the rotation of the root bone** (rolled 90 or 180 degrees in these rigs). Without that rotation the creature shakes during the attack.

## 3. `Content/Yarin/` (inbox)

New Editor assets land here (`DefaultContentFolder`). Once an asset is in use, move it to its folder in `Content/_Game`, fix up the redirectors, and update hard-coded paths in `Config/`, the plugin `Config/Settings.ini` files and C++.

| Asset | Why it stays |
|---|---|
| `Animations/Rigs/` (9) | The motion generation tool looks for its rigs in `<default folder>/Animations/Rigs` |
| `ACF_CinematicLibrary_BP` | Vendor Blueprints reach it through a `PackageRedirects` line in `Config/DefaultEngine.ini`. Renaming it in the Editor would touch vendor assets |

GameFeature plugin content: each plugin has a `GF_Pangea*System` GameFeatureData asset. Hunting adds `Materials/M_HuntTrack_Visual`. Mining adds `Mining/Test/BP_MiningDiscoveryNode_Test` and `Mining/Maps/L_MiningTest.umap`.

## 4. Maps (`#maps`)

| Map | Use |
|---|---|
| `Content/Maps/SC_Demo.umap` | Main demo map: tutorial quest, Huscarl, Korro transport prototype area |
| `Content/Maps/SC_MenuMap.umap` | Main menu. The packaged game starts here, and Pause > Return to Menu opens it. `MenuCamera` (folder `Cameras`) fixes the view; without it ACF uses a free camera that mouse movement turns away. Shows `WBP_PangeaMainMenuPage` next to an idling Korro |
| `Content/Maps/SC_PrimBur.umap` | Purpose not verified |
| `Content/Maps/L_EngineOpen.umap` | Light default map for fast Editor start (commit `1f2bb80b`) |
| `Plugins/GameFeatures/GF_PangeaMiningSystem/Content/Mining/Maps/L_MiningTest.umap` | Mining test map |
| `Content/FullSample/**` (7 maps) | Vendor: `FullMap`, `L_UltOpenWorld`, `L_Gameplay`, `L_Routine`, `L_Landscape`, `L_SharedGameplay`, `MenuMap` |
| `Content/Variant_*/Lvl_*`, `Content/ThirdPerson/Lvl_ThirdPerson` | Engine template samples |

## 5. Asset name prefixes

| Prefix | Holds |
|---|---|
| `BP_Pangea_` | Project Blueprints (actors, controllers, NPCs) |
| `WBP_Pangea_`, `WBP_Pangea` | Widgets (two spellings in use) |
| `DA_Pangea_`, `DA_Pangea` | Data assets: characters, species, taming, attribute sets, UI |
| `AQS_Pangea_` | ACF quest graphs |
| `DLG_Pangea_<Speaker>_<CSn or N00nn>` | ACF dialogues; suffix is the cutscene or the Miro board code |
| `WDLG_Pangea_` | World dialogues (tutorial prompts) |
| `DT_Pangea_` | Data tables |
| `GA_`, `GE_`, `AS_` | Gameplay abilities, gameplay effects, mining animation assets (`AS_Pangea_Miner*`) |
| `ABP_`, `ABPPangea_`, `BS_` | Animation Blueprints (two spellings), blend spaces |
| `CD_`, `BUD_` | Creature definition, base upgrade definition |
| `GI_BD_`, `SO_`, `ST_`, `ST_GI_` | Mining test scaffolding: gameplay interaction behaviour, smart objects, StateTrees |
| `GF_` | GameFeatureData |

Rule for new assets (root `AGENTS.md`): `Pangea` after the type prefix, created under `/Game/Yarin`, moved to its `/Game/_Game` folder once in use.

## 6. Gameplay tags (`#gameplay-tags`)

Sources, as registered in `Config/DefaultGameplayTags.ini`:
- Project table: `/Game/_Game/GameplayTags/DT_Pangea_GameplayTags`
- Project ini entries: `Config/DefaultGameplayTags.ini`
- Vendor tables (18): `/AscentCombatFramework/Configuration/` (`ActionTags`, `ItemTags`, `RPGTagsNew`, `MovesetTags`, `CommandTags`, `ItemSlot`, `MountTypesTag`, `TeamTags`, `NavigationMarkerTags`, `AIStateTags`), `/AscentCombatFramework/UITools/Blueprints/` (`UIActionsTag`, `IconTags`), `/Game/FullSample/GameplayTagTables/` (`RarityTags`, `Animations`, `CharactersTag`, `StatusTags`), `/Game/FullSample/Integrations/ATSIntegrations/` (`SampleQuestTags`, `FSMTags`)
- Native C++ tags: none

### Project table `DT_Pangea_GameplayTags`

Read from the asset's name table on 2026-11-27. Confirm in the Editor before relying on an entry.

| Root | Tags |
|---|---|
| `Quest.Tutorial` | `.Move`, `.Sprint`, `.Roll`, `.Sneak`, `.RetrieveWeapon`, `.EquipWeapon`, `.Attack`, `.MultiAttack`, `.TalkToHuscarl`, `.ReportToHuscarl` |
| `Quest.ClearTheArea` | `.ClearDoros`, `.LocateHuscarl`, `.TalkDaughter`, `.TalkDesperateMan`, `.TalkScaredWoman` |
| `Quest.MeetTheElder` | `.MeetElder`, `.TalkElderAgain` |
| Side quests (added 2026-12-22) | `Quest.ScaredWoman.TalkScaredWoman`, `Quest.ScaredWomanFeathers.CollectFeathers`/`.ReturnFeathers`, `Quest.DesperateMan.TalkDesperateMan`, `Quest.Headstones.FindHeadstones`/`.LocateDesperateMan`, `Quest.Daughter.TalkDaughter`, `Quest.HerbalRemedy.FindParchments`/`.FindHerbs`/`.FindWeed`/`.ReturnDaughter`, `Quest.WaterReeds.FindReeds`/`.ReturnReeds` |
| Tamed companion (added 2026-12-28) | `Quest.TacoCompanion.ReturnElder`/`.ProtectParty`/`.SpeakElder`, `Quest.MeddylosCompanion.ReturnElder`/`.ProtectParty`; `Pangea.WorldState.TacoTamed`, `.MeddylosTamed`, `.TacoEscapes`, `.MeddylosEscapes` |
| `Location` (side quests) | `.Feathers`, `.Headstone`, `.Parchment`, `.Herb`, `.RiverbankWeed`, `.WaterReeds` |
| `Pangea.WorldState` (side quests) | `.Intimidation` (counter), `.ScaredWomanDismissed`, `.ShrineBuilt`, `.DesperateManHasAxe`, `.FatherTreatment` (1 herb, 2/3 other answers), `.DaughterBindings` |
| `Character` | `.Player`, `.Huscarl`, `.Elder`, `.Druwid`, `.Daughter`, `.DesperateMan`, `.ScaredWoman`, `.Doro` |
| `Tame.State` | `.Wild`, `.Hostile`, `.Tamed` |
| `Tame.Role` | `.Mount`, `.Companion` |
| `Tame.Attempt` | `.InProgress`, `.Success`, `.Fail` |
| `Tame.Event` | `.Target` |
| `Actions` | `.Tame`, `.Flee`, `.Player.FollowMe` |
| `SmartObject.Mine` | `.Items`, `.DepositItems`, `.Rest` |
| `Village.Milestone` | `.Blacksmith` |
| `Test.Village` | `.Blacksmith` |
| `Pangea.State` | `.DialogueInputGuard` |
| ACF 4.6 tags (added 2026-12-28; used by ACF or theme assets but not registered here before) | `Actions.LadderClimb.Start`/`.Grab`/`.Loop`/`.Up`/`.Down`/`.End`/`.Exit`, `UIStyle.Button.Tab`, `UIStyle.Button.Spinner.Next`/`.Previous`, `UI.Widget.LoadGame` (load page, registered in `DA_PangeaWidgetRegistry`), `Marker.Basic`, `Ability.Reactive.Dodge`/`.Parry`, `RPG.StatusEffect.Poisioned` (ACF's spelling) |

### Project entries in `Config/DefaultGameplayTags.ini`

| Root | Tags |
|---|---|
| `Pangea.WorldState.Identified` | `.Triceratops`, `.Ceratosaurus`, `.Korro`, `.Doro`, `.Taco`, `.Meddylos` (creature log) |
| `Pangea.WorldState` | `.TrackingProficiency` (tracking skill), `.TrackingDeeds` |
| `AIState` | `.Investigate`, `.Search`, `.Stalk`, `.Flee` (creature senses) |
| `Village.Facility` | `.Hearth`, `.Outskirts` |
| `UI.Widget.Pangea` | `.Breeding`, `.CreatureLog` (`WBP_PangeaCreatureLogPage`), `.MiningChest`, `.MiningSite`, `.Stockpile`, `.Village` (feature pages), `.Taming` (non-pausing overlay) |
| `UI.Layer` | `.PangeaActivity` (non-interactive live minigames) |
| `UI.Widget` | `.Settings` (ACF settings registry key) |
| `UI.Action` | `.AddMarker`, `.Cancel`, `.Confirm`, `.Continue`, `.Next`, `.NextTab`, `.Previous`, `.PreviousTab` |
| `Village.Milestone` | `.Mine`, `.Hearth`, `.Outskirts` |
| `Test.Village` | `.Mine` |
| `Teams` | `.Dinosaurs`, `.Predators` (hostile to heroes, enemies, dinosaurs and companions), `.Companions` (tamed creatures: hostile to enemies and predators only) |
| `Abilities`, `GameplayCue` | `Abilities.ContextualAnim`, `Abilities.MoveTo`, `GameplayCue.ContextualAnim` |
| `Character` | `.AncientStone`, `.Grumpy`, `.Itchy` (sample leftovers) |
| `Conquest` | `.Capital`, `.Egypt`, `.Island`, `.Land`, `.Snow` (sample leftovers) |
| `Foley.Event` | `.Handplant`, `.Jump`, `.Land`, `.Run`, `.RunBackwds`, `.RunStrafe`, `.Scuff`, `.ScuffPivot`, `.ScuffWall`, `.Tumble`, `.Walk`, `.WalkBackwds` |
| `MotionMatching` | `.Default`, `.Idle`, `.Loops`, `.Pivots`, `.Starts`, `.Stops` |

Redirects in the ini: `RPG.Attribute` to `RPG.PrimaryAttributes`, `RPG.Parameters` to `RPG.Attributes`, `RPG.Statistic.{Health,Mana,Stamina}` to `RPG.Statistics.*`, `Conquest.Vikings` to `Conquest.Snow`.
