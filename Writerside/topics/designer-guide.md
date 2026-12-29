# Where do I change it?

Every number a designer needs is in one of three places. Nothing here needs code.

| What you want to change | Where | Works |
|---|---|---|
| **One species** (stats, attacks, taming, food, senses, breeding, growth, log entry) | Its creature definition, `DA_Pangea_*` in `/Game/_Game/Characters/Dinosaurs/` | Next time the creature spawns |
| **A rule for the whole game** (how far orders reach, what a point of Persuasion does, how loud a step is) | **Edit > Project Settings > Pangea** | At once, also while the game runs in the Editor |
| **One thing in the world** (a tree, a boulder, a mine, a search spot, a spawner) | Its own asset or the actor in the level | Next start |

Every value has a tooltip that says what it does in the game. The arrow next to a changed value sets it back.

## Rules of the whole game

Project Settings > Pangea has one page per topic. The values are saved in `Config/DefaultGame.ini`, so submit that file.

| Page | Holds |
|---|---|
| Stats and Skills | Skill points per level, start values, and what one point does: taming, loot, tracking, stealth, intimidation, running, husbandry |
| Stealth and Noise | Speeds that count as walking or running, how well a crouching or lying player hides, how far steps, chopping, smashing and fights are heard |
| Companions | Reach of orders, catching up, going down and reviving, affection |
| Creature Senses | Sight, hearing, scent, wind, darkness, fear. What one species can sense is in its definition |
| Taming | How a round gets harder with every hit |
| Tracking | Highest skill, when scents become visible, how tracks fade, bait |
| Breeding | How strongly young take after a parent, how much they vary |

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
| Make a boulder easier to break or its pieces fly further | `BP_Pangea_*Boulder` > Pangea > Boulder |
| Change the charge of the Triceratops | `GA_Pangea_Charge` > Pangea > Charge |
| Change how far from a mine a creature can be assigned | The mining site definition > Mining > Creature > *Creature Assign Range* |
| Show a dialogue answer only to a persuasive player | The arrow that leads to the answer > *Activation Conditions* > **Pangea Stat**. Not on the answer itself: ACF ignores conditions there |
| Change what a persuaded or threatened villager hands over | The answer > *Activation Actions* > `ACF_AddItemToLocalPlayer_BP`, see [Quests](quest-system.md) |

## For programmers

A new number goes to the narrowest of these places: the definition fragment of the species, a `UPROPERTY` of the asset, or a settings class (`UDeveloperSettings`, `Config = Game, DefaultConfig`, category *Pangea*) when it is the same for everybody. Read settings with `GetDefault<UPangea...Settings>()` where the number is used and do not cache it, so a change works at once. Constants that only make the code work (trace offsets, timer steps, dead zones) stay in the code.
