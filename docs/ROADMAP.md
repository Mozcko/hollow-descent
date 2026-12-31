# Hollow Descent – state and roadmap

## Where it is
- **Run structure:** 7 floors in 4 strata (acts) of 2, 2, 2 and 1 floors: the Barracks of the Pact, the Containment Galleries, the Aurelia Forges and the Hollow Heart. Every floor: bonfire room (rest once, level up with souls), ordinary rooms,
  a treasure room (golden chest), sometimes a shrine (cursed relics), a forge (weapon reinforcement), a soul altar
  or the Peddler (shops for souls), and a boss
  room whose gates seal during the fight; from floor 2 also **challenge rooms** (waves behind shut gates for a rare relic),
  **cursed chests** (two choices and a curse until the next floor) and shrine **pacts** (for the run); the trapdoor opens when the boss dies. Minimap; map/compass/lantern items.
- **Combat:** buffered light combos of 2 to 4 blows by weapon family (16), lights out of a roll and out of a run, heavies that
  charge while held, statuses (burning, poison, frost, bleeding), hitstop and knockback by weight, shield block / parry → riposte, backstabs,
  roll with i-frames and roll-cancel, guard breaks, flasks, lock-on. A **skill** per weapon family (and five of their own)
  on its own button (`core/Skills.h`): they gather, stun, open wounds, burn or freeze, to set reactions up.
- **Content:** 4 classes (Knight, Barbarian, Rogue, Mage), 24 weapons in 2 slots, 9 modular 4-piece armor & robe sets
  (36 pieces) + 6 shields swappable cross-class, 105 relics (a run offers 38 of them, `core/Relics.h`) that make 24 fusions (two held together become a third), statuses that react (blast, steam, shatter,
  blood burst), chests that temper weapons, 11 consumables (including
  Frost Flask, Iron Elixir, Arcane Tonic, Soul Shard, Venom Dart), 5 floor items (Map, Compass, Lantern, Wayfinder
  Bell, Pact Signet), 10 ordinary native abyss creatures + elites + 6 bosses (Shellback, Echo Matron, Gilded Stalker,
  Abyssal Weaver, Forge Colossus, Hollow Warden).
- **Floors:** 12, 14, 16 and 18 rooms by stratum; treasure at the end of side branches. Each floor fields its own
  roster (new creatures come in, the weakest leave), rooms hold a threat budget by size, and a creature grows only
  +4 % health / +2.5 % damage per floor after the first it lives on. Instead they **learn**: leaps, held blows, spins, bursts
  and blinks from given floors (`src/game/enemies/README.md`); rooms field packs, lines and ambushes (`world/Encounters.h`);
  from stratum III half the elites carry two modifiers.
- **Lore & Audio:** Auto-played first-time Prologue (`Progress`), 3D NPCs (Archivist Lyra, Forgemaster Krag, the
  Peddler) with race- and depth-reactive dialogues, carved Lore Tablets, persistent 10-entry Codex, Custodian boss
  entry lines, and Animal Crossing-style procedural voice blips (`src/app/audio/Voice.*`).
- **Look:** 323 code-generated GLBs audited clean via `tools/audit_models.py` (KayKit, Quaternius placeholders, and
  `qwen-art/` removed); standalone `tools/blender/universal_rig.glb` + `body_metrics.py` single source of truth; live
  rotating 3D hero preview in `Screen::Inventory`.
- **Atmosphere (2026-12-29):** the owner's choice, on top of the flat low poly: mist lit by the torches, contact shadows, a
  rim light on characters, and walls that are cut down when they hide the hero.
- **Interface (2026-12-29):** the owner's chosen look: light while playing (thin bars, icon slots, no panels), carved
  stone and ember in the menus, Cinzel and EB Garamond, icons rendered from our models, a live floor behind the title.
  Settings in six tabs, with separate music / effects / voices volumes. Rules in `docs/ART_DIRECTION.md`.
- **Meta:** classes and starting acts unlock; records; 8 **descent levels** opened by winning, each adding a harder rule (`core/Risk.h`). Save in the user data dir (`progress.sav`).
- **Light:** torches and candles (local lights, batched by 12 m cells, up to 32 per draw), the hero's own light (stronger with the
  lantern), and a dungeon sight post pass that keeps the dark strata readable (Settings → Graphics → Visibility).

## Decisions already taken (don't reopen without the owner)
- Roguelike (no power between runs). Isaac-style floors with a boss each floor.
- Art: our own low-poly models, made from scratch with Blender (MCP or scripts), one palette, realistic proportions;
  packs are reference only. Everything the game draws is ours, on our own universal rig
  (`tools/blender/universal_rig.glb`); KayKit and the Quaternius models are gone (2026-12-19). Animations: the
  Universal Animation Library clips plus our own (`hd_clips.glb`).
- A FromSoft-like character creator later, built on body + modular outfit layers (Actor layers already exist).
- A class is only the start of a run (attributes, kit, one small lasting trait); gear and attributes (Vigor,
  Endurance, Strength, Dexterity, Intelligence) can take it into any build. The race is fixed for the run.
- Story (2026-12-17): the owner's lore (Vaelmar, the Pact of the Crimson Banner, Aurelia, the Hollow Heart) is the
  base; see `docs/LORE.md`. Enemies and bosses are **native creatures of the abyss**, never like the playable
  characters. Four strata (2/2/2/1 floors) replace the three acts of three floors.
- Toward the complete version: rules for free builds → juice → our own modular characters (segmented bodies that
  hide under armour) → weapons and relics → enemies → dungeon → shaders and lighting on the homogeneous art → UI.
- Combat and combinations (2026-12-30): don't chase perfect balance; give players tools to break the game by
  combining things. What is wrong is one piece that breaks it alone, or pieces that combine into nothing.
  Combinations are relic **fusions** (two relics make a third) and **statuses that react** with each other. Each weapon
  family has its own sequence, attacks by context (after a roll, running, a charged heavy) and a skill on its own button.
  Difficulty comes from enemies and groups that learn, descent levels opened by winning, and optional risk; never from
  more health and damage per floor. Small deliveries that mix combat and combinations; each play-test adjusts the next.

## Known issues
- Animations: drawn between the 60 Hz steps, walk / jog / sprint at the speed that keeps the feet on the ground,
  our own strafe and backpedal clips (`HD_Strafe_L/R`, `HD_Backpedal`, built from the jog), an upper-body layer
  (guard raised while walking, drinking on the move, a flinch when struck without being stunned, hero and
  creatures), eased crossfades that never jump, our own backstab (hero and victim) and flask drink with the flask
  in hand (2026-12-21). Still to judge in play: clip timings; the victim's kneel on the non-human creatures.
- **Creatures and bosses remodelled** (2026-12-29): all 16 have a body sculpted as one skin (1,500 to 6,700 triangles) and
  a silhouette of their own. Next in the model review: bodies, hair, helmets and armour, then the environment's patches.
- Sounds were all remade (2026-12-19: 26 layered sounds, one per kind of event, stone reverb, pitch variation,
  panning), then footsteps per surface (stone, earth, planks, iron, crystal; mail under heavy armour) and an
  ambience per stratum (a looping bed and distant sounds), creature voices (beast, spirit, construct: alert, hurt,
  idle) and footfalls; waiting for the owner's listen.
- Camera against walls: it rises over the wall (`obstructionLift` 40°) and, since 2026-12-29, what stands between it and
  the hero is cut down to a stump (`AppAtmosphere.cpp`). To judge in play: how fast walls drop and return.
- Performance (2026-12-21): the release build runs ~200 FPS on the owner's settings (RTX 3070, 1366×768, 4096
  shadows × 4 cascades); the Debug build ~35 (skeleton animation unoptimized), which with VSync showed as 30.
  Settings → General → Max FPS caps it (engine v1.5.0). Engine v2.1.0 (2026-12-29) draws the same image 15–25 %
  faster (~255 → ~307 FPS in the demo run at depth 1). The owner was playing the Debug build, which with V-Sync fell to 30:
  since 2026-12-29 `dev` is built with `-O2` (45 → ~317 FPS at 1080p), characters out of view are neither posed nor drawn,
  and shadow casters go in instanced batches. Now the GPU is the limit, above all the shadow maps: 4096 × 4 cascades
  take ~2 of ~3.4 ms (2048: ~450 FPS; no shadows: ~730).
- On the owner's machine (NVIDIA, Vulkan) the offscreen smoke test can't start: "This surface does not support
  presenting" in GPU init; CI passes.
- Repository size: `assets-src/quaternius`, the KayKit packs and the placeholders were pruned from the history
  (2026-12-20, ~440 MB; the pack is ~25 MB now). GitHub keeps the old objects reachable through
  `refs/pull/1/head` until its support removes them.
- Engine gaps (fix in miniGameEngine, not here): glTF upload decodes every image even if unused. Closed by v2.1.0 and
  not used here yet: textures shared between models (`TextureCache`), morph targets and faces (`Face`).

- Alpha for testers (2026-12-30): lessons on the first floor's tablets, the end of a run told with its seed, keys to choose,
  an Access tab, `log.txt` and crash reports in the player's folder, packages for Windows and Linux.
- Room events and champions (2026-12-30): one or two of eight things to try on most floors (spring, blood basin, urns, fallen
  delver, cracked anvil, scales, nest, caged echo), and a champion on floors 2, 4, 6 and 7: a creature of the floor, 1.3 times
  the size, marked (twice from stratum III), whose death opens the golden chest and offers a rare relic. To judge in play.
- The owner's play-test of 2026-12-30 (a whole run, to the end): it feels good, the parry above all, but it is far from a finished
  game. Animations and the juice of all of them still need work. **No words for special blows** (riposte, backstab, broken
  poise or guard): the animation, the camera, the sound and the damage have to tell; done the same day.
  **Too many fusions**: a good run ends with all of them (measured: 84 % of the bot's 189 wins held the 8, 6 by floor 4, with
  34 relic copies). **Decided with the owner:** each run offers only part of the relics (38 of 105, always two fusions
  possible), 24 fusions and 105 relics. **Done**: a bot that hunts for fusions ends the runs it wins with 4.1. To judge in play: how they feel.
- What the bot says (2026-12-30, `hd_bot 120`, a middling player that never shops or forges): 30 % of runs won on the first
  level, 16 % on level 4 and 6 % on level 8. Nearly every death is on floors 1 to 3, the floor 2 boss above all (more than half of
  those who reach it); nobody who reaches floor 5 dies after it. The builds outgrow the deep floors: ask the owner before
  touching it (health and damage per floor stay as decided).

## Next steps (in order unless the owner says otherwise)
1. The owner's play-test of 2026-12-21: settings and options (what feels unfinished, in detail), more
   interaction animations (consumables in hand, chests, levers).
2. Sounds: tune from the owner's listen.
3. Animations: clip timings from the owner's play.
4. In-run progression follow-ups as play testing asks: balance of shop prices, relic caps, consumable drops.
5. Floors: play-test the 12–18 rooms (the owner may want 24) and the gentler creatures deep down; tune rosters,
   threat costs and the per-floor growth from that.
6. The Custodian, codex notes (ask the owner first; see `docs/LORE.md`).
