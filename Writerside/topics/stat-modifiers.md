# Stat modifiers

One rule for every bonus in the game: **a bonus is a point in an attribute, and a gameplay effect gives the point.** The feature that uses the bonus reads the attribute. It never asks whether the point came from a companion, a skill, a sword or a meal, so new sources need no code.

## The attributes

A new player starts with Persuasion 10, Dexterity 10 and Intelligence 24, and with 0 in the rest. With these start values everything works at its normal strength. All numbers below are in *Project Settings > Pangea > Stats and Skills*.

| Attribute of `UPangeaAttributeSet` | One point does | Given by now |
|---|---|---|
| `Persuasion` | Taming rounds 1 percent easier: wider calm zone, more time to answer a pull. Also 0.8 intimidation | Start table, skills |
| `Taming` | The same for taming, without the intimidation | Skills |
| `LargeTaming` | One more mistake is forgiven in a taming round with a large creature (`bLargeCreature` in its taming fragment). **Has no effect today:** the Triceratops is the only large creature, and since 2026-12-29 it is only raised from an egg | Taco, while it is with the player |
| `Looting` | One more roll for loot, and the best roll counts. Search spots: 70 percent becomes 91 percent. Harvesting: the higher of two yields | Meddylos, while it is with the player |
| `Tracking` | 10 points count as one level of the practiced tracking skill | Skills |
| `Stealth` | Creatures notice the player 1 percent slower, down to 40 percent of the normal speed | Nothing yet |
| `Intimidation` | Creatures fear the player 2 percent more, up to twice the normal fear | Skills |
| `Running` | Jogging and sprinting 0.5 percent faster | Skills |
| `Husbandry` | Eggs hatch and young creatures grow 1 percent faster | Nothing yet |

Two attributes of ACF do more than in ACF, counted from their start value:

- **Intelligence:** 20 points are one more roll for loot, one point is half a point of stealth and 0.2 intimidation.
- **Dexterity** (agility in the design documents): one point is half a point of stealth.

The instinct of a creature is its own Intelligence. It cancels the Persuasion and Taming points of the player, so a clever creature stays hard to tame.

`UPangeaStatLibrary` turns the attributes into results, for example `GetTamingEase` or `GetLootRolls`. Every feature asks it and holds no formula of its own.

## What "+1" means

On the story board, +1 means a better chance of a good result for the player. In the game it is one point in `LargeTaming` or `Looting`.

A companion helps while it is tame, on its feet, not at work in a mine and within 80 m (*Companions > Command Range*). A [downed companion](taming-system.md#downed-companions) gives nothing. Two companions of the same kind count once. The companion list on the HUD shows the bonus, and a message appears when it changed a result.

## Skill tree

The player has one tree, `DA_Pangea_SkillTree_Survival`, built from the draft in the design documents: 28 skills, five of them open from the start at the bottom. `UPangeaSkillTreeComponent` differs from ACF in three ways: one learned skill below is enough to learn the next one, every new level gives a skill point, and learned skills work again after loading. A new player has 2 points.

Open it with K, or with the *Skills* tab of the in-game menu (I). A gamepad has no button of its own for it and uses the tab. The K page pauses the game, the menu does not. The tab hides the row with the names of the trees, because there is only one: show it again in `WBP_Pangea_InGameMenu` when class trees are added.

Locked skills stay visible, so players can plan a path. The page tints learned skills gold, shows skills that can be learned next at full brightness and dims the rest. The three colors are `LearnedColor`, `OpenColor` and `LockedColor` in the class defaults of `WBP_Pangea_SkillTrees`; alpha 0 in `LockedColor` makes locked skills invisible.

Each skill gives a gameplay effect, `GE_Pangea_Skill_*`, in `/Game/_Game/Core/Skills/`.

- The numbers are those of the draft. They were never balanced: with all 28 skills the player has 1165 health instead of 422 and four times the melee damage.
- Crushing Hit, Aimed Shot, Agile Reposition, Open Defense and Chance Shot are abilities in the draft and do not exist. They give a small bonus for now, and their text says so.
- ACF has one critical chance for melee and ranged attacks and no ranged avoidance. The skills for them use the critical chance and the physical defense.
- How Strength, Constitution and the other primary attributes turn into health, damage, stamina and poise is in the curve table `CT_Pangea_AttributeScaling`, for the player and all dinosaurs. It is a copy of `ACFAttributeScalingTable` with one corrected value: poise at 25 Constitution is 65, not 7. People other than the player still use the table of ACF.
- No skill gives Stealth or Husbandry, because the draft has none.
- The class trees (Warrior, Barbarian) are not built.

## Add a bonus

1. Create a gameplay effect with the duration *Infinite* and a modifier *Add (Base)* on the attribute.
2. Give it to the player:
   - **Companion:** `CompanionEffect` and `CompanionEffectText` in its creature definition.
   - **Skill:** `GameplayEffect` of the skill node.
   - **Equipment:** `AttributeModifier` of the item, with the type *Gameplay Effect*.
   - **Food or potion:** the gameplay effects of the consumable, with a duration.

Read it with `UPangeaProgressionLibrary::GetBonus(Character, Attribute)` in C++ or Blueprint. Add a new attribute to `UPangeaAttributeSet` only together with the feature that reads it. Do not add these attributes to `DT_Pangea_SerializableAttributes`: every character saves that table, and only the player has these attributes, so each save would report an error. They do not need it, because effects are given again after loading.

## Ask for a stat in a quest or dialogue

Add the condition **Pangea Stat** (`UPangeaStatCondition`) and choose the stat and the points it needs. In a dialogue it goes on the arrow that leads to the answer, because ACF ignores conditions on the answer itself. An answer that is out of reach is not shown. Intimidation there also counts the harsh answers of the side quests (`Pangea.WorldState.Intimidation`). The three side quests use it, see [Quests](quest-system.md).

## What changes numbers today

| Number | Changed by | Follows the rule |
|---|---|---|
| Strength, Endurance, Constitution, Dexterity, Intelligence | Level perks, quest rewards (`UPangeaGrantPrimaryAttributeAction`), equipment, creature levels, inheritance in breeding | Yes |
| Health, stamina, melee and ranged damage | Calculated from the primary attributes, plus equipment | Yes |
| Large creature taming, looting | Companions; Intelligence for looting | Yes |
| Taming, stealth, intimidation, running, breeding time | Attributes, see above | Yes |
| Tracking skill | Tracking deeds, stored in the world state, plus the attribute `Tracking` | Partly |
| Reveal radius of the hunter senses | Can read an attribute (`bUseStatModifiedRevealRadius`), switched off | Prepared |
| Mine output | Upgrades, strength of the assigned creature | Partly: it reads the creature's strength |
| Noise, scent, harvest swings, building costs | Fixed values in the project settings and assets | No |
| Skill tree | Effects on all attributes | Yes |

## Fit with the design documents

Source: the game design document and its annex "Attributes, Skills Tree and Combat System". They are older than the current action combat, so parts of them no longer match the game.

| Design document | In the game today | Difference |
|---|---|---|
| Strength, Endurance | The same names in ACF | None |
| Agility | ACF calls it Dexterity | Name only |
| Intelligence: gathering, crafting, stealth, hidden dialogue choices | Gathering, stealth and the dialogue condition | Nothing for crafting |
| **Persuasion: base of taming, trade, reactions of people** | Taming, and the dialogue condition | No effect on trade prices |
| Instinct: replaces Intelligence and Persuasion for creatures, makes them harder to tame | The Intelligence of the creature | None |
| Health = Endurance × 3 | ACF: health comes from Constitution, a fifth attribute the documents do not have | Conflict; changing it touches every creature |
| Intimidation = Persuasion × 0.8 + Intelligence × 0.2 | The same formula; harsh story answers add to it in conditions | None |
| Success = attribute + buffs + dice roll against a difficulty | Timing minigames, chances and fixed values | A bonus point already acts as the "buff" part |
| Hit grades and evasion rolls | ACF action combat with hitboxes | The dice combat was dropped (decision of 2026-12-28) |
| Common Survival tree, then a class tree (Dawn: Warrior and Barbarian) | The Survival tree | Class trees are missing |

A companion that gives a bonus is part of the documents too ("companions and familiars give buffs"), so the +1 rule fits them.

A creature that falls follows the documents as well: it loses experience and affection and can be [revived on the spot](taming-system.md#downed-companions). Only the revival at a stable for money is missing.
