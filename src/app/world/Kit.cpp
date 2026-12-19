#include "app/world/Kit.h"

#include <mge/core/Assets.h>
#include <mge/core/Log.h>
#include <mge/gltf/GltfLoader.h>

#include <algorithm>
#include <filesystem>

namespace hd {

    // Loads every model under assets/game (characters, weapons, props, dungeon pieces) by file name
    bool Kit::load(mge::GpuDevice& device) {
        // Our own models; the Quaternius placeholders (assets/placeholder) are only the rig's source now
        std::error_code error;
        for (const char* folder : {"game/characters", "game/weapons", "game/props", "game/env"}) {
            for (const auto& entry : std::filesystem::directory_iterator(mge::assetPath(folder), error)) {
                if (entry.path().extension() != ".glb" && entry.path().extension() != ".gltf") continue;
                const std::optional<mge::GltfModel> model = mge::loadGltfFile(entry.path());
                if (!model) {
                    MGE_LOG_WARN("Kit", "Could not load ", entry.path().string());
                    continue;
                }
                m_models[entry.path().stem().string()] = mge::uploadModel(device, *model, {}, &m_textures);
            }
        }
        MGE_LOG_INFO("Kit", m_models.size(), " models, ", m_textures.size(), " textures");
        // The dungeon can't be drawn without its pieces
        return hasPlaceholder("env_floor_a1") && hasPlaceholder("env_wall_a1");
    }

    // A model by name (without .glb); a missing one logs an error and returns an empty model
    const mge::GpuModel& Kit::model(const std::string& name) const {
        static const mge::GpuModel kEmpty;
        const auto it = m_models.find(name);
        if (it == m_models.end()) {
            MGE_LOG_WARN("Kit", "Missing model ", name);
            return kEmpty;
        }
        return it->second;
    }

    void Kit::clear() {
        *this = Kit();
    }

    // A dungeon piece in the stratum's version (env_<piece>_a<act>)
    const mge::GpuModel& Kit::actPiece(const char* piece, int act) const {
        return model(std::string("env_") + piece + "_a" + std::to_string(std::clamp(act, 0, kActs - 1) + 1));
    }

    // A stratum's decoration, falling back to the common prop
    const mge::GpuModel& Kit::decor(const std::string& base, int act) const {
        const std::string own = base + "_a" + std::to_string(std::clamp(act, 0, kActs - 1) + 1);
        return m_models.count(own) ? model(own) : model(base);
    }

    // The model for a Dungeon piece kind
    const mge::GpuModel* Kit::piece(PieceKind kind, int act) const {
        switch (kind) {
        case PieceKind::Floor: return &actPiece("floor", act);
        case PieceKind::FloorAlt: return &actPiece("floor_alt", act);
        case PieceKind::Wall:
        case PieceKind::WallTorch:
        case PieceKind::WallBanner: return &actPiece("wall", act);
        case PieceKind::WallCracked: return &actPiece("wall_cracked", act);
        case PieceKind::Pillar: return &actPiece("pillar", act);
        case PieceKind::Column: return &actPiece("column", act);
        case PieceKind::Candles: return nullptr; // Drawn by the view (an own prop, scaled)
        case PieceKind::Anvil: return &model("prop_anvil");
        case PieceKind::Grindstone: return &model("prop_grindstone");
        case PieceKind::GoldBars: return &model("prop_gold_bars");
        case PieceKind::IronBars: return &model("prop_iron_bars");
        case PieceKind::WoodLogs: return &decor("prop_logs", act);
        case PieceKind::StoneChunks: return &decor("prop_stone_chunks", act);
        case PieceKind::Textiles: return &decor("prop_textiles", act);
        case PieceKind::PartsPile: return &decor("prop_parts", act);
        case PieceKind::SoulAltar: return &model("prop_soul_altar");
        case PieceKind::MerchantGoods: return &model("prop_merchant_goods");
        }
        return nullptr;
    }

} // namespace hd
