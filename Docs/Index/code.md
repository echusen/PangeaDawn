# Code index

Part of `Docs/Index/INDEX.md`. 234 reflected types: `Source/` 114, GameFeature plugins 120.
Format of type rows: `Name` : parent, `Header.h:line`. Purposes come from names and parents; bodies were not read.
No native gameplay tags exist in C++ (`UE_DEFINE_GAMEPLAY_TAG*` has zero hits). Subsystems: `UPangeaSearchAreaSubsystem` and `UPangeaWorldStateSubsystem` (module `PangeaQuests`). No GameInstance class exists in project code.

## 1. Modules and dependencies

Targets: `Source/Pangea_Dawn.Target.cs` (Game), `Source/Pangea_DawnEditor.Target.cs` (Editor). Both list `Pangea_Dawn`, `PangeaBaseUpgradeSystem`, `PangeaCore`; the Editor target also lists `PangeaEditor`; build settings V7, include order `Unreal5_8`.

| Module | Location | Type | Project dependencies | ACF and engine dependencies of note |
|---|---|---|---|---|
| `PangeaCore` | `Source/PangeaCore/` | Runtime | none | GameplayTags, UMG, CommonUI, AscentGASRuntime, AscentUINavigationSystem |
| `PangeaDinosaurAI` | `Source/PangeaDinosaurAI/` | Runtime | PangeaCore | AscentCombatFramework, AscentSaveSystem, AscentCoreInterfaces, AdvancedRPGSystem, AscentGASRuntime, MountSystem, CharacterController, CollisionsManager, InventorySystem, ModularGameplay, AIFramework, ActionsSystem, AscentTargetingSystem, UMG |
| `Pangea_Dawn` | `Source/Pangea_Dawn/` | Runtime (primary) | GF_PangeaMiningSystemRuntime (dynamic) | AscentCombatFramework, ActionsSystem, CraftingSystem, AscentQuestSystem, AscentDialogueSystem, AGSGraphRuntime, AIFramework, CommonUI, StateTree, AdvancedRPGSystem, AscentGASRuntime, InventorySystem, MountSystem |
| `PangeaBaseUpgradeSystem` | `Plugins/GameFeatures/GF_PangeaBaseSystem/Source/` | Runtime | none | InventorySystem, AscentQuestSystem, AscentMapsSystem, AscentSaveSystem, AdvancedRPGSystem, AscentUINavigationSystem, CommonUI |
| `PangeaBreedingSystem` | `Plugins/GameFeatures/GF_PangeaBreedingSystem/Source/` | Runtime | PangeaCore | InventorySystem, StatusEffectSystem, ActionsSystem, AdvancedRPGSystem, AscentUINavigationSystem |
| `GF_PangeaHuntingSystemRuntime` | `Plugins/GameFeatures/GF_PangeaHuntingSystem/Source/` | Runtime | PangeaCore, PangeaDinosaurAI, PangeaQuests | CharacterController, AdvancedRPGSystem, AscentQuestSystem, AscentUITools, GameFeatures |
| `GF_PangeaHarvestingSystemRuntime` | `Plugins/GameFeatures/GF_PangeaHarvestingSystem/Source/` | Runtime | AscentCoreInterfaces, InventorySystem | ActionsSystem, AscentCombatFramework, AscentMapsSystem, AscentQuestSystem, AscentUINavigationSystem, EnhancedInput, Niagara, GeometryCollectionEngine |
| `GF_PangeaMiningSystemRuntime` | `Plugins/GameFeatures/GF_PangeaMiningSystem/Source/` | Runtime | PangeaCore, PangeaBaseUpgradeSystem, PangeaDinosaurAI | AIFramework, AscentSaveSystem, InventorySystem, SmartObjects, GameplayInteractions, StateTree, NavigationSystem |
| `MiningSystemPresentation` | same plugin | Runtime | GF_PangeaMiningSystemRuntime | SmartObjects, StateTree, NavigationSystem |
| `MiningSystemUI` | same plugin | Runtime | GF_PangeaMiningSystemRuntime, PangeaBaseUpgradeSystem, PangeaDinosaurAI | InventorySystem, AscentUITools, CommonUI |
| `MiningSystemEditor` | same plugin | Editor | the three mining modules | UnrealEd, LevelEditor, AIFramework, AscentTeams |
| `PangeaTamingSystem` | `Plugins/GameFeatures/GF_PangeaTamingSystem/Source/` | Runtime | PangeaCore, PangeaDinosaurAI | GameplayAbilities, AscentTeams, InventorySystem, ActionsSystem, AIFramework, AscentGASRuntime, CharacterController, CommonUI, Niagara, NavigationSystem |
| `PangeaSensesSystem` | `Plugins/GameFeatures/GF_PangeaSensesSystem/Source/` | Runtime | AscentCombatFramework, AIFramework, PangeaCore | PangeaDinosaurAI, ActionsSystem, AdvancedRPGSystem, CharacterController, NavigationSystem, Niagara |
| `PangeaQuests` | `Source/PangeaQuests/` | Runtime | PangeaCore | AscentQuestSystem, GameplayTags, InventorySystem (public, `FBaseItem` in a public header) |
| `PangeaEditor` | `Source/PangeaEditor/` | Editor (editor target only) | PangeaCore, PangeaDinosaurAI, PangeaQuests. Never link a GameFeature module: they mount later than this module loads | UnrealEd, AGSGraphEditor, AGSGraphRuntime, AscentCheatManager, AscentCombatFramework, AscentQuestSystem, AscentSaveSystem, MountSystem, NavigationSystem |

Plugin-level dependencies (`.uplugin`): the mining plugin depends on `GF_PangeaBaseSystem`. Every GameFeature plugin depends on `AscentCombatFramework`.
Mining GameFeatureData is overridden to `/Game/_Game/Core/GameFeatures/GF_PangeaMiningSystem` in `Plugins/GameFeatures/GF_PangeaMiningSystem/Config/Settings.ini`.

## 2. Entry points

| Class | Parent | Header |
|---|---|---|
| `APangea_DawnCharacter` | ACharacter | `Source/Pangea_Dawn/Pangea_DawnCharacter.h:21` |
| `APangea_DawnGameMode` | AGameModeBase | `Source/Pangea_Dawn/Pangea_DawnGameMode.h:12` |
| `APangea_DawnPlayerController` | APlayerController | `Source/Pangea_Dawn/Pangea_DawnPlayerController.h:16` |
| `APDDinosaurBase` | AACFCharacter | `Source/PangeaDinosaurAI/Public/Characters/PDDinosaurBase.h:21` |

Blueprint entry points (GameMode, PlayerController, HUD) are in `content.md` section 3.

## 3. `#core`: `Source/PangeaCore/Public/`

- `Definitions/PangeaCreatureDefinition.h:11` `UPangeaCreatureDefinition` : UPrimaryDataAsset. Creature definition; holds fragments and the `Icon` shown on the stable page.
- `Definitions/PangeaDefinitionFragment.h:9` `UPangeaDefinitionFragment` : UObject. Abstract base for every system fragment.
- `Interfaces/PDBreedableInterface.h:8` `UPDBreedableInterface`
- `Interfaces/PDCreatureIdentityInterface.h:7` `UPDCreatureIdentityInterface`
- `Interfaces/PDDefinitionProviderInterface.h:9` `UPDDefinitionProviderInterface`
- `Interfaces/PDTameableInterface.h:11` `UPDTameableInterface` (`OnTameAttemptEnded` reports each finished attempt)
- `Types/BreedingTypes.h`: `ECreatureGender` :9, `ECreatureGenderAssignmentMode` :17, `FGeneticTrait` :24, `FGeneticTraitSet` :36, `FParentSnapshot` :66, `FPangeaInheritedColor` :112, `FPangeaInheritedScalar` :122, `FPangeaInheritedAppearance` :133, `FIncubationConfig` :146, `FFertilityConfig` :155
- `Types/TamingTypes.h`: `ETameState` :7, `ETamedRole` :16, `FTameOutcome` :25

- `Progression/PangeaProgressionLibrary.h:12` `UPangeaProgressionLibrary` : UBlueprintFunctionLibrary. `AwardExperience` and `ShowNotification`, used by every system that rewards a non-combat action; `GetBonus` reads a player bonus.
- `Progression/PangeaStatLibrary.h:31` `UPangeaStatLibrary` : UBlueprintFunctionLibrary, and `EPangeaStat`. Turns attributes into results (taming ease, loot rolls, notice speed, fear, breeding time). Test: `Private/Tests/PangeaStatTests.cpp`.
- `Skills/PangeaSkillTreeComponent.h:16` `UPangeaSkillTreeComponent` : UACFSkillTreeComponent. On the player: one learned neighbour is enough, points per level, skills work after loading.
- `Skills/PangeaSkillTreeLibrary.h:12` `UPangeaSkillTreeLibrary` : UBlueprintFunctionLibrary. `ArrangeByGraph` places the skills on the page like in the graph editor.
- `Settings/PangeaProgressionSettings.h:10` `UPangeaProgressionSettings`, `Settings/PangeaStealthSettings.h:10` `UPangeaStealthSettings` : UDeveloperSettings. Project Settings > Pangea. The same kind of page: `UPangeaCompanionSettings` (PangeaDinosaurAI), `UPangeaTamingSettings`, `UPangeaHuntingSettings`, `UPangeaBreedingSettings`, `UPangeaSensesSettings`, `UPangeaMiningSettings` (`Public/Settings/` of each module).
- `Attributes/PangeaAttributeSet.h:15` `UPangeaAttributeSet` : UACFBaseAttributeSet. Player attributes `Persuasion`, `Taming`, `LargeTaming`, `Looting`, `Tracking`, `Stealth`, `Intimidation`, `Husbandry`, `Running`; rules in `Writerside/topics/stat-modifiers.md`. Test: `Private/Tests/PangeaBonusTests.cpp`.
- `Types/PangeaChargeDamageType.h` `UPangeaChargeDamageType` : UDamageType. Marks the impact of a charging creature; only this smashes a boulder.
- `UI/PangeaNavPageWidget.h` `UPangeaNavPageWidget` : UANSNavPageWidget, abstract. Parent for menu pages without an ACF navigation bar: focus starts in the content, arrow keys and Tab move freely, Backspace, Escape or the gamepad right face button closes the page. Test: `Pangea.ACF.UI.PageKeysInPIE` in `MiningSystemUI/Private/Tests/PangeaUINavigationTests.cpp`.
- `UI/PangeaNotificationListWidget.h` `UPangeaNotificationListWidget` : UUserWidget. HUD notifications as cards that wrap, stack and stay long enough to be read. Test: `Private/Tests/PangeaNotificationTests.cpp`.

Fragment subclasses in other modules: `UPangeaBreedingFragment`, `UPangeaGrowthFragment`, `UPangeaHuntingFragment`, `UPangeaCreatureLogFragment`, `UPangeaMiningFragment`, `UPangeaTamingFragment`, `UPangeaSensesFragment`, `UPangeaMovementFragment`. The ACF part of a creature (team, stats, abilities, mesh) is in the definition itself, which is a `UACFCharacterDataAsset`.

- `Senses/PangeaNoiseLibrary.h` `UPangeaNoiseLibrary` : UBlueprintFunctionLibrary. `MakeNoise` for any feature; the senses system listens.

## 4. `#dino`: `Source/PangeaDinosaurAI/Public/`

- `Characters/PDDinosaurBase.h:21` `APDDinosaurBase` : AACFCharacter. Base for every dinosaur. `Provoke` makes a wild creature fight an offender on `ProvokedTeam`; it calms down 8 s after it loses the target. Keeps the companion order (saved) and the workplace of a tamed creature. `IsSheltered`: safe in the closed yard of the stable.
- `Definitions/PangeaMovementFragment.h` `UPangeaMovementFragment` : UPangeaDefinitionFragment. Speeds, turn rate, acceleration and braking of a species; applied when ACF initializes the creature.
- `Commands/PangeaCompanionOrder.h` `EPangeaCompanionOrder` (Follow, GoThere, Stay, Attack); `Commands/PangeaCompanionCommands.h` `UPangeaCompanionCommand` : UACFBaseCommand and its four children, which carry out the orders through ACF's command manager.
- `Components/PangeaCompanionCommandComponent.h` `UPangeaCompanionCommandComponent` : UActorComponent. On the player controller: list of companions, command wheel, orders, companions joining the player's fights and catching up. `PangeaCompanionCommandComponent.Stable.cpp`: who lives at the stable, places, stable level and upgrade (`FPangeaStableLevel` in `Settings/PangeaCompanionSettings.h`).
- `UI/PangeaCompanionListWidget.h` `UPangeaCompanionListWidget`, `UI/PangeaCommandWheelWidget.h` `UPangeaCommandWheelWidget` : UUserWidget. HUD parts of that component.
- `Abilities/PangeaChargeAbility.h` `UPangeaChargeAbility` : UACFActionAbility. Charge of a ridden creature: knocks enemies aside, smashes boulders, stops at walls.
- `Actors/PangeaDangerZone.h` `APangeaDangerZone` : AActor. Box that damages the player after a grace time, except on a mount of `SafeMounts`.
- `Components/PangeaCharacterInitializerComponent.h`: `EPangeaCharacterProfileSource` :7, `UPangeaCharacterInitializerComponent` :16 : UACFCharacterInitializerComponent
- `Components/PangeaGASStatisticsComponent.h:13` `UPangeaGASStatisticsComponent` : UACFGASStatisticsComponent. A creature gains experience only while tamed; each level raises its primary attributes.
- `Save/PangeaSaveGame.h` `UPangeaSaveGame` : UALSSaveGame. Set as `SaveGameClass` in `Config/DefaultPlugins.ini`. Stores the rider and the mount correctly when the player saves while riding.
- `Components/PangeaStealthComponent.h` `UPangeaStealthComponent` : UActorComponent. On the player controller: how much each enemy is aware of the player. Creatures with senses report through `ReportAwareness`; for other enemies it does the noticing itself.
- `UI/PangeaStealthWidget.h` `UPangeaStealthWidget` : UUserWidget. HUD rings over the enemies that become aware, with a sign for the sense (eye, sound, scent).
- `Components/PangeaProneComponent.h` `UPangeaProneComponent` : UActorComponent. On the player controller: lying down, crawling and getting up.
- Tests: `Source/PangeaDinosaurAI/Private/Tests/` (5 files)

## 5. `#acf-bridge`, `#quest`, `#player`: `Source/Pangea_Dawn/`

Root: `Pangea_DawnCharacter.h`, `Pangea_DawnGameMode.h`, `Pangea_DawnPlayerController.h` (see section 2).

`Public/ACF/`:
- `PangeaACFIntegrationLibrary.h:11` `UPangeaACFIntegrationLibrary` : UBlueprintFunctionLibrary
- `PangeaAdvancedHitAction.h:11` `UPangeaAdvancedHitAction` : UACFActionAbility
- `PangeaCharacterSetupComponent.h:8` `UPangeaCharacterSetupComponent` : UActorComponent
- `PangeaDialogueLibrary.h:17` `UPangeaDialogueLibrary` : UBlueprintFunctionLibrary. `GatherDialogueParticipants` adds every registered speaker of an NPC's dialogues to the `[pawn, NPC]` list ACF_NPC_BP passes, so third-party lines (Huscarl in CS4, Druwid) find a speaker. Called from `BP_Pangea_NPC.PangeaEnsureDialogueParticipants` on `OnDialogueStarted`.
- `PangeaItemsManagerComponent.h:12` `UPangeaItemsManagerComponent` : UACFItemsManagerComponent
- `PangeaMenuInputSubsystem.h:12` `UPangeaMenuInputSubsystem` : ULocalPlayerSubsystem. Gives the controls back after an ACF pop-up, which leaves CommonUI in menu input when it closes.
- `PangeaTutorialObjectives.h`: `EPangeaTutorialMoveState` :12, `UPangeaTutorialObjectiveBase` :25 : UAQSQuestObjective, `UPangeaDistanceTravelledObjective` :73, `UPangeaActionPerformedObjective` :104, `UPangeaWeaponWieldedObjective` :140

Tests: `Source/Pangea_Dawn/Private/Tests/` (3 files).

`Source/PangeaEditor/Public/` (`#quest` `dialogue`, editor only). Module startup loads `AscentEditor` before game features load ACF animation Blueprints:
- `PangeaGraphEditingLibrary.h:22` `UPangeaGraphEditingLibrary` : UBlueprintFunctionLibrary. `AddGraphNode` adds a node; `ConnectGraphNodes` / `DisconnectGraphNodes` rewire ADS dialogue and AQS quest graphs by node GUID (the ADS screenplay importer cannot give each player answer its own reply).
- `Private/DevMenu/`: the Pangea Dev Menu, a Slate tab with cheats and debug views for the running game (F7 in Play, or the Tools menu). `SPangeaDevMenu` is the tab, `FPangeaDevCheats` does the work. Functions of GameFeature plugins are called by name; the table is in `PangeaDevCheats.cpp`. Test: `Private/Tests/PangeaDevMenuTests.cpp` (`Pangea.Editor.DevMenu`).
- `Public/Creator/PangeaCreatorLibrary.h` `UPangeaCreatorLibrary` : UBlueprintFunctionLibrary. Work behind the **Pangea** menu of the level editor: `ReviewNewCreature`, `CreateCreature`, `CreateFromTemplate`, `CheckCreature`, `CheckAllContent`, `ReviewRemoval`, `RemoveContent`, `GetBalance`, `SetBalance`, `Place`, `FindGroundInView`. New assets are saved, the level is not.
- `Public/Creator/PangeaCreatorRequests.h` `UPangeaNewCreature`, `UPangeaNewFromTemplate`, `UPangeaPlacement`, `UPangeaRemoval` : UObject. The answers of the pages; `EPangeaCreatureTemper`, `EPangeaTemplateKind`, `EPangeaPlaceKind`.
- `Private/Creator/`: `PangeaCreatorRules` is the table of all kinds of *New From Template* and *Place In Level*: accepted class, name, Outliner folder, tags to renew, next step. **A new kind is one enum value and one row there.** `FPangeaTemplateBuilder` copies an asset and gives it new tags, node ids and data, and makes breeding sets. `FPangeaCreatureBuilder` makes the assets of a creature, `SPangeaCreatorPanels` holds the pages. `CreateCreature` also writes a row in `DT_Pangea_CreatureAttributes`, the tag `Pangea.WorldState.Identified.<Name>` and the list `Species` of `BPC_Pangea_CreatureLog`. GameFeature classes are reached by name. Test: `Private/Tests/PangeaCreatorTests.cpp` (`Pangea.Editor.Creator`).
- `Private/Creator/`, tools: `FPangeaContentCheck` finds setup mistakes and changes nothing. `FPangeaContentRemover` is the reverse of the builders: it unlinks and saves the shared assets first, because the Editor refuses to delete what a saved file still names. `PangeaBalanceSheet` is the table of the columns in *Creature Balance* (`SPangeaBalanceTable`); **a new column is one row there.** Test: `Private/Tests/PangeaCreatorToolsTests.cpp` (`Pangea.Editor.CreatorTools`).

`Source/PangeaQuests/Public/SearchAreas/` (`#quest`, S3.1 axe search):
- `PangeaSearchArea.h:24` `APangeaSearchArea` : AActor. Sphere the player searches by walking in while a search for its `SearchGroup` (`Pangea.SearchArea.*`) runs; drops its `UAQSQuestTargetComponent` and `QuestMarker` (`UAMSMapMarkerComponent`, compass pin) once searched. Saves its searched state (`IALSSavableInterface`).
- `PangeaSearchAreaSubsystem.h:19` `UPangeaSearchAreaSubsystem` : UWorldSubsystem. Area registry, active search groups, `OnAreaSearched`.
- `PangeaSearchAreaObjective.h:19` `UPangeaSearchAreaObjective` : UAQSQuestObjective. Completes on the first or the last unsearched area of its group; `FoundActorClass` spawns at the find (the axe pickup).
- `PangeaSearchCompletion.h:8` `EPangeaSearchCompletion` (FirstArea, LastArea).

`Source/PangeaQuests/Public/`, other folders (`#quest`):

- `Conditions/PangeaStatCondition.h:15` `UPangeaStatCondition` : UAGSCondition. "Pangea Stat": a dialogue answer or quest node that needs points in a stat.
- `WorldState/`: `UPangeaWorldStateSubsystem` :23 (flags and counters under `Pangea.WorldState`, cleared by New Game), `UPangeaSetWorldStateAction` :30, `UPangeaWorldStateCondition` :36, `UPangeaWorldStateSaveComponent` :16
- `Actions/`: `UPangeaGatedAction` :16 (base, skips on a flag), `UPangeaPlayWorldDialogueAction` :22, `UPangeaShowNotificationAction` :16, `UPangeaGrantPrimaryAttributeAction` :20
- `Creatures/`: `UPangeaCreatureFleeComponent` :27, `UPangeaRepelGroupObjective` :21
- `Gathering/`: `APangeaInspectSpot` :23, `UPangeaItemCheckObjective` :18 : UAQSQuestObjective (polls the player inventory for `ItemsToCheck`; replaces ACF_MultiItemCheckerObjective_BP, whose completion unbinds every `OnItemAdded` listener and stalls other active item objectives)
- `QuestFocus/`: `UPangeaQuestFocusComponent` (on the player controller; keeps the tracked quest on the quest line the player works on, `FollowUpQuests` names the continuation of each quest)
- `Dialogue/`: `UPangeaWorldDialogueLibrary` (`PlayWorldDialogue`: plays a bark on the player controller)
- `Revival/`: `APangeaRevivalStone` (respawn point behind a world-state flag; `FindRevivalTransform`)
- `Private/PangeaQuestsModule.cpp`: stops ACF world dialogues when a level unloads; without it a load during a voice-over crashes
- `Construction/`: `APangeaConstructionSite` :39, `UPangeaStartConstructionAction` :15

### Engine template sample code (do not build on it)

`Source/Pangea_Dawn/Variant_Combat/` (33 types): `ACombatCharacter`, `ACombatGameMode`, `ACombatPlayerController`, `AI/` (`ACombatAIController`, `ACombatEnemy`, `ACombatEnemySpawner`, `CombatStateTreeUtility.h` with 17 StateTree structs, `UEnvQueryContext_Player`), `Animation/` (3 AnimNotifies), `Gameplay/` (`ACombatActivationVolume`, `ACombatCheckpointVolume`, `ACombatDamageableBox`, `ACombatDummy`, `ACombatLavaFloor`), `Interfaces/` (`UCombatActivatable`, `UCombatAttacker`, `UCombatDamageable`), `UI/UCombatLifeBar`.
`Source/Pangea_Dawn/Variant_Platforming/` (4 types): `APlatformingCharacter`, `APlatformingGameMode`, `APlatformingPlayerController`, `UAnimNotify_EndDash`.
`Source/Pangea_Dawn/Variant_SideScrolling/` (14 types): character, game mode, controller, camera manager, `AI/`, `Gameplay/` (jump pad, moving platform, pickup, soft platform), `Interfaces/`, `UI/`.

## 6. `#base`: `Plugins/GameFeatures/GF_PangeaBaseSystem/Source/PangeaBaseUpgradeSystem/Public/` (35 types)

- `Actors/VillageBase.h:15` `AVillageBase` : AActor, IACFInteractableInterface, IALSSavableInterface
- `Actors/FacilityGroup.h:13` `AFacilityGroup` : AActor
- `Components/UpgradeSystemComponent.h:26` `UPangeaUpgradeSystemComponent` : UActorComponent, IPDBaseUpgradeInterface. Runs upgrade attempts.
- `Components/FacilityManagerComponent.h`: `FFacilityEntry` :10, `UPangeaFacilityManagerComponent` :25
- `Components/FacilitySlotComponent.h:12` `UFacilitySlotComponent` : USceneComponent. Its Editor previews are editor-only, so they are not in the packaged game (test `Pangea.ACF.Base.FacilityPreviewsStayOutOfPackagedGames`).
- `DataAssets/BaseUpgradeDefinition.h:10` `UBaseUpgradeDefinition` : UPrimaryDataAsset
- `Definitions/BaseUpgradeFragment.h:9` `UBaseUpgradeFragment` : UObject
- `Definitions/Fragments/`: `UBaseFacilityCatalogFragment` :8, `UBasePresentationFragment` :7, `UBaseProgressionFragment` :8, `UBaseSaveRulesFragment` :7
- `Interfaces/PDBaseUpgradeInterface.h:11` `UPDBaseUpgradeInterface`
- `Objects/UpgradeAction.h:14` `UUpgradeAction` : UObject (base)
- `Objects/UpgradeRequirement.h:13` `UUpgradeRequirement` : UObject (base)
- `Objects/Requirements/`: `UReq_FacilityUnlocked` :13, `FRequiredACFItem` (`Req_HasItems.h:9`), `UReq_HasItems` :24, `UReq_MilestoneCompleted` :13, `UReq_QuestCompleted` :13
- `Private/Objects/Requirements/Req_PlayerLevel.h:12` `UReq_PlayerLevel` (header is under Private)
- `Actions/UA_EnableFacility.h`: `EFacilityEnableMode` :10, `UUA_EnableFacility` :18
- `Actions/UA_GrantInventory.h:14` `UUA_GrantInventory`
- `Types/BaseUpgradeContext.h:12` `FBaseUpgradeContext`
- `Types/BaseUpgradeTypes.h`: `EPangeaUpgradeResult` :11, `FPangeaUpgradeResult` :24, `FPangeaUpgradeItemCost` :36, `FFacilityGroupReference` :46, `FUpgradeMilestoneDefinition` :58, `FUpgradeLevelDefinition` :76
- `Types/FacilityTypes.h:6` `EFacilitySlotType`
- `UI/`: `UFacilityUnlockEntryWidget` :12, `URequirementEntryWidget` :15, `UVillageUpgradeMenuWidget` :27
- Tests: `Private/Tests/` (quest requirement, upgrade safety)

## 7. `#breeding`: `Plugins/GameFeatures/GF_PangeaBreedingSystem/Source/PangeaBreedingSystem/Public/` (22 types)

- `Actors/PangeaBreedingStableActor.h:12` `APangeaBreedingStableActor` : AActor. Fenced stable; fence, gate, nest and zone follow `StableSize` (`RebuildFence`). The gate opens for the player and tamed creatures only (`UpdateGate`)
- `Actors/PangeaWildNest.h:27` `APangeaWildNest` : AActor, IACFInteractableInterface, IALSSavableInterface. Gives one egg item and provokes the parents nearby. Saves whether the egg is there; the respawn wait starts over after loading.
- `Items/PangeaEggItem.h:21` `UPangeaEggItem` : UACFItem. A carried egg; `UPangeaBreedingStableComponent::IncubateCarriedEggs` turns it into an incubating egg.
- `Actors/PangeaEggActor.h`: `EPangeaEggState` :13, `APangeaEggActor` :26 : AACFWorldItem
- `Components/PangeaBreedableComponent.h:25` `UPangeaBreedableComponent` : UActorComponent, IPDBreedableInterface
- `Components/PangeaBreedingStableComponent.h:19` `UPangeaBreedingStableComponent` : UActorComponent, IPangeaStableInterface
- `Definitions/PangeaBreedingFragment.h`: `EPangeaInheritedStatType` :16, `FPangeaInheritedStatRule` :24, `FPangeaInheritedStatValue` :54, `FPangeaInheritedStatProfile` :69, `FMaterialColorGeneticGroup` :83, `FMaterialScalarGeneticGroup` :95, `UPangeaBreedingFragment` :107
- `Definitions/PangeaGrowthFragment.h` `UPangeaGrowthFragment` : UPangeaDefinitionFragment. Marks a hatchling: what it grows into, how long it takes, share of the inherited stats at birth. The growing itself is in `UPangeaBreedableComponent`.
- `Helpers/PangeaBreedingLibrary.h:16` `UPangeaBreedingLibrary` : UBlueprintFunctionLibrary
- `Interfaces/PangeaStableInterface.h:10` `UPangeaStableInterface`
- `Objects/PangeaGeneticStrategy.h:13` `UPangeaGeneticStrategy` : UObject
- `UI/PangeaBreedingStableWidget.h:17` `UPangeaBreedingStableWidget` : UUserWidget. Stable page with the tabs Creatures and Breeding
- `UI/PangeaStableRosterWidget.h` `UPangeaStableRosterWidget`, `UPangeaStableRosterEntryWidget` : UUserWidget. Creatures tab: companions and creatures of the stable, a button to move each one, stable upgrade
- Tests: `Private/Tests/` (compatibility, persistence, hatching)

## 8. `#taming`: `Plugins/GameFeatures/GF_PangeaTamingSystem/Source/PangeaTamingSystem/Public/` (7 types)

- `Abilities/PangeaTamingAbility.h:13` `UPangeaTamingAbility` : UACFActionAbility
- `Components/PangeaTamingComponent.h:22` `UPangeaTamingComponent` : UActorComponent, IPDTameableInterface. Also shares the tamer's experience with the tamed creature and announces its level-ups.
- `Definitions/PangeaTamingFragment.h`: `FTameStatRequirement`, `UPangeaTamingFragment`. All taming rules of a species.
- `Minigame/PangeaTamingRound.h` `FPangeaTamingRound`: rules of one taming round (moving marker, calm zone, hits needed, mistakes allowed)
- `Minigame/PangeaStruggleRound.h` `FPangeaStruggleRound`: rules of one struggle (four directions, right answers needed, mistakes allowed)
- `Actors/PangeaTamingStruggle.h` `APangeaTamingStruggle` : ACameraActor. Scene of a struggle: hero and creature positions, animations, camera shots, food
- `UI/TamingWidget.h:14` `UTamingWidget` : UACFHUDUserWidget. Plays one timing round or one struggle
- Tests: `Private/Tests/` (compatibility)

## 9. `#hunting`: `Plugins/GameFeatures/GF_PangeaHuntingSystem/Source/GF_PangeaHuntingSystemRuntime/Public/` (18 types)

- `Actors/PangeaHuntClueActor.h:16` `APangeaHuntClueActor` : AActor, IACFInteractableInterface
- `Actors/PangeaTrackTrail.h:39` `APangeaTrackTrail` : AActor. Dung heap plus a fixed spline trail; scanning the heap in hunting sense shows its tracks through `RevealTracksOf`, longer with `TrackingProficiency`. Plays the taming scene at its end (bait, scare, escape to the next trail) and completes the S3.2 objectives.
- `Components/PangeaHunterSenseComponent.h`: `FPangeaHuntVisualSlot` :32, `UPangeaHunterSenseComponent` :54. Crouch + aim = hunting sense; the focus ring identifies footprints or scans a dung heap (`HeapScanScreenRadius`). `RevealTracksOf` shows one trail without aiming or crouching.
- `Components/PangeaTrackEmitterComponent.h:16` `UPangeaTrackEmitterComponent`
- `Components/PangeaScentVisionComponent.h` `UPangeaScentVisionComponent` : UActorComponent. On the player pawn: draws the scent plumes of the senses system as ribbons while the hunter senses are on, at most `MaxPlumes` (10) at once.
- `Skill/PangeaTrackingLibrary.h` `UPangeaTrackingLibrary` : UBlueprintFunctionLibrary. Tracking skill 0 to 10, stored in the world state; `PracticeTracking`, `GetTrackingSkill`.
- `Components/PangeaCreatureLogComponent.h:22` `UPangeaCreatureLogComponent`. Identifies a species while the player crouches and holds the hunter senses on it; stored as `Pangea.WorldState.Identified.*`. Watching an identified creature shows its stats (`GetCreatureStatsText`).
- `UI/PangeaCreatureLogWidget.h`: `UPangeaCreatureLogEntryWidget` :14, `UPangeaCreatureLogWidget` :38 (Creatures tab of the in-game menu)
- `Definitions/PangeaHuntingFragment.h`: `FHuntSpecialClueConfig`, `UPangeaHuntingFragment` (tracks and clues of a species)
- `Definitions/PangeaCreatureLogFragment.h` `UPangeaCreatureLogFragment`. Creature log entry of a species: flag, texts, experience.
- `Types/HuntingTypes.h`: `EHuntClueType` :7, `FHuntTrackPoint` :19
- `UI/PangeaFootprintFocusWidget.h:7` `UPangeaFootprintFocusWidget`
- Tests: `Private/Tests/` (lifecycle, replication)

## 9b. `#harvesting`: `Plugins/GameFeatures/GF_PangeaHarvestingSystem/Source/GF_PangeaHarvestingSystemRuntime/Public/` (7 types)

- `Actors/PangeaHarvestable.h:26` `APangeaHarvestable` : AActor, IACFInteractableInterface. One ACF interact swing = one hit (`RegisterHit`); after the definition's `SwingsToHarvest` hits the yield goes to the harvester. Replicated `HitsTaken`.
- `Actors/PangeaHarvestableTree.h:17` `APangeaHarvestableTree` : APangeaHarvestable. Wobbles per hit, falls away from the woodcutter, spawns the drop spot (fallen branches/feathers). A felled tree is hidden, not destroyed, and saves its state (`IALSSavableInterface`).
- `Actors/PangeaResourceNode.h:12` `APangeaResourceNode` : APangeaHarvestable. Stone, branch or fruit node, gathered by holding interact.
- `Actors/PangeaBreakableBoulder.h` `APangeaBreakableBoulder` : APangeaHarvestable. Only `UPangeaChargeDamageType` smashes it; it shows Chaos pieces and leaves rubble nodes to gather.
- `Actors/PangeaResourceSpawner.h:16` `APangeaResourceSpawner` : AActor. Fills a radius with nodes and refills it.
- `UI/PangeaHarvestBarWidget.h:12` `UPangeaHarvestBarWidget` : UUserWidget. Gather progress on the HUD.
- `Components/PangeaHarvesterComponent.h:20` `UPangeaHarvesterComponent`. Added to player pawns by the GF; holding interact chains the next swing.
- `DataAssets/PangeaHarvestableDefinition.h:17` `UPangeaHarvestableDefinition` : UPrimaryDataAsset (tool, swings, yield min/max, messages, hit sound/effect)
- Tests: `Private/Tests/PangeaHarvestingTests.cpp` (`Pangea.Harvesting.YieldRoll`, `.SwingCount`)

## 9c. `#senses`: `Plugins/GameFeatures/GF_PangeaSensesSystem/Source/PangeaSensesSystem/Public/`

- `Types/PangeaSenseTypes.h`: `EPangeaSense`, `EPangeaBeliefState`, `EPangeaLossReason`, `EPangeaRelation`, `EPangeaMood`, `EPangeaScentReaction`, `FPangeaBelief`, `FPangeaEpisode`, `FPangeaMemory`, `FPangeaEmotions`
- `Definitions/PangeaSensesFragment.h` `UPangeaSensesFragment` : UPangeaDefinitionFragment. Senses and hunting behavior of a species.
- `Components/PangeaSensesComponent.h`: `EPangeaInstinct`, `UPangeaSensesComponent` : UActorComponent. On every creature: beliefs, memory, emotions, decision. Hands sure enemies to ACF. Sight starts at the head bone and turns with it (`GetView`). `GetLookTarget` is what the head turns to. Console: `Pangea.Senses.Debug 1` (beliefs), `Pangea.Senses.Ranges 1` (sight cones, range circles, scent, wind), `Pangea.Senses.Look 1` (what each head looks at). `Tell`, `Frighten` and `Forget` change its mind.
- `Animation/PangeaHeadTurnInstance.h` `UPangeaHeadTurnInstance` : UAnimInstance. Parent of `ABP_Pangea_HeadTurn`, the post-process animation that turns the neck and head of every creature to `GetLookTarget`. The component starts it in BeginPlay.
- `Components/PangeaSenseZoneComponent.h` `UPangeaSenseZoneComponent` : USphereComponent; `Components/PangeaEvidenceComponent.h` `UPangeaEvidenceComponent` : UActorComponent.
- `Subsystems/PangeaSensesSubsystem.h` `UPangeaSensesSubsystem` : UTickableWorldSubsystem. Wind, light, scent puffs in the wind (`SmellAt`, `GetPlume`), ground trails, noises, registry, trace budget. Writes the wind into `MPC_Pangea_Wind`, which bends grass, plants and trees. Moves `NS_Pangea_WindLeaves` along with the camera and hands it the wind. The sun of a day and night actor wins over a plain directional light; `Pangea.Senses.Shade 1` puts everybody in the shade.
- `AI/PangeaCreatureStateSelector.h` `UPangeaCreatureStateSelector` : UACFAIDefaultStateSelector; `AI/PangeaCreatureStates.h` `UPangeaCreatureState` : UACFAIState and Investigate, Search, Stalk, Flee.
- Rules without a world: `Private/Logic/PangeaSenseMath.h`. Tests: `Private/Tests/PangeaSensesTests.cpp` (`Pangea.Senses.*`)

## 10. `#mining`: `Plugins/GameFeatures/GF_PangeaMiningSystem/Source/` (38 types)

### `GF_PangeaMiningSystemRuntime/Public/`

| Subtag | Types |
|---|---|
| `site` | `Actors/MiningSiteActor.h:25` `AMiningSiteActor`; `Components/MiningSiteComponent.h:21` `UMiningSiteComponent` (core site state, harvest timing, assigned creature and its production bonus in `MiningSiteComponent.Creature.cpp`); `DataAssets/MiningSiteDefinition.h:14` `UMiningSiteDefinition`; `Types/MiningTypes.h`: `FMiningItemQuantity` :9, `FMiningStoredItem` :24, `FMiningSiteLevelDefinition` :39 |
| `discovery` | `Actors/MiningDiscoveryNodeActor.h:18` `AMiningDiscoveryNodeActor`; `Actions/UA_UnlockMiningSite.h`: `EMiningUnlockMode` :8, `UUA_UnlockMiningSite` :16 : UUpgradeAction |
| `stockpile`, `chest` | `Actors/MiningSettlementStockpileActor.h:18` `AMiningSettlementStockpileActor`; `Actors/MiningSiteChestActor.h:15` `AMiningSiteChestActor` |
| `routine` | `Components/MiningRoutineJobComponent.h`: `EMiningRoutineJobStatus` :18, `UMiningRoutineJobComponent` :25; `Private/Tasks/MiningRoutineTask.h:8` `UMiningRoutineTask` : UACFTask; `Private/Tasks/MiningSmartObjectInteractionTask.h:12` `UMiningSmartObjectInteractionTask` : UAITask |
| `transport`, `convoy` | `Settings/PangeaMiningSettings.h` `UPangeaMiningSettings`; `Components/PangeaMiningTransportComponent.h`: `EPangeaMiningShipmentPhase` :11, `FPangeaMiningShipment` :15, `UPangeaMiningTransportComponent` :63; `Components/PangeaMiningTransportJobComponent.h:17`; `Components/PangeaMiningTransportStorageComponent.h:7` : UACFStorageComponent; `Components/PangeaMiningConvoyComponent.h:12`; `Private/Tasks/PangeaMiningTransportRoutineTask.h:7` : UACFTask |
| `presentation` | `Components/MiningSitePresentationCoordinatorComponent.h:18`; `DataAssets/MiningSitePresentationConfig.h`: `FMiningPresentationStation` :14, `FMiningPresentationRoleConfig` :26, `UMiningSitePresentationConfig` :56; `Interfaces/MiningPresentationAgentInterface.h`: `EMiningPresentationRole` :7, `EMiningPresentationState` :15, `UMiningPresentationAgentInterface` :29; `Interfaces/MiningSitePresentationCoordinatorInterface.h:12` |
| fragment | `Definitions/PangeaMiningFragment.h:9` `UPangeaMiningFragment` |

Private implementation folders: `Private/Runtime/` (presentation sync, movement, route, routines, smart-object behaviour), `Private/Tasks/`, `Private/Tests/` (9 files: discovery, routine job, ownership, timing, workforce, transport, smart-object task, replication).

### Other mining modules

- `MiningSystemPresentation/Public/Components/MiningPresentationAgentComponent.h`: `FMiningAgentPresentationSnapshot` :17, `UMiningPresentationAgentComponent` :35. Test: `Private/Tests/` (ownership).
- `MiningSystemUI/Public/UI/`: `UMiningSettlementStockpileRowWidget` :18, `UMiningSettlementStockpileWidget` :14, `UMiningSiteChestWidget` :13, `UMiningSiteMenuWidget` :14. Test: `Private/Tests/` (UI navigation).
- `MiningSystemEditor/Private/Tests/`: 5 PIE and Editor tests (locomotion, multiplayer PIE, routine PIE, station animation, transport prototype).
- Script: `Plugins/GameFeatures/GF_PangeaMiningSystem/Scripts/SetupMiningPresentationConfig.py`.

## 11. `#tests` summary

| Area | Location | Files |
|---|---|---|
| Pangea_Dawn | `Source/Pangea_Dawn/Private/Tests/` | 3 |
| PangeaDinosaurAI | `Source/PangeaDinosaurAI/Private/Tests/` | 5 |
| PangeaCore | `Source/PangeaCore/Private/Tests/` | 1 |
| Base | `.../PangeaBaseUpgradeSystem/Private/Tests/` | 2 |
| Breeding | `.../PangeaBreedingSystem/Private/Tests/` | 3 |
| Hunting | `.../GF_PangeaHuntingSystemRuntime/Private/Tests/` | 2 |
| Harvesting | `.../GF_PangeaHarvestingSystemRuntime/Private/Tests/` | 1 |
| Mining runtime | `.../GF_PangeaMiningSystemRuntime/Private/Tests/` | 9 |
| Mining presentation, UI, editor | `.../MiningSystemPresentation`, `MiningSystemUI`, `MiningSystemEditor` `/Private/Tests/` | 1, 1, 5 |
| Taming | `.../PangeaTamingSystem/Private/Tests/` | 2 |

Automation test prefix in the docs: `Pangea.ACF`.
