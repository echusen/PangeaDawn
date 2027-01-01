# Demo Gaps

Compared on 2026-12-29: the design documents against `/Game/Maps/SC_Demo` and the assets in `/Game/_Game`.
Sources: the GDD, and its annexes Rank 0, Items and Crafting, Player Classes, Attributes, and Beyond Extinction, plus the team spreadsheet.
Rank 0 is the only document that describes the demo itself, so it decides the order here.
The reviewed GDD arrived on 2026-12-29. Its annexes are unchanged. Only two passages differ: a fallen creature of any type can be revived with herbs where it fell, and a stable can revive creatures for a higher cost. The first works in the game (3 herbs); the second is in group 3.

"Missing" means that no asset or class for it exists. Everything named as present is in the [audit](mechanics-audit.md) with the date it was played.

## Decide first: which creatures

Rank 0 and the game contradict each other. Decided on 2026-12-29: Korro can be ridden, and the Triceratops stays a mount that comes from an egg.

| Creature | Rank 0, demo | Game today |
|---|---|---|
| Korro | Tameable. The only mount | Tameable. **Can be ridden since 2026-12-29**; the first mount a player gets |
| Taco | Tameable familiar | The same |
| Triceratops | Enemy. Not tameable, not rideable | Wild ones are not tameable. Raised from a stolen egg it is the second mount, breeds, charges, crosses the miasma |
| Ceratosaurus | Enemy, not tameable | The same |
| Meddylos, wild Doro | Not listed. "Companion: none for the demo" | Tameable companions |
| Caudy | Roams the camp and flees from the player | Missing |

The publisher sheet and the story board are newer than Rank 0 in places. The publisher asks for a creature that opens a dangerous region and for one that helps in the mine. The board has the Meddylos taming. In the game the Triceratops does the first and is the best at the second. Following Rank 0 therefore also means giving those jobs to Korro, or dropping them.

Rank 0 also contradicts itself: it asks for a breeding area ("only demo") but allows no farm animals, and only Triceratops has breeding data.
The reviewed GDD does not settle this: it names the Triceratops as an example of a companion that is also a mount, and refers to Rank 0 for the demo. The proposal under [Stable and breeding area](#stable-and-breeding-area) satisfies most of both.

## Stable and breeding area

Checked on 2026-12-29 against the reviewed GDD (chapters 10.7, 13, 14, 15 and 18), Rank 0 and SC_Demo.

**Works and was played:** steal an egg, the parents attack, a Ceratosaurus raids the nest, carry the egg to the stable, incubate, hatch, grow up into a tame adult, breed a pair with inherited stats and colors, send creatures to the stable and take them along, upgrade the stable, saving.

**Missing or different:**

| Item | Documents | Game today |
|---|---|---|
| The place | A breeding area in the camp | **Done 2026-12-29:** a fenced yard with a gate, a sign, a nest and a stand to use it |
| How the player gets there | Upgradable, like the other buildings | Open from the first minute. **Changed 2026-12-29:** three stable levels, paid with wood and stone. Not part of the settlement levels |
| Who may breed | Tamed creatures with enough level and affection | Tame, grown creatures. Level and affection do not count. **Changed 2026-12-29** |
| Number of creatures | One male and one female (Rank 0) | **Changed 2026-12-29:** 4, 6 or 8 at the stable and 3, 4 or 5 with the player, by stable level |
| A reason to steal an egg | One of the three ways of taming | It is the only way to a Triceratops, since 2026-12-29. No quest mentions the nest or the stable |
| Times | Depend on the species | Egg 60 seconds, cooldown 120 seconds. Growing up takes 10 minutes; a skilled player shortens it, but caring for the hatchling does not |
| Species | Several | Triceratops only |
| Stable | Creature slots, revival for a price | Gives the slots since 2026-12-29. Resting at the camp revives for free |
| Nesting grounds | Separate areas | One open nest. The chapter in the GDD stops in the middle of a sentence |

**Decided on 2026-12-29: the egg is how the player gets the mount.** Steps 1 and 2 are built. Steps 3 and 4 and the feeding in step 5 are still proposals.

1. A wild Triceratops can no longer be tamed. One that hatched from an egg is tame and can be ridden. The GDD says that most creatures only accept people when they are raised from a very early age.
2. Build the place: fence, gate, nest and feeding spot. Remove the two free Triceratops.
3. The settlement unlocks it as a facility with a cost. The stable has its own paid levels now; the settlement does not know them.
4. A short side quest: find the nest, steal the egg, bring it home, see it hatch, ride the adult.
5. Only tamed creatures can breed. Set real times. Feeding a hatchling makes it grow faster.

Check in a full playthrough that the player has a grown mount in time for the miasma ring: the egg takes 1 minute and growing up 10.

Not for the demo: paid revival, affection between parents, nesting grounds, a second species.

## Group 1: Rank 0 asks for it

| # | Item | Rank 0 | Game today |
|---|---|---|---|
| 1 | Korro as a mount | Rideable, fights with a rider | **Done 2026-12-29.** Gallops and bites with a rider. It has no charge and cannot cross the miasma |
| 2 | Resources | Hide, meat, bones, berries, fiber, herbs | Stone, branches, timber, fruit, iron. Herbs only as a quest item. Creatures carry nothing to drop |
| 3 | Camp buildings with their own rank | Storage Tent, Common Tent, Big Tent, Wood and Minerals Area; each shows rank, storage, bonus and next cost | One settlement with two levels |
| 4 | Storage that pays for upgrades | Only deposited items count | A stockpile exists for the mine. The settlement takes items from the player |
| 5 | Palisade | 20 wood and 30 fiber for each piece, at set places | One quest palisade, built in stages |
| 6 | Mine unlock | Wood and Minerals Area at level 5 | Settlement level 2 |
| 7 | Mine costs | 100 wood, 50 hide, 100 fiber and 50 stone for level 1, more later | 6 branches and 6 stone for level 1. The five levels, storage, workers, guards, cart and losses match |
| 8 | Caudy as ambience | Roams and flees | No model, no creature |
| 9 | People | Quest givers, merchants and others are "TBD" in the document | Six quest characters and a blacksmith, all with placeholder bodies and no voices |

Numbers 2, 3 and 4 belong together: the buildings cannot have their costs without the resources.

## Group 2: the GDD marks it for the demo, or the opening chapter needs it

| Item | State |
|---|---|
| Herbs that restore health | The GDD lists them as a demo item. The wound herb only revives companions and serves a quest. The player heals by resting or with the Bless spell |
| Last Elder scene of the Meddylos (CS9) | The board has no text |
| Observing a creature from behind, achievements, combat barks | Missing, see [Opening chapter](opening-chapter-gaps.md) numbers 3, 4 and 8 |
| Wounded people and the healing Druwid | Missing, number 18 |
| Lures and bindings | Missing, number 16 |
| River in SC_Demo | Missing. Weed and reeds lie on dry ground |
| Final looks | Doro has no textures; Taco and Meddylos have one-colour skins; the mine uses placeholder bodies; the first weapon is an ACF sample |
| Better goods from a better blacksmith | Partly: new recipes, but no item quality |

## Group 3: in the GDD, not marked for the demo

Do not build these for the demo without a decision.

- **Death:** 10 percent experience loss, durability, dropped items, choosing a sanctuary.
- **Economy:** gold, personal stash, stable with paid revival, prices that depend on Persuasion.
- **Character:** creation screen, class trees, the five active abilities of the Survival tree, armor.
- **Riding:** saddles. Riding works without one.
- **World:** swimming, climbing, weather effects, albino and dark skins.
- **Keys:** the GDD has U abilities, J journal, L quest log, O options, Q consumable, X weapon swap, Tab next target, and Ctrl with 1 to 4 for companion abilities. The game uses I for all menu tabs, K for skills, F for the item, 2 for the swap, T for the target and holding Ctrl for companion orders.

## Suggested order

1. Add hide, meat, bones, berries and fiber, and let killed creatures and bushes give them.
2. Give the camp its buildings with ranks and one shared storage. Then use the costs of Rank 0 for the mine.
3. Make herbs edible.
4. Add Caudy when a model exists.

## Not checked

- The annex "Stable and Ranch" is named in Beyond Extinction, without a link that could be opened.
- Balance, frame rate and a packaged build.
