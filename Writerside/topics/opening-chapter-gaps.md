# Opening Chapter: Systems Backlog

Source: Miro board `uXjVG9S_IZs=` ("Frame 1"), exported 2026-11-23.
A local copy of the export lives in `Saved/Yarin/Quests/miro_export/` (`IMPLEMENTATION_SPEC.md`, `quest_graph.json`).
`Saved/` is git-ignored, so move the export into source control if the team needs it.

This page lists the mechanics the board needs, what exists today and what is still to build.
The existing parts are described in [Quests and world state](quest-system.md), [Hunting and tracking](hunting-system.md) and [Harvesting](harvesting-system.md).
Last checked against the source on 2026-12-24.

Status key:
- **Exists (partial)**: Pangea already has a system that covers part of it.
- **Vendor only**: ACF ships a module or class for it, but Pangea has not wired it up.
- **Missing**: nothing in Pangea or ACF covers it.

## Status of the chapter

| Board section | Quest | State |
|---|---|---|
| S1 Tutorial | `Quest.Tutorial` | Built: `/Game/Yarin/Quests/Tutorial/AQS_Pangea_Tutorial`, registered in `DT_Pangea_Quests`, auto-starts from the player controller. Huscarl (`BP_Pangea_NPC`) placed in SC_Demo. Weapon is the ACF sample `ACFSwordBP` placeholder. Played to completion on 2026-12-22. |
| S2.1 Clear the area | `Quest.ClearTheArea` | Built: `/Game/Yarin/Quests/ClearTheArea/AQS_Pangea_ClearTheArea`. Doros are placeholder Korros that fight and flee; slain and fled both count. The three survivor talks run in parallel; then CS3 with Huscarl. Stealth and observe (rows 1 and 3 below) are still missing. Played to completion on 2026-12-22. |
| S2.2 Meet the Elder | `Quest.MeetTheElder` | Built: `/Game/Yarin/Quests/MeetTheElder/AQS_Pangea_MeetTheElder` (CS4, then CS5). When the quest starts, Huscarl walks to `TP_Pangea_HuscarlAtElder` beside the Elder (`ACFReturnPawnHomeAction` on the first objective). CS3 and CS4 answer branches are rewired and play-tested. Huscarl and the Druwid join CS4 through `UPangeaDialogueLibrary::GatherDialogueParticipants`, called from `BP_Pangea_NPC.PangeaEnsureDialogueParticipants`. Play-tested end to end on 2026-12-01. |
| S3.1 Build a palisade | `Quest.BuildPalisade` | Built and play-tested: `/Game/Yarin/Quests/BuildPalisade/AQS_Pangea_BuildPalisade`, started by `Quest.MeetTheElder`. Two `APangeaSearchArea` (axe in whichever is searched last), Doro ambush at camp, axe `BP_Pangea_Axe` from `BP_Pangea_AxePickup`, timber from `BP_Pangea_FellableTree`, N0080 choice. Doros are Korros (placeholder). Rows 2, 6, 7, 9, 11, 13 and 14 are wired in and were play-tested on 2026-12-21, and the palisade reached 100% on 2026-12-22. Saving and loading with active quests was played on 2026-12-23. |
| S3.2 Learn to track | `Quest.LearnToTrack` | Quest, barks and the two perimeters are in: `/Game/Yarin/Quests/LearnToTrack/AQS_Pangea_LearnToTrack`. The two trails (`BP_Pangea_TrackTrail`) are placed and verified in PIE. Ends at the halfway points because the board outcomes are empty cards. |
| S5.1 to S5.3 Side quests | Scared Woman, Desperate Man, Daughter | Built 2026-12-22 in `/Game/Yarin/Quests/SideQuests/`; all three start with LearnToTrack from MeetTheElder. Path B answers add 1 to the `Pangea.WorldState.Intimidation` counter. Huscarl N0067 shows a notification about the quest log (I, then C). Open: feather-return line is a placeholder (board has no text); SC_Demo has no river, so weed and reeds sit on lowland; all item objectives (side quests, BuildPalisade PickUpAxe and FellTrees) use `UPangeaItemCheckObjective`, verified concurrent in PIE 2026-12-22; lure and binding recipes (#16), a blacksmith that depends on the father (#17) and the N0128 timber reduction stay in the backlog. Revival respawn (#10) was built on 2026-12-23. |

## Mechanics backlog

| # | Mechanic | Board refs | Status | What exists | What to build |
|---|---|---|---|---|---|
| 1 | Player stealth detection (crouched and unseen) | S2.1 Path B, N0027, NN0133/NN0134 | Vendor only | `ACFAIController::HandlePerceptionUpdated` (AIFramework). The tutorial objective checks crouch only. | A "player is stealthed" state from crouch plus AI perception, readable by AI and quests. |
| 2 | Doro AI: flee and despawn when surprised, fight when approached openly | S2.1, N0073 | Exists | `UPangeaCreatureFleeComponent` (stealth approach, stealth hit or low health), `UPangeaRepelGroupObjective` with `DorosFled` and `DorosSlain`. Fighting and fleeing played on 2026-12-22. | Play-test the stealth-triggered flee. |
| 3 | Observe a creature from behind (10 to 15 m, crouched, press E) | N0026 | Missing | Nothing. | An interaction gated by distance, angle and stealth that completes an objective and unlocks an achievement. |
| 4 | Achievements | N0027 "You identified a creature" | Missing | No achievement manager. | An achievement subsystem (platform hook optional) plus a toast prompt. |
| 5 | Tracking: dung heap reveals tracks, proficiency makes track outlines last longer | S3.2, mechanic note `n_882057` | Exists | `GF_PangeaHuntingSystem`: `APangeaTrackTrail` (dung heap plus authored trail), `UPangeaHunterSenseComponent::RevealTracksOf`, world-state counter `TrackingProficiency`. | Final dung-heap mesh (placeholder sphere now). Content for the four empty outcome cards. |
| 6 | Search perimeters on the map; item spawns in the chosen or the last-searched perimeter | N0068, N0097, N0102, N0122, `n_731877` | Exists | `APangeaSearchArea`, `UPangeaSearchAreaSubsystem`, `UPangeaSearchAreaObjective` (module `PangeaQuests`): first or last area, one area when a flag is set, spawns the found item, quest markers. Searched areas are saved. | Searching is instant; a search action would feel better. |
| 7 | Ambush on the party after the first perimeter search | `n_036039`, N0073 | Exists | `DoroAmbushSpawner` (`BP_Pangea_AIGroupSpawner`) and `UPangeaRepelGroupObjective`; completes when every Doro is slain or has fled. | Nothing for the quest. Three Doros can kill a player who stands still in about 8 seconds, so tune it if needed. |
| 8 | Random NPC combat barks | N0070 to N0072 | Missing | Nothing. | A bark component that picks a random line from a pool on an event, plus subtitles. ADS world dialogues could serve as the line source. |
| 9 | Tree felling for timber, and inspecting fallen branches for feathers | N0076, N0077, N0078, `n_240069` | Exists | `APangeaHarvestableTree` (needs the axe, 3 swings, falls, yields timber, wood chips, progress bar), `APangeaInspectSpot` (feathers). Played. | Regrowth and proficiency, see [Harvesting: open work](harvesting-system-plan.md). |
| 10 | Revival stones; respawn at the nearest unlocked one | N0125, N0126 | Exists | `APangeaRevivalStone` (`BP_Pangea_RevivalStone`), unlocked by `Pangea.WorldState.ShrineBuilt`. Respawn at the nearest unlocked stone, else at the PlayerStart. Played on 2026-12-23. | More stones; SC_Demo has one. |
| 11 | Palisade construction: progress, build time, camp safety and morale | S3.1, `n_767230`, N0112 | Exists (partial) | `APangeaConstructionSite`: staged build over time, sped up by world-state flags, progress saved in `PalisadeProgress`. | Camp safety and morale effects. |
| 12 | Stats: Intimidation +1, strength gain after the ambush, combat skill from use | N0085 ×3, `n_731079`, `n_893350` | Exists (partial) | `UPangeaGrantPrimaryAttributeAction` (Strength after the ambush); Path B answers add 1 to the `Pangea.WorldState.Intimidation` counter (not an RPG stat yet). | Intimidation as a real stat; combat skill from use. |
| 13 | Saved world-state flags read by quests and dialogue | A4 table in the spec | Exists | `UPangeaWorldStateSubsystem` with set-action, condition and ACF save component. Saving, loading and the reset by New Game were played on 2026-12-23. | Nothing. |
| 14 | Dialogue choices that set flags and stats | N0082, N0091, N0103, N0116 options | Exists | `UPangeaSetWorldStateAction` in the N0080 dialogue and in the side-quest dialogues (`DLG_Pangea_ScaredWoman_N0081`, `DLG_Pangea_Daughter_N0090`, `DLG_Pangea_Daughter_N0103`, `DLG_Pangea_DesperateMan_N0115`). All answers were run by script on 2026-12-23. | Consequences: nothing reads `Intimidation`, `ScaredWomanDismissed` or `FatherTreatment` yet. |
| 15 | "Follow Huscarl" escort to the Elder | N0038 | Exists (partial) | `ACFReturnPawnHomeAction` walks Huscarl to the Elder when `Quest.MeetTheElder` starts (PIE 2026-12-01, keeps walking with the player at his heels). | Optional: an ACF_FollowNPCObjective_BP check that the player actually followed; Huscarl does not wait for a lagging player. |
| 16 | Crafting lures from feathers and bindings from reeds | N0083, N0107, N0111 | Exists (partial) | ACF `CraftingSystem` with blacksmith recipes (axe, shield, bow, arrows, iron sword). The feathers and reeds items exist. | Lure and binding items, and their recipes on the NPC crafters. |
| 17 | Blacksmith whose identity and ware quality depend on the father's fate | N0113 | Exists (partial) | BaseUpgrade facility groups (`BP_FG_Blacksmith`). | A vendor NPC swap driven by `FatherTreatment`, with ware-quality tiers. |
| 18 | Wounded party NPCs and a healer (the Druwid) | N0024, N0028, N0052 | Missing | Nothing. | A wounded-NPC state, Druwid healing, and the daughter's father lives/dies over time. |
| 19 | Rounding up creatures for farming; population set by fled vs slain Doros | `n_109947`, `n_410087` | Exists (partial) | Taming, breeding, farm actor. | Herd roundup plus spawn density read from the Doro counters. |

## Content gaps (not systems)

- **Characters to author**: a random party member. Huscarl, Elder, Druwid, Scared Woman, Desperate Man, Daughter and Doro have data assets, but use placeholder bodies and no voice audio. Taco and Meddylos are built as creatures with placeholder skins.
  A new character needs a `Character.*` tag, a character data asset with a dialogue fragment, and a quest target component.
- **Items**: lures and bindings. The tutorial weapon is still the ACF sample sword. Axe, timber, feathers, parchments, herb, weed, reeds and headstones exist.
- **Achievement**: "You identified a creature".

## Board issues to resolve with design

Taken from section A7 of the export; these need a design decision, not a guess.

1. Empty cards in S3.2 (`n_767860`, `n_904669`, `n_277826`, `n_437663`): the halfway-point and stealthy/non-stealthy tracking outcomes have no content.
2. Empty cards in S5.3 (`n_257082`, `n_485982`, `n_707163`): follow-ups after finding each parchment.
3. Board codes are reused (N0039, N0078, N0085, and others). Key assets on the node id, never the code.
4. N0128 says "before N0078", but N0078 appears three times. The assumed meaning is "before the palisade timber quest completes".
5. There is no Section 4 on the board.
6. "Exploration to find mining area" (`n_255866`) is a hook with no content after the palisade quest.
