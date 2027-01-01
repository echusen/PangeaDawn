# Mechanics and Tutorial Audit

Audit date: 2026-12-22. Map: `/Game/Maps/SC_Demo`. Engine 5.9, ACF Ultimate 4.6.5.
Source list: the team spreadsheet (tabs "Current Mechanics", "Dynamics and Loops", "Publisher Vertical Slice", "Alpha").

How to read the evidence column:

- **Played**: seen working in Play In Editor during this audit. Some steps were triggered from script (for example the end of the taming minigame), which is noted.
- **Assets only**: the code or assets exist, but nobody ran them in this audit. Treat these as unproven.
- **Missing**: nothing usable exists.

## Update: gap work, 2026-12-22

The tables below include this work. Everything in this list was played in SC_Demo.

| Backlog item | Result |
|---|---|
| Wild nests, egg stealing | Works. The parents attack within a second and calm down 8 seconds after they lose the player. |
| Settlement costs, perks, stages | Levels 1 and 2 cost stone and branches. Each adds visible buildings. |
| Creature stats, creature log | Inherited stats on the stable page. Watching an identified creature with the hunter senses shows its name, health, strength and endurance. Crouching and holding the hunter senses (right click) on a creature for 10 seconds identifies it. Looking alone does nothing. It also works with a weapon drawn. |
| Resource nodes | Stone, branches and fruit in three areas, gathered by holding E for about 4.5 seconds. |
| Blacksmith | Own character, forge, anvil and axe recipe. |
| Taming feedback, second experience | The game says why taming cannot start. Since 2026-12-29 a wild Triceratops cannot be tamed; it is raised from a stolen egg. |
| Experience for non-combat actions | Gathering 5, identifying 40, stealing an egg 60, taming 100. |
| Resting | The hearth restores health. |
| Saving | Items, egg, log, level, tamed creature and settlement level survive saving and loading. |

Creature attacks were repaired as well. The attack montages had lost their motion warping, so creatures attacked from too far away and never turned to the player. The first repair made them shake, because the root bones of these rigs are rolled 90 or 180 degrees. That is corrected: no direction flips in the recorded attacks.

Added on 2026-12-23:

- **Quest focus.** The quest log stays on the quest line the player works on (`PangeaQuestFocusComponent`), also after loading a save.
- **Danger zone.** A ring of miasma around three iron nodes kills a player on foot. A Triceratops mount crosses it unharmed. The damage (120 per second) is tuned for 422 health; raise it for stronger players.
- **Nest raid.** Coming close to the wild nest brings a Ceratosaurus that fights the parents. The fight is close: in one test the parents died and the raider won with 5 of 788 health, in another the raider died and one parent survived with 200 of 450. Help from the player decides it. The raid can start once more after each load, but only while a parent is alive.
- **Revival stone.** Unlocks with the shrine quest. The player returns there after a death nearby.
- Nests stay empty and feeding progress is kept after loading.

Added on 2026-12-24:

- **Companion commands.** Hold Left Ctrl (gamepad: left shoulder) for the command wheel: Follow, Go there, Stay, Attack. Q changes who gets the order: everyone or one creature. The orders run as ACF AI commands. Orders survive saving and loading. On a gamepad the wheel replaces ACF's left attack and demo spell on the left shoulder button.
- **Companion list.** The left side of the HUD shows every tamed creature nearby with level, health and what it is doing.
- **Notifications.** Messages are cards on the left that wrap, stack and stay long enough to be read. Long texts no longer run across the screen.
- **Companion team.** Tamed creatures were on `Teams.Heroes`, which is hostile to `Teams.Dinosaurs`, so they hunted every calm wild creature, including the one being tamed. They now have their own team, `Teams.Companions`: they fight enemies and predators and leave calm wild creatures alone until ordered to attack.
- **Taming minigame.** Press the shown key while the marker is in the green zone. Every species uses it, with its own speed, zone, hits and mistakes (taming block of its creature definition). Taco, Meddylos, Korro and the Triceratops need fruit for each feeding. The Ceratosaurus cannot be tamed since 2026-12-27.
- **Mounted charge.** The middle mouse button (gamepad: right trigger) makes a ridden Triceratops charge: wider view, knocked-over enemies, hit-stop, camera shake.
- **Boulders.** A charge smashes a boulder into Chaos pieces and leaves stone to gather. Two spawners place two boulders each and replace them after 10 minutes.
- **Mounted weapons.** The left mouse button swings the rider's melee weapon. If it is sheathed, the first click draws it. An iron sword did 72 damage to a Ceratosaurus from the saddle.
- **A creature in the mine.** A tamed creature can haul ore: Triceratops +50 %, Korro +40 %, others +10 %, plus 1 % per point of strength. It does not follow or fight while it works. The mine page shows the bonus first, and the assignment is saved.
- **Resources.** Stone, branches, fruit and now iron come from spawners; the three hand-placed iron nodes are gone.

Open: nothing in the project brings back a tamed creature that dies. The nest raider killed a level 3 Triceratops in about 20 seconds.

Added on 2026-12-27:

- **Struggle taming.** Meddylos is grabbed from a crouch and fights back. The creature pulls in one of four directions and the player answers with the key shown on the screen. Six right answers win, then the hero feeds it. Three mistakes, and it throws the hero off and runs. The scene uses six camera shots, five Kimodo clips and the creature's own animations.
- **Growing up.** A hatchling starts with 35 percent of its inherited stats, grows for ten minutes of play time, and becomes a tame adult that can be ridden.
- **Noticing.** Enemies no longer see the player at once. A ring over the enemy fills while it notices the player, faster when the player is close, upright or running. It turns red when the fight starts.
- **Prone.** Z lies down and gets up again. The player crawls slowly and is hard to see.
- **Mission log filter.** The Quests tab has the buttons All, Active and Finished.

Found during this work:

1. **Knockdown chains.** Attacks do no damage while the player is a ragdoll. The next bite can land 0.02 to 0.13 seconds after the player stands up. A Ceratosaurus killed a player who did not move this way (up to 113 of 422 health per bite). **Fixed 2026-12-23:** the player cannot be hurt for 2.5 seconds after standing up. In a test with five bites in a row, no bite landed during the protection.
   - Doros do not cause this, because their bite does not knock down. In the ambush, three biting Doros still took a player who stood still from 422 health to 0 in about 8 seconds (32 to 36 health per bite). Tune this if the tutorial fight feels too hard.
2. `ACF_RecoverRagdoll_BP` logs "failed to play montage None", so the player had no get-up animation. **Fixed 2026-12-23:** the montage is assigned and plays.
   - **Creatures had a worse form of this. Fixed 2026-12-23.** ACF's ragdoll follows a bone named `Pelvis`, which the creature rigs do not have. After a heavy hit a Triceratops rose and spun like a helicopter (7.7 cm and 90 degrees per frame) and a Ceratosaurus sank through the ground. The creature Blueprints now name the right bone (`Root_M`, or `Root` for the Ceratosaurus and Korro), and hits no longer knock creatures down.
   - **Killed creatures stayed on their feet. Fixed 2026-12-23.** They had no death animation, so nothing happened and the Triceratops and Ceratosaurus stood there for good. They now fall as a ragdoll. The Ceratosaurus uses its own physics asset, `PHYS_Pangea_Ceratosaurus`, because the original made it sink into the ground.
3. ~~The Map tab of the in-game menu is a blank page.~~ Fixed 2026-12-23: `MapArea_Demo` covers 400 by 400 metres around the camp and shows a baked top-down picture. ACF ignores areas with priority 0, and it misses the area the player starts in, so `BP_Pangea_Player` selects that area half a second after it begins play. Bake the picture again when the terrain changes.
4. ~~Creature and egg icons on the stable page are blank. The axe icon is almost invisible.~~ Fixed 2026-12-23: 14 icons in `/Game/_Game/UI/Icons`, rendered from the real meshes. The parchments and the feathers share the bag icon, like their pickup mesh.
5. The orange office chair near the settlement is `SO_Chair`, a sit spot from the NPC routine test. It is not the settlement marker, as this list said before. It still needs a fitting mesh.

## Summary

- The tutorial chain and every side quest can be finished. One side-quest soft-lock was found and fixed.
- Before the audit no placed dinosaur could attack. Their stats were never initialised (50 health, 10 stamina) and an attack costs 32 stamina. This is fixed.
- Breeding failed in about half of all sessions, because both Triceratops in the stable could roll the same sex. This is fixed, together with three hatchling bugs.

## Tab 1: current mechanics

| Mechanic | Sheet | Found | Evidence | Notes and next step |
|---|---|---|---|---|
| Walk, crouch, crouch-walk | Yes | Yes | Played | Tutorial Move and Sneak steps. |
| Jump | Yes | Yes | Assets only | `GA_Pangea_Jump`. |
| Sprint | not listed | Yes | Played | Holding Shift before moving did nothing. Fixed. |
| Laying, laying-walk | No | Yes, new | Played | Z. The capsule shrinks to 34 cm and the hero crawls at 50 cm/s. An attack or a fall ends it. |
| Barrel roll | Yes | Yes | Played | Tutorial Roll step. |
| Inventory, taking items, equipping | Yes | Yes | Played | The first attack after equipping only draws the weapon. |
| Player attributes | Yes | Yes | Assets only | The Status tab was not opened. |
| Mounting | Yes | Yes | Played | Triceratops only since 2026-12-27; the Ceratosaurus can no longer be tamed. Holding Shift gallops: Triceratops reaches 1000 cm/s, the camera widens and the ground shakes with the steps. A quick tap on W no longer sprints. Dismounting beside a Triceratops trapped the player in the ground; fixed 2026-12-24. |
| Mounted combat | Yes | Yes | Played | Left mouse button: rider's melee weapon. Middle mouse button: Triceratops charge. Space triggers the bite. It was blocked by the stamina bug before. The bite stays in place without a target and turns smoothly to a set target. The HUD shows no mount health or stamina. |
| Companion combat | Critical, ongoing | Yes | Played | The command wheel gives attack, stay, follow and go-there orders. A tamed Korro attacked the Triceratops the player hit, and the Triceratops hit back. The target was switched to the enemy team by script, because wild dinosaurs are friendly (see design decisions). |
| Dealing and receiving damage | Yes | Yes | Played | |
| Healing over time (resting) | No | Yes, new | Played | Rest at the hearth. Restores health at once, not over time. |
| Melee basic | Yes | Yes | Played | |
| Ranged basic, melee block | Yes | Yes | Played | The bow hit a Triceratops for 107 critical damage. The shield stopped six Ceratosaurus bites at about 40 stamina each. A sword without a shield cannot block. |
| Healing ability, damage ability | Yes | Yes | Played | Keys 5 to 8: Fireball, Frostball, Bless (+100 health), Meteor. All cost mana. |
| Health bar, action bar | Yes | Yes | Played | |
| Player respawn | Critical, no | Minimal | Played | Death was a dead end. The player now respawns at the PlayerStart, or at an unlocked revival stone nearby. |
| Enemy health bar | No | Yes, new | Played | Appears on the first hit, hides on death. |
| Passive, aggressive, tamed NPCs | Yes | Yes | Played | |
| Roaming, enemy respawns, respawn areas | Yes | Yes | Assets only | |
| NPC attributes | Medium, no | Partly | Played | Each species now has its own attribute row. Values are placeholders. Watching an identified creature with the hunting sense shows its stats. |
| Spawning eggs when bred | High, no | Yes | Played | The stable spawns an egg. The egg mesh is a white cube. |
| Spawning eggs near wild parents, stealing eggs | High, no | Yes, new | Played | One Triceratops nest, raided once by a Ceratosaurus. |
| Incubation with attributes | Yes | Yes | Played | 5 seconds. Child health 450 from two 450 parents. |
| Befriending | Yes | Yes | Played | Two experiences: a timing minigame while feeding (Triceratops, Korro, Taco), and a struggle that the player has to win (Meddylos). |
| Breeding | Yes | Yes | Played | The page opens at the stable. The pairing was started by script. |
| Storing resources | Yes | Yes | Assets only | `BP_Pangea_MiningStockpile_HybridPrototype`, next to the better mine. |
| Upgrading buildings | Yes | Yes | Played | The Upgrade button raised level 0 to 1 and the Blacksmith vendor appeared. Both levels now cost resources and show a notification. |
| Settlement attributes | High, ongoing | Partly, new | Played | The page lists costs, the perk and the new facilities. No settlement statistics. |
| Mining site, carts | Yes | Prototype | Played | Unlocks at settlement level 2. Founding, upgrades 1 to 5, production, delivery, chest, losing and hiring miners, saving and loading work. The bodies are placeholders. Most assets carry a `_Test` suffix. |
| Resource nodes | High, no | Yes, new | Played | Spawners: three gathering areas, iron in the danger zone, two boulder fields. |
| Identifying creatures | High, ongoing | Yes, new | Played | Creatures tab, four species. |
| Tracking | Yes | Yes | Played | LearnToTrack quest. |
| Dialogue, quests | Yes | Yes | Played | |
| Quest branching | Low, no | Partly | Played | All 17 answers in 8 dialogues run to the end and set their flags. Four of them start a side quest. |
| Mission log | Low, no | Yes | Played | The Quests tab lists quests with their state and filters them by all, active and finished. |

## Tab 2: loops

| Loop | State |
|---|---|
| Spot, approach, attack, kill, loot | Works with Doros. Placed wild dinosaurs do not fight back. |
| Spot, sneak, tame | Works. Since 2026-12-29 the Triceratops is only raised from an egg. |
| Spot egg, sneak, take, run | Works. |
| Kill, experience, level, stats | Experience is granted, also for quests now. Level 2 gives a perk point and more strength. A message names the new level. |
| Loot, settlement, store, upgrade | Works for two levels. |
| Find mining site, unlock, upgrade | Prototype, played 2026-12-23. |
| Select two tamed, breed, incubate, hatch | Works. Since 2026-12-29 only tame, grown creatures can breed. |

## Tab 3: publisher vertical slice

| Requirement | State |
|---|---|
| Tame a creature and use it in combat and exploration | Ready to show |
| Breed creatures that inherit attributes | Ready to show |
| Stronger creature gives access to a dangerous region | Works: the miasma ring kills a player on foot, a mount crosses it |
| Mining site where a suitable creature improves productivity | Prototype, played 2026-12-24: a tamed creature in the mine raises the output |
| Production upgrades settlement and equipment | Works with gathered resources. Iron makes the blacksmith's Iron Sword |
| Show creature stats, so the player hunts better breeders | On the stable page. Wild creatures show them through the hunter senses once identified |
| Blacksmith unlock gives better items | Partly. Crafting an axe works. Item quality does not depend on the settlement |
| Events, for example a Cerato approaching a nest | Works: the nest raid, played twice |
| Experience for non-combat actions | Quests, identifying, taming, eggs and gathering |

## Tab 4: alpha

| Requirement | State |
|---|---|
| One polished region | Not judged here |
| Settlement with two different stages | Works |
| Five species, one of each type | Five: Triceratops, Ceratosaurus, Korro, Taco, Meddylos. Taco and Meddylos were added and played on 2026-12-23. They have single-colour placeholder skins, and Meddylos has no hit animation. Both can be identified since 2026-12-23. Doro has its own model since 2026-12-28; wild ones can be tamed, quest raiders cannot |
| Melee, ranged, mounted and companion combat | All four played |
| Two taming experiences | Built: crouched feedings with the timing minigame (played with Korro on 2026-12-24), **but only this one.** The second one was the Ceratosaurus, which cannot be tamed since 2026-12-27. All tameable species now use crouched feedings. Raising a stolen egg may count as the second one |
| One breeding cycle with inherited attributes | Works |
| Tracking, identification, discoveries | Tracking and identification work |
| Manual gathering and one automated mining site | Trees work. Mining is a prototype |
| One interconnected quest chain | Works |
| One multi-creature encounter | The Doro ambush |
| Character, creature and settlement upgrades | Creature upgrades: built and played 2026-12-23. A tamed creature gains experience from its own kills and shares its tamer's within 50 m. Every level adds one strength and one endurance, up to level 10; levels survive saving and loading. One constitution per level (more health) works too |

## Tutorial chain and branches

| Quest | Result |
|---|---|
| Tutorial, ClearTheArea, MeetTheElder | Played to completion |
| BuildPalisade | Played to completion, palisade reached 100% |
| LearnToTrack | Played to completion |
| Scared Woman, Feathers | Played to completion |
| Desperate Man, Headstones | Played to completion |
| Daughter, Herbal Remedy, Water Reeds | Played to completion |

All 17 dialogue answers were run by script on 2026-12-23. Lines were skipped, so timing and cameras of the alternative answers were not judged. Saving and loading with three active quests keeps the quests, the tracked quest, the completed steps and the items.

Since 2026-12-29 the side quests also have Persuasion and Intimidation answers, and `ScaredWomanDismissed`, `DesperateManHasAxe` and `FatherTreatment` have effects, see [Quests](quest-system.md). Played by script: hidden and shown answers, all six new answers, the flags, the greetings, saving and loading.

### Bugs fixed

| Problem | Fix | Checked |
|---|---|---|
| Side quests could lock up when the items were collected before the dialogue ended | `UPangeaItemCheckObjective` waits for the dialogue to end | Yes |
| Doros never attacked | Attack data, bite trace and montage | Yes |
| No placed dinosaur could attack | Attribute rows for Korro, Cerato and Triceratops | Yes |
| Cerato had no attack montage and a plain AI controller | Assigned both | Partly. A scripted bite hit for 74 at 230 cm and missed at 300 cm. The AI choosing to attack was not observed |
| Triceratops attack passed over the player | Added a head trace | Yes |
| ClearDoros could not finish when Doros fled | Fled Doros count | Yes |
| Death was a dead end | Respawn at the PlayerStart | Yes |
| Shift held before moving did not sprint | The sprint request is queued | Yes, 500 to 650 cm/s |
| Both Triceratops in the stable could be the same sex | Actor tags `Pangea.Male` and `Pangea.Female`, read by `BP_Pangea_Triceratops` | Yes |
| Hatchlings froze in mid-air without AI | Spawned hatchlings get a controller, and the egg is placed on the ground | Yes |
| Child health was limited to 50 | Limit raised to 1000 in `CD_Triceratops` | Yes, 450 |
| Health bars said "ACF Dude" | Names set for all dinosaurs | Yes |
| Debug lines and text on screen | Turned off | Yes |
| Camera is pulled into large creatures | Creature bodies ignore the camera channel | In the build, not checked in play |
| The daughter's bindings had no effect | They speed up the palisade by 1.5 | No |

### Feel improvements added

- Camera shake when the player hits and is hit. The events are connected; the shake was not judged by eye.
- Health bars on damaged creatures. Doros have 100 health and die in two axe hits.
- Quest completion: sound, notification and 50 experience.
- Taming success: sound and particle effect. The particle was confirmed; the sound was not heard or measured.
- Korro bite and hit reactions, and hit and flee reactions for the other species.

### Problems left open

1. ~~The day cycle takes about five minutes, so many dialogues play at night and are almost black.~~ Fixed 2026-12-23: a day takes one hour and starts at 08:00, and the moon is three times brighter. A dialogue at 02:00 is readable.
2. NPCs are grey mannequins without voice audio.
3. ~~Quest marker icons float over dialogue shots.~~ Fixed 2026-12-23: they hide during a dialogue.
4. Four quests start at the same moment without a notice for each.
5. Searching for the axe is instant. ~~Chopping has no wood chips and no "1 of 3" progress.~~ Fixed 2026-12-23: `NS_Pangea_WoodChips` plays on every hit and a message shows the progress. `Content/StylisedCombatFX` is missing, so the barrel effect drew black squares and was removed from the tree.
6. ~~The prompt stays on "Tame" after a successful tame.~~ Fixed 2026-12-23.
7. ~~The Desperate Man's help has no effect.~~ Fixed 2026-12-29: he gives 2 timber when the shrine is finished. After the palisade is built they are only spare material.
8. ~~Respawn does not use the discovered shrine.~~ Fixed 2026-12-23.
9. ~~The stable's breeding zone is drawn as a red wire box.~~ Fixed 2026-12-23.
10. The village prompt says "Upgrade Village 2".
11. "ACF Sword" still has its sample name and an almost invisible icon. The Pangea weapons have their own icons.
12. Large creatures use a round capsule that keeps the player away from their flanks. Measured distance from the closest standing spot to the body: up to 135 cm for the Triceratops and 95 cm for the Cerato. Side attacks may miss.
13. `BP_Pangea_Triceratops4` had no AI controller class. Fixed 2026-12-23. Removed from the level with `BP_Pangea_Triceratops3` on 2026-12-29.
14. World state is not reset by New Game, and searched areas and felled trees are not saved. **Fixed 2026-12-23 and played.** A colourful feather left at a felled tree is still not saved.
15. Loading a save while a tutorial or story voice-over plays crashed the Editor. ACF keeps these dialogues and their timer alive across levels, but not their speakers. The quest module now stops them when a level unloads. **Fixed 2026-12-23 and played:** loading a save and stopping Play during a voice-over both work.
16. All miners stand and slide in the A-pose, so `Pangea.ACF.Mining.RoleLocomotionAndStationAnimationInPIE` fails correctly. The taming game feature loads `ACF_SimpleTemplate_ABP` before ACF's `AscentEditor` module exists. The graph then loses its `ACF_LookAtTarget` node and outputs the reference pose. ACF's horse and wyvern use the same template. `PangeaEditor` now loads `AscentEditor` first. **Fixed 2026-12-23 and played:** miners walk and work, and the test passes. `RemotePresentationInPIE` failed for another reason (ACF 4.6 skips poses off camera) and passes since the test forces the pose update.
17. Loading a save with a staffed mine crashed the game ("Cannot generate unique name for `BP_MiningWorkerActor_Test_C_0`"). The save system restored the miners and the site spawned them again. The site's crew is now left out of saves. `ACFCharacterBP` ignores `SetIgnoredBySaveSystem`, so the three crew Blueprints override `ShouldBeIgnored`. **Fixed 2026-12-23 and played** with a level 5 mine. Saves made with miners before the fix may still crash.
18. The better mine at (-7000, 6500) was open from the start. **Changed 2026-12-23 and played:** it unlocks at settlement level 2 and the old `BP_MiningDiscoveryNode_Test` is removed from SC_Demo. The old `BP_SettlementStockpile` is removed too.
19. Saving while riding loses the state of the mount. ACF skips pawns that a player controls, so the mount is not in the save. A placed creature returns to its original state, and a hidden copy of the player appears. Items of the player survive. **Fixed 2026-12-23 and played** (`UPangeaSaveGame`): after loading, the player stands next to the mount and the mount keeps its state.
20. Killed creatures are alive again after loading. Their bodies vanish after 6 seconds, so the save does not contain them and the map places them again. `bDestroyIfMissingInSave` on their save component fixes this, but it also deletes a mount that was ridden during the save. **Fixed 2026-12-23 and played:** problem 19 is fixed and the setting is on for every creature. Limit: a creature in a World Partition cell that is unloaded during the save and loaded during the load would also vanish. SC_Demo keeps all cells loaded.
21. The player lost all weapons and the shield on death. The equipment component of `BP_Pangea_Player` destroyed them. **Fixed 2026-12-23 and played:** they survive the respawn.
22. Ceratosaurus bites could not be blocked and threw the player down for 7 seconds. The bite now uses normal impact damage. **Fixed 2026-12-23 and played.** Every bite now lands: a player who stands still dies in about 9 seconds (six bites, 422 health). The Triceratops charge stays unblockable.
23. The player could not get a bow, arrows or a shield. **Fixed 2026-12-23 and played:** the blacksmith makes a shield (4 branches, 4 stone), a hunting bow (5 branches) and 10 arrows (1 branch, 1 stone).
24. ~~Levelling up shows no message.~~ Fixed 2026-12-23: a message names the new level and the perk point.
25. When a mount died under its rider, the game revived the mount instead of the player and the player could not act any more. **Fixed 2026-12-23 and played:** the rider lands on foot next to the dead mount and keeps control. Dying on foot still respawns at the shrine.
26. Experience for a finished quest went to the mount when the player was riding. **Fixed 2026-12-23 and played:** it goes to the rider, and the mount gets its share as a tamed creature.
27. A rider takes no damage while mounted; only the mount does. If something still kills the rider in the saddle, the player does not respawn (seen only with a script). A tamed creature without a rider did not fight back when a Ceratosaurus bit it.

28. Dinosaur feet slid over the ground, because the movement speeds were much higher than the steps in the animations. **Fixed 2026-12-24 and played:** see the speed table below. The Triceratops run still slides a little, because its feet move at different speeds inside the clip.
29. Saving while an egg was incubating crashed the game, because the egg read a timer on the save thread of ACF. **Fixed 2026-12-29 and played:** the egg, its remaining time and the cooldown of the parents survive saving and loading, and the egg hatches afterwards.

## Creature speeds

Walk, jog and sprint in cm/s. The animation play rate follows the speed. The player sprints at 650.

| Creature | Before | Since 2026-12-24 |
|---|---|---|
| Triceratops | 400 / 1000 / 1600 | 190 / 680 / 1000 |
| Triceratops hatchling | 400 / 1000 / 1600 | 60 / 270 / 420 |
| Ceratosaurus | not recorded | 240 / 720 / 1100 |
| Korro | not recorded | 180 / 620 / 950 |
| Taco, Meddylos | 120 / 420 / 600 | unchanged |

Bodies tilt with the slope. Dead bodies do not.

## Work animations

Tree chopping, stone and iron mining, and the strike, pick-up and drop of the miners use Kimodo clips since 2026-12-24. Stone needs 3 swings (was 5) and iron 4 (was 6), because each swing takes longer. There is no pickaxe model, so mining is done with empty hands.

## Design decisions needed

- `DA_PangeaTeamConfig` makes dinosaurs friendly to heroes. Wild dinosaurs therefore only fight when they are provoked. The Ceratosaurus is the exception since 2026-12-23: it is on `Teams.Enemies` and attacks the player on sight. It cannot be tamed since 2026-12-27.
- Species attributes are placeholder balance: Triceratops 450 health, Cerato 788, Korro 175. On 2026-12-28 the Constitution of Cerato (25.76) and Korro (8.125) was raised, because both had half of that health in play. A creature initialized twice, like the Doros of an ACF spawner, gets double health and stamina. A hatchling starts with 35 percent of its inherited health since 2026-12-27.

## Ranked backlog

Items 1 to 7 and resting from the first version of this list are done.

1. ~~Protection after a knockdown.~~ Done 2026-12-23.
2. ~~Region that needs a stronger creature.~~ Done 2026-12-23.
3. ~~Ceratosaurus event at the nest.~~ Done 2026-12-23.
4. ~~Blacksmith recipes~~ Done 2026-12-23: at settlement level 2 the blacksmith offers an Iron Sword (50 damage) for 4 metal and 2 branches.
5. ~~Icons.~~ Done 2026-12-23. **Villager bodies.**
6. ~~Revival stones.~~ Done 2026-12-23.
7. ~~Mission log filter, prone stance.~~ Done 2026-12-27.

## Test method note

The Editor ran at about 3 frames per second in the background. At that rate, weapon traces skip over targets. Combat checks were repeated at 0.1 time dilation, which gives about 30 simulated frames per second.
