#!/usr/bin/env bash
# Re-downloads the KayKit packs (CC0, by Kay Lousberg) and copies the models the game uses into assets/kaykit.
# The copies are committed, so this is only needed to update them or add new pieces.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
for repo in KayKit-Dungeon-Remastered-1.0 KayKit-Character-Pack-Adventures-1.0 KayKit-Character-Pack-Skeletons-1.0; do
    git clone --depth 1 -q "https://github.com/KayKit-Game-Assets/$repo.git" "$work/$repo"
done
A="$work/KayKit-Character-Pack-Adventures-1.0/addons/kaykit_character_pack_adventures"
S="$work/KayKit-Character-Pack-Skeletons-1.0/addons/kaykit_character_pack_skeletons"
D="$work/KayKit-Dungeon-Remastered-1.0/addons/kaykit_dungeon_remastered/Assets/gltf"
out="$root/assets/kaykit"
mkdir -p "$out/characters" "$out/weapons" "$out/dungeon"
for c in Knight Barbarian Rogue_Hooded Mage; do cp "$A/Characters/gltf/$c.glb" "$out/characters/"; done
mkdir -p "$out/gear"
for g in sword_1handed axe_1handed axe_2handed sword_2handed dagger staff wand shield_round spellbook_open; do
    cp "$A/Assets/gltf/$g.gltf" "$A/Assets/gltf/$g.bin" "$out/gear/"
done
for t in knight barbarian rogue mage; do cp "$A/Assets/gltf/${t}_texture.png" "$out/gear/"; done
for s in Minion Warrior Rogue Mage; do cp "$S/Characters/gltf/Skeleton_$s.glb" "$out/characters/"; done
for w in Blade Axe Staff Shield_Small_A Shield_Large_A; do cp "$S/Assets/gltf/Skeleton_$w.gltf" "$S/Assets/gltf/Skeleton_$w.bin" "$out/weapons/"; done
cp "$S/Assets/gltf/skeleton_texture.png" "$out/weapons/"
for m in floor_tile_large floor_tile_big_grate floor_dirt_large floor_dirt_large_rocky floor_wood_large_dark \
         floor_tile_large_rocks wall wall_cracked torch_mounted banner_patternA_red banner_thin_red banner_red pillar \
         barrel_large crates_stacked column floor_tile_big_grate_open sword_shield_broken coin_stack_large candle_triple; do
    cp "$D/$m.gltf.glb" "$out/dungeon/$m.glb"
done
cp "$D/chest.glb" "$D/chest_gold.glb" "$D/floor_tile_big_spikes.glb" "$out/dungeon/"
cp "$D/wall_gated.gltf.glb" "$out/dungeon/wall_gated.glb"
cp "$work/KayKit-Dungeon-Remastered-1.0/LICENSE.txt" "$out/LICENSE.txt"
echo "KayKit models copied to $out"
