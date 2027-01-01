# Epics and stories

Part of `Docs/Index/INDEX.md`. Compiled 2026-11-27 from `Writerside/topics/`, the Miro export in `Saved/Yarin/Quests/miro_export/`, and the asset lists.
Status is what those sources say; nothing here was play-tested for this index. Update the row when a story changes state.

Status key: **Done** (built and verified per docs), **Built** (assets or code exist, acceptance not recorded), **Partial**, **Open**, **Blocked**.

## Epic list

| ID | Epic | Tag | State |
|---|---|---|---|
| E1 | Opening chapter (story) | `#quest` | S1 to S5.3 built and played to completion on 2026-12-22 (`Writerside/topics/mechanics-audit.md`) |
| E2 | Opening chapter systems backlog | `#quest` and others | 19 mechanics; the quest-critical ones are built. Open: stealth, observe, achievements, barks, lures and bindings, wounded NPCs |
| E3 | Mining | `#mining` | Core verified; release gates open |
| E4 | Base upgrade (village) | `#base` | Verified |
| E5 | Breeding | `#breeding` | Verified |
| E6 | Taming | `#taming` | Built; minigame rebuilt 2026-12-24 |
| E7 | Dinosaur AI and creature profiles | `#dino`, `#core` | Built |
| E8 | Hunting and tracking | `#hunting` | Built; extended for the S3.2 story trail |
| E9 | ACF modernization and vendor hygiene | `#vendor` | Ongoing |
| E10 | UI shell | `#ui` | Built |

## E1. Opening chapter (story)

Source board: Miro `uXjVG9S_IZs=`. 205 nodes, 213 edges, 8 sections, 9 cutscene markers. There is no Section 4. Key on node `id`; board codes such as N0039 repeat.
Quest registry: `/Game/_Game/Quests/DT_Pangea_Quests`. All built content plays in `Content/Maps/SC_Demo`.

| Story | Section | Quest tag | Assets | Status |
|---|---|---|---|---|
| E1-S1 Tutorial, "Back on Your Feet" | S1 (25 nodes; CS1, CS2) | `Quest.Tutorial` (10 objective tags) | `Content/_Game/Quests/Tutorial/`; objectives in `Source/Pangea_Dawn/Public/ACF/PangeaTutorialObjectives.h`; spec `Saved/Yarin/Quests/AQS_Pangea_Tutorial.spec.json` | Built. Auto-starts from the player controller. Weapon is the ACF sample sword placeholder. 2026-12-01: `BP_Pangea_Player` starts with an empty inventory (StartingItems cleared: sword, 200 wood, 100 metal); the EquipWeapon step completes once a weapon is equipped from the inventory, holstered or drawn (PIE-verified). |
| E1-S2 Clear the area | S2.1 (25 nodes; objectives N0025, N0025.1, N0026, N0031) | `Quest.ClearTheArea` (5 objective tags) | `Content/_Game/Quests/ClearTheArea/` (quest plus 4 dialogues) | Built and played to completion (2026-12-22 audit, `mechanics-audit.md`). Doros fight, deal damage and flee; fled and slain both count, and since 2026-12-28 this quest also raises `DorosSlain` and `DorosFled` for the later roundup. Stealth detection and observe are still backlog (E2-1, E2-3). |
| E1-S3 Meet the Elder | S2.2 (33 nodes; CS3, CS4, CS5; objectives N0038, N0039, N0061, N0059) | `Quest.MeetTheElder` (2 objective tags) | `Content/_Game/Quests/MeetTheElder/` (quest plus 2 dialogues) | Built. Huscarl walks to the Elder on quest start (E2-15). CS3 and CS4 answer branches rewired with `UPangeaGraphEditingLibrary` (module `PangeaEditor`); PIE 2026-12-01: CS3 answer 2 plays only its reply and chains to `Quest.MeetTheElder`; CS4 answers 1 and 2 each play only their reply, then N0050. Multi-speaker dialogues: ACF_NPC_BP starts with only `[pawn, NPC]`; `BP_Pangea_NPC.PangeaEnsureDialogueParticipants` (bound to `OnDialogueStarted` in BeginPlay) restarts the dialogue with `UPangeaDialogueLibrary::GatherDialogueParticipants`. PIE 2026-12-01: CS4 plays Huscarl and Druwid lines, CS5 plays, `Quest.MeetTheElder` completes. |
| E1-S4 Build a palisade | S3.1 (33 nodes; N0068, N0073, N0076, N0079) | `Quest.BuildPalisade` (6 objective tags) | `Content/_Game/Quests/BuildPalisade/` (quest, 2 dialogues, 3 world barks); search areas in module `PangeaQuests` | Built, PIE 2026-12-01 end to end: talk (N0067), first search area empty (N0069), Doro ambush (N0070-72 barks), last area gives the sample `ACFAxeBP` (N0074), 4 timber from `BP_Pangea_TimberTree`, Huscarl N0080 with per-answer replies, quest completes. Started by `Quest.MeetTheElder` success. Added since and verified in PIE 2026-12-21 (UE 5.9): Doros slain and fled are both counted, Strength +1 after the ambush, trees need the axe and drop feathers, the N0080 answer is saved and speeds up the palisade, and with the Scared Woman reassured only one area is offered and the ambush is skipped. The palisade reached 100% in PIE 2026-12-22. All dialogue answers were run by script and saving with active quests was played on 2026-12-23. The axe is now `BP_Pangea_Axe` and the trees `BP_Pangea_FellableTree`. |
| E1-S5 Learn to track | S3.2 (December board: NN0129 to NN0171, CS6 to CS8) | `Quest.LearnToTrack` (4 objective tags), `Quest.TacoCompanion` (3), `Quest.MeddylosCompanion` (2) | `Content/_Game/Quests/LearnToTrack/` (quest, 6 world barks), `Content/_Game/Quests/TamedCompanion/` (2 quests, 2 Elder dialogues); `APangeaTrackTrail` in `GF_PangeaHuntingSystem` | Built, PIE 2026-12-28 with scripted input: upright approach, no fruit, failed and won taming, second perimeter, save and load after an escape, tame before the quest, one tame ends the quest and removes the other perimeter, log page, CS6, Doro wave and its skip, CS8. After the rebuild on 2026-12-28 both waves were played without help: the focus moves to the follow-up quest, all four Doros are beaten, and the Meddylos quest gives 1 Strength. Since 2026-12-28 a companion at zero health is packed and revived at `BP_Pangea_RestPoint`, and "+1" is a bonus attribute (Taco: `LargeTaming`, Meddylos: `Looting`). Open: CS9 has no text, placeholder heap mesh. |
| E1-S6 Side quest: Scared Woman | S5.1 (10 nodes; N0086) | `Quest.ScaredWoman`, `Quest.ScaredWomanFeathers` | `Content/_Game/Quests/SideQuests/` | Built; played to completion 2026-12-22. Second answer run by script 2026-12-23. Lure crafting open (E2-16) |
| E1-S7 Side quest: Desperate Man | S5.2 (18 nodes; N0123, N0122) | `Quest.DesperateMan`, `Quest.Headstones` | `Content/_Game/Quests/SideQuests/` | Built; played to completion 2026-12-22. Second answer run by script 2026-12-23. Since 2026-12-29 he gives 2 timber when the shrine is finished |
| E1-S8 Side quest: Daughter | S5.3 (40 nodes; N0097, N0102, N0104, N0109, N0110) | `Quest.Daughter`, `Quest.HerbalRemedy`, `Quest.WaterReeds` | `Content/_Game/Quests/SideQuests/` | Built; played to completion 2026-12-22. Second answers run by script 2026-12-23. Three follow-up cards are empty; E2-16 and E2-18 open |

Characters with data assets: Huscarl, Elder, Druwid, Daughter, Desperate Man, Scared Woman, Doro. Not authored: a random party member. Taco and Meddylos are creatures (E7-4), not dialogue characters.
Open design questions (board issues) are in `Writerside/topics/opening-chapter-gaps.md`, last section.

## E2. Opening chapter systems backlog

Full detail per row: `Writerside/topics/opening-chapter-gaps.md`. The user asked on 2026-11-23 that these be noted and scheduled later, not built during quest import.

| Story | Mechanic | Starting point | Status |
|---|---|---|---|
| E2-1 | Player stealth detection | `UPangeaStealthComponent`, `UPangeaStealthWidget`, `UPangeaProneComponent` | Built and played 2026-12-27: gradual noticing, ring over enemies, prone. No quest reads it yet |
| E2-2 | Doro AI: flee, despawn, fight | `UPangeaCreatureFleeComponent`, `UPangeaRepelGroupObjective` | Partial (PIE 2026-12-21, after rebuild): sees, targets and chases the player (crowd fix in `APDDinosaurBase::NotifyControllerChanged`); dies in two axe hits (100 health, 2026-12-22) and despawns after 6 s; forced flee runs away and despawns; ClearDoros and ProtectParty complete. 2026-12-22: attack montage and bite trace added, Doros deal damage. 2026-12-27: stealth-triggered flee played (crouched and unseen within 6 m: they run; running upright: noticed at 9 m, they fight) |
| E2-3 | Observe a creature from behind | none | Open |
| E2-4 | Achievements | none | Open |
| E2-5 | Tracking from dung heaps | `APangeaTrackTrail`, `UPangeaHunterSenseComponent::RevealTracksOf` (`GF_PangeaHuntingSystem`) | Done; verified in PIE 2026-12-21 (placeholder heap mesh) |
| E2-6 | Search perimeters on the map | `APangeaSearchArea`, `UPangeaSearchAreaObjective` | Built; one area when `ScaredWomanReassured` is set (PIE 2026-12-21) |
| E2-7 | Ambush on the party | `DoroAmbushSpawner`, `UPangeaRepelGroupObjective` | Built |
| E2-8 | Random NPC combat barks | none | Open |
| E2-9 | Tree felling, branch inspection | `APangeaHarvestableTree`, `APangeaInspectSpot` (`BP_Pangea_FellableTree`, `BP_Pangea_FallenBranches`) | Built; PIE 2026-12-21 |
| E2-10 | Revival stones | sample `CombatCheckpointVolume` | Done 2026-12-23 (PIE): respawn at the nearest unlocked `BP_Pangea_RevivalStone`, else at the PlayerStart. One stone placed |
| E2-11 | Palisade construction | `APangeaConstructionSite` (`BP_Pangea_Palisade`) | Built; reached 100% in PIE 2026-12-22. Camp safety and morale effects open |
| E2-12 | Stats: Intimidation, strength gain | `UPangeaGrantPrimaryAttributeAction`, `UPangeaStatLibrary`, `UPangeaStatCondition` | Built 2026-12-29; Persuasion and Intimidation answers in the three side quests (placeholder lines) |
| E2-13 | Saved world-state flags | `UPangeaWorldStateSubsystem`, `UPangeaWorldStateSaveComponent` | Built; saving, loading and the reset by New Game played 2026-12-23 |
| E2-14 | Dialogue choices set flags and stats | `UPangeaSetWorldStateAction`, `UPangeaWorldStateCondition` | Built; used by N0080 and the side-quest dialogues |
| E2-15 | Follow Huscarl escort | `ACFReturnPawnHomeAction` (ACF 4.6), `TP_Pangea_HuscarlAtElder` | Partial: Huscarl walks to the Elder after CS3 (either answer) in the full CS1 -> CS2 -> CS3 flow (PIE 2026-12-22). Needs `BP_Pangea_NPC.PangeaRebindDialogueEnd`: `ACF_TalkToObjective_BP` clears every `OnDialogueEnded` binding on completion, which left the NPC AI paused (blackboard `Paused`) after its next dialogue. No wait-for-player |
| E2-16 | Crafting lures and bindings | ACF `CraftingSystem`, blacksmith recipes | Open: no lure or binding recipes |
| E2-17 | Blacksmith depends on father's fate | `BP_FG_Blacksmith`, `DLG_Pangea_Blacksmith` | Partial: greeting reads `FatherTreatment`. Open: daughter as blacksmith, ware quality |
| E2-18 | Wounded NPCs and the Druwid healer | none | Open |
| E2-19 | Creature roundup, population from Doro counters | taming, breeding, stable | Partial |

## E3. Mining

Docs: `mining-system.md`. Records: `acf-mining-routines.md`, `acf-mining-timing.md` (B05), `acf-mining-public-apis.md` (B06).

| Story | Status |
|---|---|
| E3-1 Timing with pause-offline accounting (B05) | Done: 11/11 focused, 40/40 suite |
| E3-2 Public APIs (B06) | Done: 16/16 focused, 45/45 suite |
| E3-3 ACF routine bridge through Pangea-owned actions, controllers, skill UI | Done: 63/63 `Pangea.ACF` twice in a row |
| E3-4 Korro transport prototype in SC_Demo (tiers 4 and 5, 450 cm/s, kinematic towing) | Done: transport 12/12, regression 83/83 (2026-10-22) |
| E3-5 Pangea-owned walking blendspace, moveset, AnimBP copies | Done: 2/2 animation checks |
| E3-6 Day-end worker losses, vacancies, paid replacement | Partial: replacement costs 5 Fruit at levels 2 to 5 (2026-12-23); loss and paid replacement played |
| E3-7 Walking animation tuning | Open: deferred to last at the user's request |
| E3-8 Corrected economy, authored preview settings | Partial: upgrade costs lowered to gatherable amounts (2026-12-23); preview settings open |
| E3-9 Release gates: dedicated server, late join, latency, disk save/load of active duty, multi-site navigation, packaging | Open |
| E3-10 Physical cargo, working chariot, escort | Open: cart is cosmetic |

## E4. Base upgrade (village)

Docs: `base-upgrade-system.md`, `base-upgrade-requirements-actions.md`. Record: `acf-base-upgrade-safety.md` (B04).

| Story | Status |
|---|---|
| E4-1 Data-driven levels, requirements, actions, facilities, milestones | Done |
| E4-2 Upgrade safety with separate explicit costs (B04) | Done: 31-test suite |
| E4-3 Mine milestone and mining-site unlock action | Done (`UUA_UnlockMiningSite`, `Village.Milestone.Mine`) |
| E4-4 Blacksmith milestone | Mostly done 2026-12-22: `BP_Pangea_Blacksmith` with forge, anvil and an axe recipe (4 stone, 3 branches; crafted in PIE). Still the mannequin body; see E2-17 |
| E4-5 Costs, perks and visible stages per level | Done 2026-12-22 for levels 1 and 2 (PIE): 4 stone + 4 branches adds the hearth and blacksmith, 10 stone + 8 branches adds tents and the iron mine |

## E5. Breeding

Docs: `breeding-system.md`, `breeding-genetics.md`. Record: `acf-breeding-persistence.md` (B03).

| Story | Status |
|---|---|
| E5-1 Stable, egg, incubation, fertility cooldown | Done |
| E5-2 Genetics: traits, material colour and scalar inheritance, stat inheritance | Done |
| E5-4 Demo pair in SC_Demo | Replaced 2026-12-29: the pair is gone, the stable is a fenced yard, and a Triceratops only comes from an egg. Before, 2026-12-22: actor tags `Pangea.Male` and `Pangea.Female` fix the sex of the two Triceratops in the stable; egg placed on the ground; hatchling gets AI, name and inherited health |
| E5-5 Wild nests and egg stealing | Done 2026-12-22 (PIE): steal, parents attack, carry home, incubate, hatch. Nest state is saved and a Ceratosaurus raids the nest (2026-12-23) |
| E5-6 Growing up | Built and played 2026-12-27: `UPangeaGrowthFragment`, Triceratops only, ten minutes to a tame adult, saved |
| E5-7 Stable residents, places and stable levels | Built and played 2026-12-29: stable page with the tab Creatures, move creatures between the player and the stable, limited places, three paid levels, saved. Gamepad untested |
| E5-8 Stable gate and shelter | Built and played 2026-12-30: gate opens for the player and tamed creatures, wild creatures ignore creatures in the yard |
| E5-3 Persistence and replication with pause-offline policy (B03) | Done: 25-test suite |

## E6. Taming

Docs: `taming-system.md`, `taming-config.md`.

| Story | Status |
|---|---|
| E6-1 States (Wild, Hostile, Tamed) and roles (Mount, Companion) | Built |
| E6-2 Stat and item requirements, species config | Built (`UPangeaTamingFragment` in each creature definition) |
| E6-3 Taming minigame overlay | Rebuilt 2026-12-24 as a timing game for every species (`FPangeaTamingRound`, `UTamingWidget`, `WBP_TamingMinigame`, tag `UI.Widget.Pangea.Taming`); Korro tamed with it in PIE |
| E6-9 Struggle taming | Built and played 2026-12-27: `APangeaTamingStruggle`, `FPangeaStruggleRound`, Meddylos only. A real gamepad was not tested |
| E6-4 Success feedback | Built 2026-12-22: sound and particle in `BP_TamingComponent`. A failed check shows its reason since 2026-12-22 |
| E6-5 Companion combat | Built (ACF companion group on the player controller); a tamed Korro joined the fight in PIE 2026-12-22 |
| E6-6 Companion orders and list | Built and played 2026-12-24: `UPangeaCompanionCommandComponent`, command wheel, HUD list; orders are saved |
| E6-7 Mounted charge and boulders | Built 2026-12-24: `UPangeaChargeAbility`, `APangeaBreakableBoulder`, Triceratops only. Ability bar while riding (Bite, Charge, cooldown) built and played 2026-12-30: `WBP_Pangea_CreatureAbilitySlot` |
| E6-10 Korro as a mount | Built and played 2026-12-30: ride, gallop, bite with a rider, mount in a fight, through the stable gate, dismount |
| E6-8 Creature helps in the mine | Built and played 2026-12-24: `UMiningSiteComponent::AssignCreature`, rows on the mine page; saved |

## E7. Dinosaur AI and creature profiles

Docs: `dinosaur-ai.md`. Record: `acf-creature-profiles.md`.

| Story | Status |
|---|---|
| E7-1 `APDDinosaurBase` on ACF character | Built |
| E7-2 Creature definition with per-system fragments | Built (`UPangeaCreatureDefinition`, 5 fragment types) |
| E7-3 Species: Triceratops (adult, child), Cerato, Korro | Built |
| E7-4 Doro, Taco, Meddylos | Partial: Doro has its own model since 2026-12-28 (`BP_Pangea_Doro`, `CD_Pangea_Doro`; `DT_Pangea_CreatureAttributes` row Doro). Since 2026-12-28 wild Doros are calm and can be tamed as companions (50 health; two placed in SC_Demo), and the quest raids use `CD_Pangea_DoroRaider` (enemy team, 100 health, two sword hits). Played: refusal without fruit and upright, failed round, two feedings, following, saving, loading in the middle of a raid. It is shown with a one-colour skin; its headbutt is cut from the befriending clip. Taco (Psittacosaurus, tamed by feeding) and Meddylos (tamed by a struggle since 2026-12-27) built and played 2026-12-23 with placeholder skins; their creature log entries and tags were added 2026-12-23 |
| E7-5 Tamed creatures level up | Built and played 2026-12-23, including constitution growth (more health): `UPangeaGASStatisticsComponent` (experience only while tamed, growth per level), `UPangeaTamingComponent` (shares the tamer's experience, level-up message) |

## E8. Hunting and tracking

Docs: `hunting-system.md`.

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
| E9-3 Vendor read-only protection (`Scripts/Protect-PangeaVendor.ps1`) | Partial. 2026-12-21: the script and `AGENTS.md` point at the new baseline `Plugins/ACFUAsce149632171638V8` (ACF 4.6.5), set read-only by hand (3351 files, none changed since install). 2026-12-24: the check passes (8296 files read-only, git clean). Run it with PowerShell 7 (`pwsh`); Windows PowerShell blocks scripts on this machine. |
| E9-4 Remove engine template sample code (`Variant_*`) | Not planned; listed for awareness |

## E10. UI shell

| Story | Status |
|---|---|
| E10-1 HUD root, notifications, widget registry, theme | Built (`WBP_PangeaHUDRoot`, `DA_PangeaWidgetRegistry`, `DA_PangeaUITheme`); notifications moved to left-middle so they no longer cover the quest tracker (2026-12-22); wrapping, stacking cards since 2026-12-24 (`UPangeaNotificationListWidget`) |
| E10-2 Feature pages: village, breeding, mining site, chest, stockpile | Built (`WBP_Pangea*Page`, tags `UI.Widget.Pangea.*`) |
| E10-3 Skill trees | Survival tree built and played 2026-12-29: `DA_Pangea_SkillTree_Survival`, `UPangeaSkillTreeComponent`, `WBP_Pangea_SkillTrees`. Opens with K and as the Skills tab of the menu since 2026-12-29. Open: five abilities, balancing, class trees |
