# Epics and stories

Part of `Docs/Index/INDEX.md`. Compiled 2026-11-27 from `Writerside/topics/`, the Miro export in `Saved/Yarin/Quests/miro_export/`, and the asset lists.
Status is what those sources say; nothing here was play-tested for this index. Update the row when a story changes state.

Status key: **Done** (built and verified per docs), **Built** (assets or code exist, acceptance not recorded), **Partial**, **Open**, **Blocked**.

## Epic list

| ID | Epic | Tag | State |
|---|---|---|---|
| E1 | Opening chapter (story) | `#quest` | S1 to S3.1 built and play-tested, rest open |
| E2 | Opening chapter systems backlog | `#quest` and others | 19 mechanics, mostly open |
| E3 | Mining | `#mining` | Core verified; release gates open |
| E4 | Base upgrade (village) | `#base` | Verified |
| E5 | Breeding | `#breeding` | Verified |
| E6 | Taming | `#taming` | Built; no recent checkpoint |
| E7 | Dinosaur AI and creature profiles | `#dino`, `#core` | Built |
| E8 | Hunting and tracking | `#hunting` | Built; extended for the S3.2 story trail |
| E9 | ACF modernization and vendor hygiene | `#vendor` | Ongoing |
| E10 | UI shell | `#ui` | Built |

## E1. Opening chapter (story)

Source board: Miro `uXjVG9S_IZs=`. 205 nodes, 213 edges, 8 sections, 9 cutscene markers. There is no Section 4. Key on node `id`; board codes such as N0039 repeat.
Quest registry: `/Game/Yarin/Quests/DT_Pangea_Quests`. All built content plays in `Content/Maps/SC_Demo`.

| Story | Section | Quest tag | Assets | Status |
|---|---|---|---|---|
| E1-S1 Tutorial, "Back on Your Feet" | S1 (25 nodes; CS1, CS2) | `Quest.Tutorial` (10 objective tags) | `Content/Yarin/Quests/Tutorial/`; objectives in `Source/Pangea_Dawn/Public/ACF/PangeaTutorialObjectives.h`; spec `Saved/Yarin/Quests/AQS_Pangea_Tutorial.spec.json` | Built. Auto-starts from the player controller. Weapon is the ACF sample sword placeholder. 2026-12-01: `BP_Pangea_Player` starts with an empty inventory (StartingItems cleared: sword, 200 wood, 100 metal); the EquipWeapon step completes once a weapon is equipped from the inventory, holstered or drawn (PIE-verified). |
| E1-S2 Clear the area | S2.1 (25 nodes; objectives N0025, N0025.1, N0026, N0031) | `Quest.ClearTheArea` (5 objective tags) | `Content/Yarin/Quests/ClearTheArea/` (quest plus 4 dialogues) | Built. `opening-chapter-gaps.md` still says "Not started"; that row is stale. Stealth, observe and Doro flee behaviour are still backlog (E2-1, E2-2, E2-3). |
| E1-S3 Meet the Elder | S2.2 (33 nodes; CS3, CS4, CS5; objectives N0038, N0039, N0061, N0059) | `Quest.MeetTheElder` (2 objective tags) | `Content/Yarin/Quests/MeetTheElder/` (quest plus 2 dialogues) | Built. Huscarl walks to the Elder on quest start (E2-15). CS3 and CS4 answer branches rewired with `UPangeaGraphEditingLibrary` (module `PangeaEditor`); PIE 2026-12-01: CS3 answer 2 plays only its reply and chains to `Quest.MeetTheElder`; CS4 answers 1 and 2 each play only their reply, then N0050. Multi-speaker dialogues: ACF_NPC_BP starts with only `[pawn, NPC]`; `BP_Pangea_NPC.PangeaEnsureDialogueParticipants` (bound to `OnDialogueStarted` in BeginPlay) restarts the dialogue with `UPangeaDialogueLibrary::GatherDialogueParticipants`. PIE 2026-12-01: CS4 plays Huscarl and Druwid lines, CS5 plays, `Quest.MeetTheElder` completes. |
| E1-S4 Build a palisade | S3.1 (33 nodes; N0068, N0073, N0076, N0079) | `Quest.BuildPalisade` (6 objective tags) | `Content/Yarin/Quests/BuildPalisade/` (quest, 2 dialogues, 3 world barks, `BP_Pangea_TimberTree`, `BP_Pangea_PlayWorldDialogueAction`); search areas in module `PangeaQuests` | Built, PIE 2026-12-01 end to end: talk (N0067), first search area empty (N0069), Doro ambush (N0070-72 barks), last area gives the sample `ACFAxeBP` (N0074), 4 timber from `BP_Pangea_TimberTree`, Huscarl N0080 with per-answer replies, quest completes. Started by `Quest.MeetTheElder` success. Added since and verified in PIE 2026-12-21 (UE 5.9): Doros slain and fled are both counted, Strength +1 after the ambush, trees need the axe and drop feathers, the N0080 answer is saved and speeds up the palisade, and with the Scared Woman reassured only one area is offered and the ambush is skipped. Not tested: the palisade reaching 100%, saving and loading. |
| E1-S5 Learn to track | S3.2 (20 nodes, no objectives) | `Quest.LearnToTrack` (4 objective tags) | `Content/Yarin/Quests/LearnToTrack/` (quest, 2 world barks); dung-heap trail `APangeaTrackTrail` in `GF_PangeaHuntingSystem` | Partial. Started together with `Quest.BuildPalisade` when "Talk to the Elder again" completes (PIE 2026-12-21). Quest logic verified in PIE 2026-12-21: two parallel branches (N0060), barks N0064 and N0065, join, completion, proficiency +1 per dung heap. Both trails (`TrackTrail_Taco`, `TrackTrail_Meddylos`) placed and played through in PIE 2026-12-21: heap shows the tracks, they fade, halfway points complete, stealth flag 1 crouched and 0 standing. The dung heap is a placeholder mesh. The four outcome cards after the halfway points are empty on the board, so the quest ends there and only records whether the player came crouched. |
| E1-S6 Side quest: Scared Woman | S5.1 (10 nodes; N0086) | none yet | Character asset `DA_Pangea_ScaredWoman` only | Open; needs E2-13, E2-16 |
| E1-S7 Side quest: Desperate Man | S5.2 (18 nodes; N0123, N0122) | none yet | `DA_Pangea_DesperateMan` only | Open; needs E2-13 |
| E1-S8 Side quest: Daughter | S5.3 (40 nodes; N0097, N0102, N0104, N0109, N0110) | none yet | `DA_Pangea_Daughter` only | Open; three follow-up cards are empty; needs E2-13, E2-16, E2-18 |

Characters with data assets: Huscarl, Elder, Druwid, Daughter, Desperate Man, Scared Woman, Doro. Not authored: a random party member, Taco, Meddylos.
Open design questions (board issues) are in `Writerside/topics/opening-chapter-gaps.md`, last section.

## E2. Opening chapter systems backlog

Full detail per row: `Writerside/topics/opening-chapter-gaps.md`. The user asked on 2026-11-23 that these be noted and scheduled later, not built during quest import.

| Story | Mechanic | Starting point | Status |
|---|---|---|---|
| E2-1 | Player stealth detection | ACF `ACFAIController::HandlePerceptionUpdated` | Open (vendor only) |
| E2-2 | Doro AI: flee, despawn, fight | `UPangeaCreatureFleeComponent`, `UPangeaRepelGroupObjective` | Built; fighting and fleeing verified in PIE 2026-12-21 (flee triggered by hand, the stealth triggers are untested) |
| E2-3 | Observe a creature from behind | none | Open |
| E2-4 | Achievements | none | Open |
| E2-5 | Tracking from dung heaps | `APangeaTrackTrail`, `UPangeaHunterSenseComponent::RevealTracksOf` (`GF_PangeaHuntingSystem`) | Done; verified in PIE 2026-12-21 (placeholder heap mesh) |
| E2-6 | Search perimeters on the map | `APangeaSearchArea`, `UPangeaSearchAreaObjective` | Built; one area when `ScaredWomanReassured` is set (PIE 2026-12-21) |
| E2-7 | Ambush on the party | `DoroAmbushSpawner`, `UPangeaRepelGroupObjective` | Built |
| E2-8 | Random NPC combat barks | none | Open |
| E2-9 | Tree felling, branch inspection | `APangeaFellableTree`, `APangeaInspectSpot` (`BP_Pangea_FellableTree`, `BP_Pangea_FallenBranches`) | Built; PIE 2026-12-21 |
| E2-10 | Revival stones | sample `CombatCheckpointVolume` | Partial |
| E2-11 | Palisade construction | `APangeaConstructionSite` (`BP_Pangea_Palisade`) | Built; starts and progresses in PIE 2026-12-21, not run to 100%. Camp safety and morale effects open |
| E2-12 | Stats: Intimidation, strength gain | `UPangeaGrantPrimaryAttributeAction` | Partial: strength gain built, Intimidation open |
| E2-13 | Saved world-state flags | `UPangeaWorldStateSubsystem`, `UPangeaWorldStateSaveComponent` | Built; save and load have no play-test on record |
| E2-14 | Dialogue choices set flags and stats | `UPangeaSetWorldStateAction`, `UPangeaWorldStateCondition` | Built; used by N0080 |
| E2-15 | Follow Huscarl escort | `ACFReturnPawnHomeAction` (ACF 4.6), `TP_Pangea_HuscarlAtElder` | Partial: Huscarl walks to the Elder (PIE 2026-12-01); no wait-for-player |
| E2-16 | Crafting lures and bindings | ACF `CraftingSystem` | Open (vendor only) |
| E2-17 | Blacksmith depends on father's fate | `BP_FG_Blacksmith` | Partial |
| E2-18 | Wounded NPCs and the Druwid healer | none | Open |
| E2-19 | Creature roundup, population from Doro counters | taming, breeding, farm | Partial |

## E3. Mining

Docs: `acf-mining-routines.md` (current checkpoint), `acf-mining-timing.md` (B05), `acf-mining-public-apis.md` (B06).

| Story | Status |
|---|---|
| E3-1 Timing with pause-offline accounting (B05) | Done: 11/11 focused, 40/40 suite |
| E3-2 Public APIs (B06) | Done: 16/16 focused, 45/45 suite |
| E3-3 ACF routine bridge through Pangea-owned actions, controllers, skill UI | Done: 63/63 `Pangea.ACF` twice in a row |
| E3-4 Korro transport prototype in SC_Demo (tiers 4 and 5, 450 cm/s, kinematic towing) | Done: transport 12/12, regression 83/83 (2026-10-22) |
| E3-5 Pangea-owned walking blendspace, moveset, AnimBP copies | Done: 2/2 animation checks |
| E3-6 Day-end worker losses, vacancies, paid replacement | Partial: prepared, needs closed-Editor rebuild and acceptance; prices not configured |
| E3-7 Walking animation tuning | Open: deferred to last at the user's request |
| E3-8 Corrected economy, authored preview settings | Open |
| E3-9 Release gates: dedicated server, late join, latency, disk save/load of active duty, multi-site navigation, packaging | Open |
| E3-10 Physical cargo, working chariot, escort | Open: cart is cosmetic |

## E4. Base upgrade (village)

Docs: `base-upgrade-*.md`, `acf-base-upgrade-safety.md` (B04).

| Story | Status |
|---|---|
| E4-1 Data-driven levels, requirements, actions, facilities, milestones | Done |
| E4-2 Upgrade safety with separate explicit costs (B04) | Done: 31-test suite |
| E4-3 Mine milestone and mining-site unlock action | Done (`UUA_UnlockMiningSite`, `Village.Milestone.Mine`) |
| E4-4 Blacksmith milestone | Built (`BP_FG_Blacksmith`, `Village.Milestone.Blacksmith`); see E2-17 |

## E5. Breeding

Docs: `breeding-*.md`, `acf-breeding-persistence.md` (B03).

| Story | Status |
|---|---|
| E5-1 Farm, egg, incubation, fertility cooldown | Done |
| E5-2 Genetics: traits, material colour and scalar inheritance, stat inheritance | Done |
| E5-3 Persistence and replication with pause-offline policy (B03) | Done: 25-test suite |

## E6. Taming

Docs: `taming-*.md`. No recent checkpoint page.

| Story | Status |
|---|---|
| E6-1 States (Wild, Hostile, Tamed) and roles (Mount, Companion) | Built |
| E6-2 Stat and item requirements, species config | Built (`UTameSpeciesConfig`, `DA_Pangea_Tame_*`) |
| E6-3 Taming minigame overlay | Built (`UTamingWidget`, `WBP_TamingMinigame`, tag `UI.Widget.Pangea.Taming`) |

## E7. Dinosaur AI and creature profiles

Docs: `dinosaur-*.md`, `acf-creature-profiles.md`.

| Story | Status |
|---|---|
| E7-1 `APDDinosaurBase` on ACF character | Built |
| E7-2 Creature definition with per-system fragments | Built (`UPangeaCreatureDefinition`, 5 fragment types) |
| E7-3 Species: Triceratops (adult, child), Cerato, Korro | Built |
| E7-4 Doro, Taco, Meddylos | Partial: Doro is `BP_Pangea_Korro` with `DA_Pangea_Doro` (enemy team, `DT_Pangea_CreatureAttributes` row Doro, 50 health, one sword hit) as a placeholder; Taco and Meddylos open |

## E8. Hunting and tracking

No Writerside page.

| Story | Status |
|---|---|
| E8-1 Clue actor, track emitter, hunter sense, species config | Built; lifecycle and replication tests exist |
| E8-2 PangeaTracking module | Dropped: there is no such module. The user confirmed on 2026-12-21 that tracking is `GF_PangeaHuntingSystem` |
| E8-3 Wire S3.2 quest to tracking | Done, see E1-S5 |

## E9. ACF modernization and vendor hygiene

Docs: `acf-modernization-baseline.md`. Rules: root `AGENTS.md`.

| Story | Status |
|---|---|
| E9-1 UE 5.8.3 and ACF 4.5 baseline inventory | Done |
| E9-2 ACF 4.6 update | Done in commit `2a40d23b` |
| E9-3 Vendor read-only protection (`Scripts/Protect-PangeaVendor.ps1`) | Partial. 2026-12-21: the script and `AGENTS.md` point at the new baseline `Plugins/ACFUAsce149632171638V8` (ACF 4.6.5), set read-only by hand (3351 files, none changed since install). The script still refuses until V8 is committed to git and `Content/FullSample` is repaired (unborn HEAD, 4943 staged files; superproject expects `c9deeeca`). |
| E9-4 Remove engine template sample code (`Variant_*`) | Not planned; listed for awareness |

## E10. UI shell

| Story | Status |
|---|---|
| E10-1 HUD root, notifications, widget registry, theme | Built (`WBP_PangeaHUDRoot`, `DA_PangeaWidgetRegistry`, `DA_PangeaUITheme`) |
| E10-2 Feature pages: village, breeding, mining site, chest, stockpile | Built (`WBP_Pangea*Page`, tags `UI.Widget.Pangea.*`) |
| E10-3 Skill trees | Built (`WBP_Pangea_SkillTrees`, `_SkillInfo`, `_SkillTreesNavigation`) |
