# Hollow Descent – state and roadmap

## Where it is
- **Run structure:** 7 floors in 4 strata (acts) of 2, 2, 2 and 1 floors: the Barracks of the Pact, the Containment Galleries, the Aurelia Forges and the Hollow Heart. Every floor: bonfire room (rest once, level up with souls), ordinary rooms,
  a treasure room (golden chest), sometimes a shrine (cursed relics), a forge (weapon reinforcement), a soul altar
  or the Peddler (shops for souls), and a boss
  room whose gates seal during the fight; the trapdoor opens when the boss dies. Minimap; map/compass/lantern items.
- **Combat:** buffered 3-hit light combos, heavies, hitstop, knockback, shield block / parry → riposte, backstabs,
  roll with i-frames and roll-cancel, guard breaks, flasks, lock-on.
- **Content:** 4 classes (Knight, Barbarian, Rogue, Mage), 11 weapons in 2 slots, 19 relics (choice of 3; softcapped, stacking or unique), chests that
  temper the weapon, 6 consumables (buffs, firebombs, knives), 4 enemy
  kinds + elites (burning, armored, swift, explosive), 4 bosses (Bone Brute, Grave Hexer, Shade Stalker, Hollow
  Warden with a second phase), spike traps, breakable props, pickups.
- **Meta:** classes and starting acts unlock; records. Save in the user data dir (`progress.sav`).
- **Look:** all our own models: the dungeon of four strata, props, weapons, abyss creatures, hero bodies (race +
  body chosen on the class screen), clothes by class and the armour worn piece by piece; animated by the Universal
  Animation Library on the Quaternius rig.

## Decisions already taken (don't reopen without the owner)
- Roguelike (no power between runs). Isaac-style floors with a boss each floor.
- Art: our own low-poly models, made from scratch with Blender (MCP), one palette, realistic proportions; packs are
  reference only, except the Quaternius rig + animations. KayKit goes away gradually.
- A FromSoft-like character creator later, built on body + modular outfit layers (Actor layers already exist).
- A class is only the start of a run (attributes, kit, one small lasting trait); gear and attributes (Vigor,
  Endurance, Strength, Dexterity, Intelligence) can take it into any build. The race is fixed for the run.
- Story (2026-12-17): the owner's lore (Vaelmar, the Pact of the Crimson Banner, Aurelia, the Hollow Heart) is the
  base; see `docs/LORE.md`. Enemies and bosses are **native creatures of the abyss**, never like the playable
  characters. Four strata (2/2/2/1 floors) replace the three acts of three floors.
- Toward the complete version: rules for free builds → juice → our own modular characters (segmented bodies that
  hide under armour) → weapons and relics → enemies → dungeon → shaders and lighting on the homogeneous art → UI.

## Known issues
- **Lights on instanced batches** follow culling: a batch takes its 8 local lights for the whole group, so walls
  flicker as pieces come in and out of view. Fixed in the engine (miniGameEngine #452 / PR #453,
  `batchQueue(..., cellSize)`); once released (v1.3.1), bump the game and pass `12.0f`.
- Animations: drawn between the 60 Hz steps now, and walk / jog / sprint play at the speed that keeps the feet on
  the ground. Still missing: strafe and backpedal clips (the library has none: the jog plays sideways, gaits play
  in reverse backwards; to author as `HD_` clips like `HD_Parry`), blending upper and lower body, hit reactions.
- Sounds feel out of place (all of them): `sfx_kit.py` takes and the synth presets in `App.cpp` (`makeSounds`).
- The camera crowds the character against walls in small rooms.
- On the owner's machine (NVIDIA, Vulkan) the offscreen smoke test can't start: "This surface does not support
  presenting" in GPU init; CI passes. The engine's `build-ci` also trips GCC 16's `-Wdangling-reference` in
  `tests/render/test_environment.cpp`.
- Repository size: `assets-src/quaternius` adds ~690 MB of history; it can be pruned.
- Engine gaps (fix in miniGameEngine, not here): per-draw tint for meshes; glTF upload decodes every image even if
  unused; no texture sharing across models; morph targets for faces.

## Next steps (in order unless the owner says otherwise)
1. Sounds: new takes and presets for every sound (the owner's play test).
2. Animations: clip timing, upper/lower body blending, hit reactions, smoother crossfades.
3. Engine v1.3.1 (batch light cells) → bump and pass the cell size.
4. In-run progression follow-ups as play testing asks: balance of shop prices, relic caps, consumable drops.
5. Enemy rosters per stratum, the Custodian, codex notes (ask the owner first; see `docs/LORE.md`).
