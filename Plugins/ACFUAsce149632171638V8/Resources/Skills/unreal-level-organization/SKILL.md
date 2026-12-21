---
name: unreal-level-organization
description: Mandatory when placing, duplicating, editing or reviewing actors in a level. Enforce the owner's global World Outliner rule that every level actor belongs to a folder.
---

# Unreal level organization

## Global rule: no actors outside folders

Every actor in a map must belong to a meaningful World Outliner folder. Never leave even one actor at the Outliner root. This applies to every actor type, including NPCs, spawners, volumes, lights, cameras and supporting actors.

An actor label, attachment parent, Content Browser directory or Data Layer is not a substitute for its World Outliner folder assignment.

## Workflow

1. Inspect the existing level folders and nearby actors before placing or modifying actors. Reuse the established folder hierarchy and naming conventions.
2. Assign a suitable folder as part of every actor creation or duplication. For an existing actor being edited, inspect its folder and correct an empty assignment.
3. Use the supported native Editor tools to assign the folder. Preserve actor identity, references, transforms and gameplay configuration; do not delete and recreate actors just to organize them.
4. Before declaring scene work complete, read back folder assignments for every affected actor, including helper actors created by the operation. Check the map for remaining actors without folders and report unresolved cases explicitly. Unloaded World Partition actors are unverified, not evidence that the whole map passes.
5. Save the affected level/actor packages through supported Editor tools and confirm the result. Do not use a global save or switch maps to perform this check without the required authorization.

If folder inspection or assignment is unavailable, report that limitation and do not claim the organization check passed. Never silently exempt an actor from the rule.
