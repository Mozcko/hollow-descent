#include "app/Kit.h"

#include <mge/core/Assets.h>
#include <mge/core/Log.h>
#include <mge/gltf/GltfLoader.h>

#include <algorithm>
#include <filesystem>
#include <string_view>

namespace hd {

    bool Kit::load(mge::GpuDevice& device) {
        // The placeholders first (Quaternius, temporary), then our own models over them by name
        std::error_code error;
        for (const char* folder :
             {"placeholder", "game/characters", "game/weapons", "game/props", "game/env"}) {
            const bool own = std::string_view(folder) != "placeholder";
            for (const auto& entry : std::filesystem::directory_iterator(mge::assetPath(folder), error)) {
                if (entry.path().extension() != ".glb" && entry.path().extension() != ".gltf") continue;
                const std::optional<mge::GltfModel> model = mge::loadGltfFile(entry.path());
                if (!model) {
                    MGE_LOG_WARN("Kit", "Could not load ", entry.path().string());
                    continue;
                }
                m_models[entry.path().stem().string()] = mge::uploadModel(device, *model);
                if (own) MGE_LOG_INFO("Kit", "Own model: ", entry.path().stem().string());
            }
        }
        MGE_LOG_INFO("Kit", m_models.size(), " models");
        // The dungeon can't be drawn without its pieces
        return hasPlaceholder("env_floor_a1") && hasPlaceholder("env_wall_a1");
    }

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

    const mge::GpuModel& Kit::actPiece(const char* piece, int act) const {
        return model(std::string("env_") + piece + "_a" + std::to_string(std::clamp(act, 0, kActs - 1) + 1));
    }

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
        case PieceKind::WoodLogs: return &model("prop_logs");
        case PieceKind::StoneChunks: return &model("prop_stone_chunks");
        case PieceKind::Textiles: return &model("prop_textiles");
        case PieceKind::PartsPile: return &model("prop_parts");
        }
        return nullptr;
    }

} // namespace hd
