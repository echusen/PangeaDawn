# Dinosaurs and companions

Every creature is an `APDDinosaurBase`, a child of the ACF character class. It adds a species definition, a temper, taming hooks, mounting and companion orders.

## Key classes

Paths are relative to `Source/`.

| Class | Header | Job |
|---|---|---|
| `APDDinosaurBase` | `PangeaDinosaurAI/Public/Characters/PDDinosaurBase.h` | Creature base class |
| `UPangeaCreatureDefinition` | `PangeaCore/Public/Definitions/PangeaCreatureDefinition.h` | Species data asset with fragments |
| `UPangeaCharacterInitializerComponent` | `PangeaDinosaurAI/Public/Components/PangeaCharacterInitializerComponent.h` | Applies the ACF character profile once |
| `UPangeaGASStatisticsComponent` | `PangeaDinosaurAI/Public/Components/PangeaGASStatisticsComponent.h` | Stats, and levels for tamed creatures |
| `UPangeaCompanionCommandComponent` | `PangeaDinosaurAI/Public/Components/PangeaCompanionCommandComponent.h` | Orders; lives on the player controller |
| `UPangeaChargeAbility` | `PangeaDinosaurAI/Public/Abilities/PangeaChargeAbility.h` | Mounted charge |
| `APangeaDangerZone` | `PangeaDinosaurAI/Public/Actors/PangeaDangerZone.h` | Area that hurts a player without a suitable mount |
| `UPangeaSaveGame` | `PangeaDinosaurAI/Public/Save/PangeaSaveGame.h` | Save object that keeps the ridden mount |

The mount, vault and save components are part of `APDDinosaurBase`. The taming, breeding and hunting components are not: their game features add them, and other code finds them through the interfaces in `Source/PangeaCore/Public/Interfaces/`.

## Creature definition

`UPangeaCreatureDefinition` holds `SpeciesId`, `CreatureClass`, the gender rule, an icon and a list of fragments:

| Fragment | Used by |
|---|---|
| `UPangeaACFProfileFragment` | ACF character profile: stats, abilities, equipment |
| `UPangeaTamingFragment` | [Taming](taming-system.md) |
| `UPangeaBreedingFragment` | [Breeding](breeding-system.md) |
| `UPangeaHuntingFragment` | [Hunting and tracking](hunting-system.md) |
| `UPangeaMiningFragment` | Nothing yet. It exists, but no code reads it; creature bonuses are set on the [mining](mining-system.md) site |

A creature only needs the fragments it uses. Code that spawns a creature must call `SetCreatureDefinition` before the actor finishes spawning.

The initializer uses the first profile it finds: one that was already applied, then an ACF component set to initialise itself, then the profile in the definition. A creature with neither a profile nor an attribute row falls back to a sample row and logs a warning. Its stats are then wrong.

## Teams and temper

| Team tag | Who | Behaviour |
|---|---|---|
| `Teams.Dinosaurs` | Calm wild creatures | Friendly to the player until provoked |
| `Teams.Predators` | Wild hunters | Hostile to every other team |
| `Teams.Enemies` | Ceratosaurus, Doros, provoked creatures | Attack the player on sight |
| `Teams.Companions` | Tamed creatures | Fight enemies and predators only |

A hit from a hostile team, or from any tamed creature, provokes a wild creature. It joins its `ProvokedTeam`, fights, and calms down `CalmDownSeconds` (default 8) after it loses its target. `Provoke` can also be called directly, for example when an egg is stolen.

## Interacting with a creature

| State | Prompt | Result |
|---|---|---|
| Wild and tameable | Tame | Starts [taming](taming-system.md) |
| Tamed, mount role | Mount | Mounts through ACF |
| Tamed, companion role | Pet | Writes a log line only; petting is not built |
| Mounted or working in a mine | none | |

## Mounts and charge

Riding uses the ACF mount component. Shift gallops. The left mouse button swings the rider's melee weapon and Space triggers the bite.

The charge (middle mouse button, gamepad right trigger) is set up for the Triceratops only. By default it builds up for 0.5 seconds, runs at 1600 cm/s for up to 2.2 seconds, deals 60 damage and knocks targets back. It also breaks [boulders](harvesting-system.md).

`APangeaDangerZone` is a box. A player inside it without one of the `SafeMounts` gets a warning, then takes damage after a grace time of 3 seconds. The class default is 30 damage per second. The zone in SC_Demo uses 120.

## Companion orders

Hold Left Ctrl (gamepad left shoulder) for the command wheel. Q, or D-pad down, changes who gets the order: everyone or one creature.

| Order | Effect |
|---|---|
| Follow | Follows the player and joins the player's fights |
| Go there | Moves to the point the player looks at, up to 6000 cm away; a group spreads out |
| Stay | Waits at its place |
| Attack | Attacks the locked target, or the creature near the centre of the view |

Creatures within 8000 cm receive orders. A follower that falls more than 7000 cm behind is moved next to the player. Mounting a creature sets its order back to Follow. The HUD list shows each companion with its level, health and current activity.

The orders run as ACF AI commands. Do not add a tamed creature to an ACF group: the group resets its character profile.

## Levels

A creature gains experience only while it is tamed: from its own kills, and from experience its tamer earns nearby. Level `n` needs `n` times 100 experience, up to level 10. Each level adds one strength, one endurance and one constitution.

## Set up a new creature

1. Add a row for the species in `DT_Pangea_CreatureAttributes`. Without one the creature has too little stamina to attack.
2. Create a Blueprint child of `BP_Pangea_DinosaurBase` and set mesh, animation Blueprint and capsule.
3. Set the ragdoll pelvis bone. The rigs use `Root_M` or `Root`, not the ACF default.
4. Check that the attack montage has a motion warp window, with an offset that matches the rotation of the root bone. A wrong offset makes the creature shake.
5. Create the creature definition with an ACF profile fragment, and add other fragments as needed.
6. Create a [taming config](taming-config.md) if the player can tame it.
7. Add an entry to the [creature log](hunting-system.md) if the player can identify it.
8. Spawn it in Play In Editor and check stats, team, attack, death and save.

`/Game/Yarin/Creatures/Taco/` is a complete small example. Walk, jog and sprint speeds for each species are in the [audit](mechanics-audit.md).

## Saving

Creatures save their ACF stats, equipment, definition, identity (`CreatureId`), companion order, taming state and breeding state. The ridden mount is saved by `UPangeaSaveGame`, because ACF skips pawns that a player controls. That class must stay the save game class in `Config/DefaultPlugins.ini`.

## Tests

`Pangea.ACF.Profile.*`, `Pangea.ACF.Player.*`, `Pangea.ACF.Save.*`, `Pangea.Companions.*`.

## Known limits

- A tamed creature that dies cannot be brought back.
- A dead creature in a World Partition cell that is unloaded during the save can be wrong after loading.
- The attribute values are placeholders for balance.
- There is no growth system. A hatchling has adult health.

The history of the profile migration is in [Creature profiles](acf-creature-profiles.md).
