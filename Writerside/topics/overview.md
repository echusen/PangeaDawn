# Pangea Dawn Systems Documentation

Pangea Dawn is an Unreal Engine 5.9 project built on Ascent Combat Framework (ACF) Ultimate 4.6.5.
These pages describe the gameplay systems that the project adds on top of ACF: how each one works, how a designer sets it up, what is saved, and what is still missing.

## Systems

| System | What it does | Code |
|---|---|---|
| [Dinosaurs and companions](dinosaur-ai.md) | Creature base class, definitions, temper, mounts, companion orders, charge, levels | `Source/PangeaDinosaurAI/`, `Source/PangeaCore/` |
| [Taming](taming-system.md) | Requirements, feeding, timing minigame, mount and companion roles | `Plugins/GameFeatures/GF_PangeaTamingSystem/` |
| [Breeding](breeding-system.md) | Breeding stable, eggs, inheritance, wild nests | `Plugins/GameFeatures/GF_PangeaBreedingSystem/` |
| [Hunting and tracking](hunting-system.md) | Tracks, clues, hunter senses, creature log | `Plugins/GameFeatures/GF_PangeaHuntingSystem/` |
| [Harvesting](harvesting-system.md) | Trees, resource nodes, spawners, boulders | `Plugins/GameFeatures/GF_PangeaHarvestingSystem/` |
| [Base upgrades](base-upgrade-system.md) | Settlement levels, costs, milestones, facilities | `Plugins/GameFeatures/GF_PangeaBaseSystem/` |
| [Mining](mining-system.md) | Mining sites, workers, storage, transport | `Plugins/GameFeatures/GF_PangeaMiningSystem/` |
| [Quests and world state](quest-system.md) | Quest objectives and actions, saved story flags, construction, revival | `Source/PangeaQuests/` |

## How the parts fit together

- **Game features.** Taming, breeding, hunting, harvesting, base upgrades and mining are GameFeature plugins. Each one adds its components to actors when it becomes active. A creature without an active feature has no component for it.
- **Creature definition.** One data asset per species (`UPangeaCreatureDefinition`) holds a fragment for each system. See [Dinosaurs and companions](dinosaur-ai.md).
- **ACF.** Combat, inventory, quests, dialogue, mounts, AI and UI pages come from ACF. The project extends them with child classes and components.
- **ALS** in this project means Ascent Load and Save, the ACF save system. It does not mean Advanced Locomotion System.

Vendor code and content are read only. The root `AGENTS.md` file has the full rules.

## Status and backlog

- [Mechanics and tutorial audit](mechanics-audit.md): what was played, what was fixed, what is open. This is the most recent status page.
- [Demo gaps](demo-gaps.md): what the design documents ask of the demo and the game does not have.
- [Opening chapter backlog](opening-chapter-gaps.md): the story quests and the mechanics the Miro board asks for.
- [Harvesting: open work](harvesting-system-plan.md): the parts of the harvesting design that are not built.

## Engineering records

The pages named `acf-*` are dated work logs: test runs, bugs and decisions from the ACF upgrade. They are evidence for one point in time. Test counts and versions in them are not the current state.

## Which source to trust

When two sources disagree, use this order:

1. The source code and the assets.
2. The newest dated entry in the [audit](mechanics-audit.md).
3. `Docs/Index/epics.md`.
4. The other pages.

To find a class, an asset or a gameplay tag, start at `Docs/Index/INDEX.md` in the repository.

## Editing these pages

- System pages describe behaviour, setup and limits. Link to a class by its header; do not paste headers or property lists.
- Put dated results in the audit, not in a system page.
- Add a new page to `Writerside/pd.tree`, and add it to the matching row in `Docs/Index/INDEX.md`.
