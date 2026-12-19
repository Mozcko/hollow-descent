# Hollow Descent – state and roadmap

## Where it is
- **Run structure:** 7 floors in 4 strata (acts) of 2, 2, 2 and 1 floors: the Barracks of the Pact, the Containment Galleries, the Aurelia Forges and the Hollow Heart. Every floor: bonfire room (rest once, level up with souls), ordinary rooms,
  a treasure room (golden chest), sometimes a shrine (cursed relics) and a forge (weapon reinforcement), and a boss
  room whose gates seal during the fight; the trapdoor opens when the boss dies. Minimap; map/compass/lantern items.
- **Combat:** buffered 3-hit light combos, heavies, hitstop, knockback, shield block / parry → riposte, backstabs,
  roll with i-frames and roll-cancel, guard breaks, flasks, lock-on.
- **Content:** 4 classes (Knight, Barbarian, Rogue, Mage), 11 weapons in 2 slots, 19 relics (choice of 3; softcapped, stacking or unique), 4 enemy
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
- **The game failed to start on the owner's machine** after the placeholder update (it runs in CI-like offscreen
  runs). First thing to investigate: run it from a terminal and read the log (missing files? asset root? GPU limits?).
- Placeholder look: the human body ("Superhero") is wider than the outfits, skin shows through; no strafe / backwards clips in the free animation library (lock-on strafing
  plays the jog forward).
- The camera crowds the character against walls in small rooms.
- UI: needs a proper pass (the owner will list issues): built-in 8×8 font (use a medieval OFL TTF via
  `mge::loadTtfFont`), unstyled panels, some text overflowing, basic minimap.
- Repository size: `assets-src/quaternius` adds ~690 MB of history; once placeholders are gone it can be pruned.
- Engine gaps (fix in miniGameEngine, not here): per-draw tint for meshes (variety, character creator); glTF upload
  decodes every image even if unused; no texture sharing across models; morph targets for faces.

## Next steps (in order unless the owner says otherwise)
1. Fix the start-up failure on the owner's machine.
2. UI pass (with the owner's list).
3. Enemy archetypes and per-act rosters: shield-bearer, flanker, charger, bomber, summoner, healer, marksman,
   ambusher, mini-boss; 6–8 enemies per act built from body + outfit + weapon + clip set + archetype data.
4. Bring in our own models as they arrive (`assets/game/…`), class by class; then enemies; then dungeon pieces.
5. Combat feel with the new rigs: clip timing from the clips' own speed, upper/lower body blending, hit reactions.
6. Character creator on top of the layer system.
