#pragma once

#include "game/world/Dungeon.h"

#include <mge/graphics/GpuModel.h>
#include <mge/graphics/TextureCache.h>

#include <map>
#include <string>

// The models the game draws (assets/game/{characters,weapons,props,env}), uploaded once and found by name.
// Release with clear() before the GPU device goes away.
namespace hd {

    class Kit {
    public:
        bool load(mge::GpuDevice& device);
        void clear();

        // The model of a dungeon piece in an act (nullptr for pieces the view draws itself)
        const mge::GpuModel* piece(PieceKind kind, int act) const;
        const mge::GpuModel& torch() const { return model("prop_torch_wall"); }
        const mge::GpuModel& banner(int variant) const {
            return model(std::string("prop_banner_") + char('a' + variant % 3));
        }
        const mge::GpuModel& bonfire() const { return model("prop_bonfire"); }
        // Traps, gates and the trapdoor grate change with the act
        const mge::GpuModel& spikes(int act) const { return actPiece("spikes", act); }
        const mge::GpuModel& gate(int act) const { return actPiece("gate", act); }
        const mge::GpuModel& grate(bool open, int act) const {
            return actPiece(open ? "grate_open" : "grate", act);
        }
        const mge::GpuModel& item(ItemKind kind) const {
            static const char* names[] = {"prop_item_map", "prop_item_compass", "prop_item_lantern",
                                          "prop_item_wayfinder_bell", "prop_item_pact_signet"};
            return model(names[std::size_t(kind)]);
        }
        const mge::GpuModel& souls() const { return model("prop_souls"); }
        const mge::GpuModel& consumable(Consumable c) const {
            static const char* names[] = {
                "prop_item_ember_oil",     "prop_item_ash_ward",    "prop_item_soul_lure",
                "prop_item_clear_draught", "prop_item_firebomb",    "prop_item_throwing_knife",
                "prop_item_frost_flask",   "prop_item_iron_elixir", "prop_item_arcane_tonic",
                "prop_item_soul_shard",    "prop_item_venom_dart",
            };
            static_assert(sizeof(names) / sizeof(names[0]) == kConsumableCount);
            return model(names[std::size_t(c)]);
        }

        // Any model by name; an empty model (and a warning) if it is missing
        const mge::GpuModel& model(const std::string& name) const;
        bool hasModel(const std::string& name) const { return m_models.count(name) != 0; }

    private:
        // assets/game/env/env_<piece>_a<act + 1>.glb
        const mge::GpuModel& actPiece(const char* piece, int act) const;
        // A corner decoration in the stratum's own look (prop_<name>_a<act+1>), or the common one
        // (prop_<name>)
        const mge::GpuModel& decor(const std::string& base, int act) const;

        // Every model goes through it: the packs share a few texture files, each uploaded once
        mge::TextureCache m_textures;
        std::map<std::string, mge::GpuModel> m_models;
    };

} // namespace hd
