#include "app/Kit.h"

#include <mge/core/Log.h>
#include <mge/gltf/GltfLoader.h>

#include <mge/core/Assets.h>

#include <algorithm>
#include <filesystem>

namespace hd {

    bool Kit::loadModel(mge::GpuDevice& device, const std::string& path, mge::GpuModel& out) {
        const std::optional<mge::GltfModel> model = mge::loadGltfFile("kaykit/" + path);
        if (!model) {
            MGE_LOG_ERROR("Kit", "Could not load kaykit/", path);
            return false;
        }
        out = mge::uploadModel(device, *model);
        return out.valid();
    }

    bool Kit::load(mge::GpuDevice& device) {
        bool ok = true;
        // Every placeholder model in assets/placeholder (Quaternius, temporary)
        const std::filesystem::path dir = mge::assetPath("placeholder");
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator(dir, error)) {
            if (entry.path().extension() != ".gltf") continue;
            const std::string name = entry.path().stem().string();
            const std::optional<mge::GltfModel> model = mge::loadGltfFile(entry.path());
            if (!model) {
                MGE_LOG_WARN("Kit", "Could not load placeholder ", name);
                continue;
            }
            m_placeholders[name] = mge::uploadModel(device, *model);
        }
        MGE_LOG_INFO("Kit", m_placeholders.size(), " placeholder models");
        // Our own models (assets/game/...) override placeholders of the same name
        for (const char* folder : {"game/characters", "game/weapons", "game/props", "game/env"}) {
            for (const auto& entry : std::filesystem::directory_iterator(mge::assetPath(folder), error)) {
                if (entry.path().extension() != ".glb" && entry.path().extension() != ".gltf") continue;
                const std::optional<mge::GltfModel> model = mge::loadGltfFile(entry.path());
                if (!model) {
                    MGE_LOG_WARN("Kit", "Could not load ", entry.path().string());
                    continue;
                }
                m_placeholders[entry.path().stem().string()] = mge::uploadModel(device, *model);
                MGE_LOG_INFO("Kit", "Own model: ", entry.path().stem().string());
            }
        }
        const char* heroes[] = {"Knight", "Barbarian", "Rogue_Hooded", "Mage"};
        for (std::size_t i = 0; i < m_heroes.size(); ++i)
            ok &= loadModel(device, std::string("characters/") + heroes[i] + ".glb", m_heroes[i]);
        const char* gear[] = {"sword_1handed", "axe_1handed", "axe_2handed", "sword_2handed",
                              "dagger",        "staff",       "wand",        "hammer_C",
                              "hammer_B",      "halberd",     "spear_A"};
        for (std::size_t i = 0; i < m_gear.size(); ++i)
            ok &= loadModel(device, std::string("gear/") + gear[i] + ".gltf", m_gear[i]);
        ok &= loadModel(device, "gear/shield_round.gltf", m_shield);
        ok &= loadModel(device, "gear/spellbook_open.gltf", m_spellbook);

        const char* skeletons[] = {"Skeleton_Minion", "Skeleton_Warrior", "Skeleton_Rogue", "Skeleton_Mage"};
        for (std::size_t i = 0; i < m_skeletons.size(); ++i)
            ok &= loadModel(device, std::string("characters/") + skeletons[i] + ".glb", m_skeletons[i]);

        const char* floors[3][2] = {{"floor_tile_large", "floor_tile_big_grate"},
                                    {"floor_dirt_large", "floor_dirt_large_rocky"},
                                    {"floor_wood_large_dark", "floor_tile_large_rocks"}};
        for (std::size_t act = 0; act < 3; ++act)
            for (std::size_t v = 0; v < 2; ++v)
                ok &= loadModel(device, std::string("dungeon/") + floors[act][v] + ".glb", m_floors[act][v]);
        ok &= loadModel(device, "dungeon/wall.glb", m_wall);
        ok &= loadModel(device, "dungeon/wall_cracked.glb", m_wallCracked);
        ok &= loadModel(device, "dungeon/pillar.glb", m_pillar);
        ok &= loadModel(device, "dungeon/column.glb", m_column);
        ok &= loadModel(device, "dungeon/candle_triple.glb", m_candles);
        ok &= loadModel(device, "dungeon/barrel_large.glb", m_barrel);
        ok &= loadModel(device, "dungeon/crates_stacked.glb", m_crates);
        ok &= loadModel(device, "dungeon/floor_tile_big_spikes.glb", m_spikes);
        ok &= loadModel(device, "dungeon/wall_gated.glb", m_gate);
        ok &= loadModel(device, "dungeon/floor_tile_big_grate_open.glb", m_grateOpen);
        ok &= loadModel(device, "dungeon/floor_tile_big_grate.glb", m_grateClosed);
        ok &= loadModel(device, "dungeon/torch_mounted.glb", m_torch);
        ok &= loadModel(device, "tools/map_rolled.gltf", m_items[0]);
        ok &= loadModel(device, "tools/compass_base.gltf", m_items[1]);
        ok &= loadModel(device, "tools/lantern.gltf", m_items[2]);
        ok &= loadModel(device, "tools/anvil.gltf", m_anvil);
        ok &= loadModel(device, "tools/grindstone.gltf", m_grindstone);
        ok &= loadModel(device, "resources/Gold_Nuggets.gltf", m_souls);
        ok &= loadModel(device, "resources/Gold_Bars_Stack_Small.gltf", m_goldBars);
        ok &= loadModel(device, "resources/Iron_Bars_Stack_Small.gltf", m_ironBars);
        ok &= loadModel(device, "resources/Wood_Log_Stack.gltf", m_logs);
        ok &= loadModel(device, "resources/Stone_Chunks_Large.gltf", m_stone);
        ok &= loadModel(device, "resources/Textiles_Stack_Large_Colored.gltf", m_textiles);
        ok &= loadModel(device, "resources/Parts_Pile_Medium.gltf", m_parts);
        ok &= loadModel(device, "dungeon/banner_patternA_red.glb", m_banners[0]);
        ok &= loadModel(device, "dungeon/banner_thin_red.glb", m_banners[1]);
        ok &= loadModel(device, "dungeon/banner_red.glb", m_banners[2]);
        ok &= loadModel(device, "dungeon/chest.glb", m_chest);
        ok &= loadModel(device, "dungeon/chest_gold.glb", m_chestGold);
        ok &= loadModel(device, "dungeon/coin_stack_large.glb", m_coins);
        ok &= loadModel(device, "dungeon/sword_shield_broken.glb", m_bonfireSword);

        ok &= loadModel(device, "weapons/Skeleton_Blade.gltf", m_blade);
        ok &= loadModel(device, "weapons/Skeleton_Axe.gltf", m_axe);
        ok &= loadModel(device, "weapons/Skeleton_Staff.gltf", m_staff);
        ok &= loadModel(device, "weapons/Skeleton_Shield_Small_A.gltf", m_smallShield);
        ok &= loadModel(device, "weapons/Skeleton_Shield_Large_A.gltf", m_largeShield);
        return ok;
    }

    const mge::GpuModel& Kit::placeholder(const std::string& name) const {
        static const mge::GpuModel kEmpty;
        const auto it = m_placeholders.find(name);
        if (it == m_placeholders.end()) {
            MGE_LOG_WARN("Kit", "Missing placeholder ", name);
            return kEmpty;
        }
        return it->second;
    }

    void Kit::clear() {
        *this = Kit();
    }

    const mge::GpuModel& Kit::skeleton(EnemyKind kind) const {
        switch (kind) {
        case EnemyKind::Brute:
        case EnemyKind::Warden: return m_skeletons[std::size_t(EnemyKind::Warrior)];
        case EnemyKind::Hexer: return m_skeletons[std::size_t(EnemyKind::Mage)];
        case EnemyKind::Stalker: return m_skeletons[std::size_t(EnemyKind::Rogue)];
        default: return m_skeletons[std::size_t(kind)];
        }
    }

    const mge::GpuModel& Kit::ownPiece(const char* piece, int act, const mge::GpuModel& fallback) const {
        const std::string name =
            std::string("env_") + piece + "_a" + std::to_string(std::clamp(act, 0, 2) + 1);
        const auto it = m_placeholders.find(name);
        return it != m_placeholders.end() ? it->second : fallback;
    }

    const mge::GpuModel* Kit::piece(PieceKind kind, int act) const {
        const std::size_t a = std::size_t(std::clamp(act, 0, 2));
        switch (kind) {
        case PieceKind::Floor: return &ownPiece("floor", act, m_floors[a][0]);
        case PieceKind::FloorAlt: return &ownPiece("floor_alt", act, m_floors[a][1]);
        case PieceKind::Wall:
        case PieceKind::WallTorch:
        case PieceKind::WallBanner: return &ownPiece("wall", act, m_wall);
        case PieceKind::WallCracked: return &ownPiece("wall_cracked", act, m_wallCracked);
        case PieceKind::Pillar: return &ownPiece("pillar", act, m_pillar);
        case PieceKind::Column: return &ownPiece("column", act, m_column);
        case PieceKind::Candles: return &m_candles;
        case PieceKind::Anvil: return &m_anvil;
        case PieceKind::Grindstone: return &m_grindstone;
        case PieceKind::GoldBars: return &m_goldBars;
        case PieceKind::IronBars: return &m_ironBars;
        case PieceKind::WoodLogs: return &m_logs;
        case PieceKind::StoneChunks: return &m_stone;
        case PieceKind::Textiles: return &m_textiles;
        case PieceKind::PartsPile: return &m_parts;
        }
        return nullptr;
    }

} // namespace hd
