# Quests and world state

Quests and dialogues are ACF graph assets. The project adds objectives, actions, saved story flags and a few world actors for the opening chapter.

## Where things are

| Part | Place |
|---|---|
| Objectives, actions, world state, story actors | `Source/PangeaQuests/Public/` |
| Tutorial objectives | `Source/Pangea_Dawn/Public/ACF/PangeaTutorialObjectives.h` |
| Dialogue helper | `Source/Pangea_Dawn/Public/ACF/PangeaDialogueLibrary.h` |
| Editor tool for graph assets | `Source/PangeaEditor/Public/PangeaGraphEditingLibrary.h` |
| Quest and dialogue assets | `/Game/_Game/Quests/` |
| Quest registry | `/Game/_Game/Quests/DT_Pangea_Quests` |

## Quest chain

1. `Quest.Tutorial` starts with the game.
2. `Quest.ClearTheArea`
3. `Quest.MeetTheElder`
4. `Quest.BuildPalisade`, `Quest.LearnToTrack` and the side quests start together:
   - `Quest.ScaredWoman`, then `Quest.ScaredWomanFeathers`
   - `Quest.DesperateMan`, then `Quest.Headstones`
   - `Quest.Daughter`, then `Quest.HerbalRemedy` and `Quest.WaterReeds`
5. `Quest.LearnToTrack` ends with the first creature the player tames. It continues in `Quest.TacoCompanion` or `Quest.MeddylosCompanion`. Their Doro wave is skipped once `Quest.BuildPalisade` has set `PalisadeStarted`.

The state of each quest is in the [opening chapter backlog](opening-chapter-gaps.md).

## World state

A world-state value is a whole number stored under a gameplay tag below `Pangea.WorldState`. An unknown value is 0. Quests, dialogues and actors use the same values.

| Class | Header | Job |
|---|---|---|
| `UPangeaWorldStateSubsystem` | `WorldState/PangeaWorldStateSubsystem.h` | Reads and writes values; a new game clears them |
| `UPangeaSetWorldStateAction` | `WorldState/PangeaSetWorldStateAction.h` | Sets or adds a value from a quest or dialogue node |
| `UPangeaWorldStateCondition` | `WorldState/PangeaWorldStateCondition.h` | Compares a value in a graph |
| `UPangeaWorldStateSaveComponent` | `WorldState/PangeaWorldStateSaveComponent.h` | Saves the values; sits on the player controller |

`Intimidation` is counted by the condition **Pangea Stat**.

## Choices and their consequences

Each of the three side quests has two extra answers. Persuasion needs 15 points (a new player has 10, the first Persuasion skill adds 5). Intimidation needs 13 (a new player has 12.8, each harsh answer adds 1).

| Dialogue | Persuasion | Intimidation (+1 reputation, no quest) |
|---|---|---|
| `DLG_Pangea_ScaredWoman_N0081` | Feather quest and 2 fruit | She tells where the axe is; sets `ScaredWomanDismissed` |
| `DLG_Pangea_DesperateMan_N0115` | Shrine quest and the first of the 3 headstones | 1 timber |
| `DLG_Pangea_Daughter_N0090` | Remedy quest and 5 arrows | 10 arrows |

| Choice | Later effect |
|---|---|
| Shrine finished (`DesperateManHasAxe`) | He gives 2 timber. If the palisade still needs timber, they count towards the 4 |
| `ScaredWomanDismissed` | She keeps her distance after the timber is delivered (`WDLG_Pangea_Palisade_Dismissed`) |
| `FatherTreatment` | The blacksmith greets the player differently (`DLG_Pangea_Blacksmith`): 0 neutral, 1 grateful, 2 and 3 still ill. He appears when the settlement reaches level 1 |

Conditions on an answer node do nothing: `UADSDialogueResponseNode` never checks them. Put them on the arrow to the answer. On start nodes and character lines they work.

### Placeholder lines

These lines are not from the board and need the writer.

| Asset | Lines |
|---|---|
| `DLG_Pangea_ScaredWoman_N0081`, `DLG_Pangea_DesperateMan_N0115`, `DLG_Pangea_Daughter_N0090` | The answers that start with `[Persuasion]` or `[Intimidation]`, and the reply to each |
| `DLG_Pangea_Blacksmith` | All three greetings |
| `WDLG_Pangea_Palisade_Dismissed` | The whole bark |
| `DLG_Pangea_ScaredWoman_Feathers` | The whole dialogue |

## Objectives

| Class | Completes when |
|---|---|
| `UPangeaSearchAreaObjective` | The first or the last `APangeaSearchArea` of a group is searched. It can spawn the found item |
| `UPangeaRepelGroupObjective` | Every creature of a spawned group is dead or has fled |
| `UPangeaItemCheckObjective` | The player holds the items |
| `UPangeaDistanceTravelledObjective`, `UPangeaActionPerformedObjective`, `UPangeaWeaponWieldedObjective` | A tutorial step is done |

Use `UPangeaItemCheckObjective` instead of the ACF item checker. The ACF one stops all other item objectives when it completes.

## Actions

These actions can run on a quest or dialogue node. Each has the gates `SkipWhenSet` and `RunOnlyWhenSet`, so one graph can serve two story branches.

| Class | Does |
|---|---|
| `UPangeaPlayWorldDialogueAction` | Plays a voice-over in the world |
| `UPangeaShowNotificationAction` | Shows a message |
| `UPangeaGrantPrimaryAttributeAction` | Raises an attribute, for example strength |
| `UPangeaStartConstructionAction` | Starts a construction site |

## Actors and components

| Class | Job |
|---|---|
| `APangeaSearchArea` | Area on the map that the player searches |
| `APangeaInspectSpot` | Spot that gives an item, for example feathers under a felled tree. The player's `Looting` bonus raises the chance, see [Stat modifiers](stat-modifiers.md) |
| `APangeaConstructionSite` | Building that grows over time. World-state flags can speed it up. The palisade uses it |
| `APangeaRevivalStone` | Respawn point. Its flag unlocks it. Without an unlocked stone the player returns to the PlayerStart |
| `UPangeaCreatureFleeComponent` | Lets a creature flee at low health or after a surprise hit, then disappear. With `SetLeavesWorld(false)` it stays in the world |
| `UPangeaQuestFocusComponent` | Selects the next quest to track when one ends. If a quest has several possible follow-ups, chain them in `FollowUpQuests` |

## Add a quest

1. Add the quest and objective tags.
2. Create the quest graph `AQS_Pangea_<Name>` in a folder under `/Game/_Game/Quests/`.
3. Add it to `DT_Pangea_Quests`.
4. Give each target actor a quest target component. A compass pin also needs a marker with the `Marker.Quest` category.
5. Start it from the previous quest or from a dialogue.
6. Play it to the end, once with each dialogue answer. Save and load in the middle.

## Saving

The quest manager and the world-state component sit on the player controller. Both must stay in its list of components to save.

ACF calls the save event on a worker thread. A save callback may only copy values. It must not spawn actors, start timers or call delegates.

## Traps

- **Complete objectives by node id.** Completing by tag is not safe in ACF when quests run in parallel.
- **Talk objectives clear bindings.** `ACF_TalkToObjective_BP` removes every binding to `OnDialogueEnded`. The project character `BP_Pangea_NPC` binds again. Without that the AI of the character stays paused.
- **Voice-overs and level changes.** `PangeaQuestsModule.cpp` stops world dialogues when a level unloads. Without it, loading a save during a voice-over crashes.

- **A success node waits for all its parents.** A quest with several endings needs one success node for each.
- **Saving a quest with a table creates a row named after the asset.** Set the row name, or the quest is listed twice in `DT_Pangea_Quests`.

## Tests

`Pangea.Quests.Focus.*` covers the quest focus. The quests themselves have no automation tests. They were played by hand; the [audit](mechanics-audit.md) has the results.

## Known limits

- Characters use grey mannequins without voice audio.
- Several quests start at the same moment without a notice for each.
- The missing mechanics are in the [opening chapter backlog](opening-chapter-gaps.md).
