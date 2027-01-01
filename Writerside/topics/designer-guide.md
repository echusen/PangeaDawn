# Where do I change it?

Every number a designer needs is in one of three places. Nothing here needs code.

| What you want to change | Where | Works |
|---|---|---|
| **One species** (stats, attacks, taming, food, senses, breeding, growth, log entry) | Its creature definition, `DA_Pangea_*` in `/Game/_Game/Characters/Dinosaurs/` | Next time the creature spawns |
| **A rule for the whole game** (how far orders reach, what a point of Persuasion does, how loud a step is) | **Edit > Project Settings > Pangea** | At once, also while the game runs in the Editor |
| **One thing in the world** (a tree, a boulder, a mine, a search spot, a spawner) | Its own asset or the actor in the level | Next start |

Every value has a tooltip that says what it does in the game. The arrow next to a changed value sets it back.

## Make something new: the Pangea menu

The menu bar of the level editor has a **Pangea** menu. It copies something that works already, so you only set what is different. Stop the game before you use it.

| Entry | Does |
|---|---|
| New Creature | Five pages: start, body, animation, behaviour, create |
| New From Template | Copies a quest, dialogue, person, item, recipe, resource, nest, mine, building or effect under a new name |
| Place In Level | Places a creature, person, resource, pickup, quest spot, mine, building and more where the level view looks |
| Remove Content | Takes back something the menu made, with everything that belongs to it |
| Check All Content | Lists setup mistakes of creatures, quests, dialogues and the open level in the Message Log |
| Creature Balance | Shows the numbers of all creatures side by side, and changes them |

### New Creature

1. **Start:** pick a creature of about the same size and temper, and give the new one a name.
2. **Body:** keep the body and change its materials for a variant, or pick another model. Capsule and bones are filled in: check them.
3. **Animation:** only for a model with another skeleton. The clips are found by their names. Idle and walk are required. Without a run it walks faster, without a hit it does not flinch, without a death it falls as a ragdoll.
4. **Behaviour:** temper, taming, attributes, bite damage, speeds and the text of the creature log.
5. **Create:** shows what is missing. Then press *Create*. The page after that places the creature.

The new assets are in `/Game/Yarin/<Name>`. The menu also adds the attribute row, the story flag and the entry in the creature log, so submit `DT_Pangea_CreatureAttributes`, `BPC_Pangea_CreatureLog` and `Config/DefaultGameplayTags.ini` too.

Check these by hand afterwards:

- The moment the bite lands, in the new attack montage.
- Sliding feet, in the new blend space.
- The food it wants, in the taming fragment.
- The seat of the rider, in the new Blueprint.
- Breeding: the new creature has none. Use *New From Template > Breeding Set* to add it.

ACF gives the members of a group twice the health and stamina of a placed creature.

### New From Template

Pick what to make, then a template. The list only shows assets that fit. The page after *Create* says what is left to do.

| Kind | Makes | You still do |
|---|---|---|
| Resource Node | Blueprint and harvest definition | Tool, yield, mesh |
| Wild Nest | A nest | Pick the egg |
| Breeding Set | The young, the egg and the nest of a creature that cannot breed yet, and its attribute row. The creature itself gets a breeding fragment | Check size and values |
| Item | An item | Name, icon, mesh, text |
| Recipe | A recipe | Items; add it to the crafting component of `BP_Pangea_Blacksmith` |
| Skill Effect, Companion Bonus | A gameplay effect | Attribute and amount; add it to the skill tree or to a creature definition |
| Villager | Data of a person and the tag `Character.<Name>` | Name and look |
| Dialogue, Bark | A conversation or a line | Text and speakers; add it to a person or a quest |
| Quest | A quest with its own tags `Quest.<Name>.*` and its row in `DT_Pangea_Quests` | Texts, targets, conditions, actions |
| Construction Site, Inspect Spot | A Blueprint with story flags of its own | Meshes, times, found item |
| Mining Site | The discovery and its site definition | Levels, costs, output |
| Facility | Buildings with the tag `Village.Facility.<Name>` | Build it; add it to `BUD_Village` |

A copied quest still has the targets, rewards and story flags of its template. Check every node before you start it.

New tags are written to `Config/DefaultGameplayTags.ini`, so submit that file too.

### Place In Level

- A **facility** is attached to the village of the level. Without a village it is refused.
- A **mining site** delivers to the stockpile of the level. Without a stockpile the menu tells you to place one.
- A **villager** gets the tag `Character.<Name>` when it exists, so quests and dialogues find it.
- An **item pickup** shows the world mesh of its item.
- A **search area**, a **track trail** and a **nest raid** need a few settings on the placed actor. The message names them.

Not in the menu: skill tree nodes, village levels, search groups and the village itself. Edit those in their own assets.

### Remove Content

Pick what to remove. The page lists everything that goes: assets, table rows, the creature log entry and gameplay tags. Press *Remove...* and confirm.

- It is refused while something still uses it: a placed actor, a spawner, or a dialogue that names the gameplay tag of a quest. The page tells what uses what. Delete a placed actor and **save the level** first.
- For a **breeding set**, pick the young creature. Young, egg and nest go; the adult stays and cannot breed any more.
- Parts that another creature shares stay. Models, textures and animations always stay.
- A copy of the files is kept in `Saved/Yarin/Backup/removed`. Submit the changed tables and `Config/DefaultGameplayTags.ini` afterwards.

### Check All Content

Changes nothing. Click the name in a message to go to the asset or actor. It finds:

- creatures with missing bones, montages or damage traces
- quests that share a tag or a step id, or have no row in `DT_Pangea_Quests`
- dialogue answers with conditions, which ACF ignores there. Put them on the arrow that leads to the answer
- items, recipes, dialogues and creatures that nothing uses
- pickups without a mesh, things that hang more than 3 m above the ground, and actors in no World Outliner folder
- assets that only code names, which the packaged game would miss

Only the loaded part of the level is checked. Load the whole level for a full check.

### Creature Balance

One row per creature. Blue is less than half, orange more than twice the middle of the column. Click a heading to sort and a name to open the creature. Nothing is saved until you press *Save*. Stop the game before you change a value.

- **Health** comes from *Constitution*, so change that.
- Two dots mean that another creature shares the value. The tooltip names it.
- **Grown size** of a young one should be its final size divided by its birth size. Too small, and it jumps when it grows up. New breeding sets get the right value.

## Test faster: the Dev Menu

Start the game in the Editor and press **F7**, or open **Pangea Dev Menu** from the Tools menu. It is not part of the packaged game.

- **Test setups:** **Taming**, **Hunt**, **Riding** and **Breeding** put you into that situation. Stand in the open and off your mount first. Each press spawns new creatures; *Breeding* takes you to the stable.
- **Player:** god mode, endless stamina, unnoticed, level up, skill points, currency, stats, fly. To travel, pick a creature, person or place of the level and press **Go to place**; it also works for places that are not loaded yet.
- **Selected character:** look at a creature or person in the game, then tame, provoke, heal, bring, kill or remove it. **Keep selected** holds on to it while you look elsewhere. **Suspicious**, **Scared** and **Forget me** change what a wild creature thinks of you. The text shows what a creature senses.
- **Creatures, items, quests, story flags:** pick one from the list, then spawn, give, start, complete or set it.
- **World:** game speed, time of day, shade, wind, mining, and a save slot of its own.
- **Debug views:** what creatures believe, how far they [see, hear and smell](creature-senses.md#see-the-ranges) and what they look at, attack traces, AI, navigation, collision, frame rate.

God mode and the other player and creature checkboxes switch off when the play session ends. The debug views that are console settings and **Always in the shade** stay on until you clear them. The shortcut can be changed in Editor Preferences > Keyboard Shortcuts.

## Rules of the whole game

Project Settings > Pangea has one page per topic. The values are saved in `Config/DefaultGame.ini`, so submit that file.

| Page | Holds |
|---|---|
| Stats and Skills | Skill points per level, start values, and what one point does: taming, loot, tracking, stealth, intimidation, running, husbandry |
| Stealth and Noise | Speeds that count as walking or running, how well a crouching or lying player hides, how far steps, chopping, smashing and fights are heard |
| Companions | Reach of orders, catching up, going down and reviving, affection, stable levels: places and costs |
| Creature Senses | Sight, head turning, hearing, scent, wind and how plants show it, darkness, fear. What one species can sense is in its definition |
| Taming | How a round gets harder with every hit |
| Tracking | Highest skill, when scents become visible, how tracks fade, bait |
| Breeding | How strongly young take after a parent, how much they vary, how often a creature at the stable walks to another spot |
| Mining | How a convoy walks: distances, turning circle, places of the escorts, pace. How close the player must be to a mine and its chest. All texts of the mines |

## I want to ...

| Change | Go to |
|---|---|
| Make one creature easier to tame | Creature definition > taming fragment > *Calm Zone Size*, *Hits Needed*, *Mistakes Allowed* |
| Make taming easier for skilled players | Stats and Skills > *Taming Ease Per Point* |
| Change what a skill gives | The gameplay effect of the skill, `GE_Pangea_Skill_*` in `/Game/_Game/Core/Skills/` |
| Move, add or link skills | The skill tree `DA_Pangea_SkillTree_Survival` in the same folder. The screen in the game shows the nodes where they are in the graph |
| Change the cost of a skill or the level it needs | Its node in the skill tree |
| Give more skill points | Stats and Skills > *Skill Points Per Level* |
| Change the attributes of a new player | The start tables on the ability system component of `BP_Pangea_Player`. Set the same number under Stats and Skills > *Start Values* |
| Change how much health, damage, stamina or poise an attribute gives | The curves in `CT_Pangea_AttributeScaling`, `/Game/_Game/Core/Attributes/`. They count for the player and all dinosaurs |
| Make a companion give a bonus | Creature definition > *Companion Effect*, see [Stat modifiers](stat-modifiers.md) |
| Leave a fallen companion on the ground longer | Companions > *Collapse Seconds* |
| Change what revives it on the spot | Companions > *Revive Item*, *Revive Item Count*, *Revive Item Health* |
| Make steps quieter | Stealth and Noise |
| Make creatures notice the player faster or slower | Creature Senses: Creature Notice Speed, Expected Notice Bonus |
| Change how far and how fast creatures turn their heads to the player | Creature Senses: Max Head Turn, Max Head Tilt, Head Turn Seconds |
| Change how long a calm creature looks up | `GlanceSeconds` in the Senses fragment of its definition |
| Make a boulder easier to break or its pieces fly further | `BP_Pangea_*Boulder` > Pangea > Boulder |
| Change the size of the stable, or move its gate | Select the stable in the level and use the scale tool, or Stable > *Stable Size*, *Gate Position*. See [Breeding](breeding-system.md#the-stable-in-the-level) |
| Change how many creatures travel along or fit at the stable, or what an upgrade costs | Companions > *Stable Levels* |
| Make creatures of the stable more or less watchful while they are outside the yard | Companions > *Stable Guard Distance* |
| Make the gate of the stable open earlier or swing slower | Select the stable > *Gate Open Distance*, *Gate Swing Seconds* |
| Let players ride a species | See [Mounts](dinosaur-ai.md#mounts-and-charge) |
| Make a species tameable only from an egg | Creature definition > taming fragment > *Only Raised* |
| Change how long an egg takes, or the wait after breeding | Creature definition > breeding fragment |
| Change the charge of the Triceratops | `GA_Pangea_Charge` > Pangea > Charge |
| Change how far from a mine a creature can be assigned | The mining site definition > Mining > Creature > *Creature Assign Range* |
| Change output, crew size, costs, shipments or travel speed of a mine level | The mining site definition > *Levels* |
| Change what a mine, its chest or the stockpile says | Mining > *Texts*: signs, prompts and menus. Keep the words in curly brackets, such as `{Level}`; the game fills them in, and the tooltip lists the ones a text can use. The prompt of an undiscovered mine is *Interaction Text* in the discovery Blueprint |
| Move the places where miners, guards and the convoy stand | The markers in the mine Blueprint (`WorkerRouteA_*`, `GuardRouteA_*`, `CourierRouteA`, `SiteChestMarker`), and the slots of `SO_MiningWorker_Test` and `SO_MiningGuard_Test` for the second stop and the direction they face |
| Move the place where a convoy unloads | *Courier Unload Marker* in the stockpile Blueprint |
| Fit another cart behind the draft animal | Mine Blueprint > convoy component > *Draft Cart Relative Transform*: X is the length of the tow, Z the height |
| Show a dialogue answer only to a persuasive player | The arrow that leads to the answer > *Activation Conditions* > **Pangea Stat**. Not on the answer itself: ACF ignores conditions there |
| Change what a persuaded or threatened villager hands over | The answer > *Activation Actions* > `ACF_AddItemToLocalPlayer_BP`, see [Quests](quest-system.md) |

## For programmers

A new number goes to the narrowest of these places: the definition fragment of the species, a `UPROPERTY` of the asset, or a settings class (`UDeveloperSettings`, `Config = Game, DefaultConfig`, category *Pangea*) when it is the same for everybody. Read settings with `GetDefault<UPangea...Settings>()` where the number is used and do not cache it, so a change works at once. Constants that only make the code work (trace offsets, timer steps, dead zones) stay in the code.
