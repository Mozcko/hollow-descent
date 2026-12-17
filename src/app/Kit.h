#pragma once

#include "game/Dungeon.h"

#include <mge/graphics/GpuModel.h>

#include <array>
#include <map>
#include <string>

// The KayKit models the game uses (CC0, assets/kaykit), uploaded once. Release with clear() before the GPU
// device goes away.
namespace hd {

    class Kit {
    public:
        bool load(mge::GpuDevice& device);
        void clear();

        const mge::GpuModel& hero(PlayerClass c) const { return m_heroes[std::size_t(c)]; }
        const mge::GpuModel& skeleton(EnemyKind kind) const;
        const mge::GpuModel& gear(WeaponId w) const { return m_gear[std::size_t(w)]; }
        const mge::GpuModel& shield() const { return m_shield; }
        const mge::GpuModel& spellbook() const { return m_spellbook; }

        // The model of a dungeon piece; floors change with the act
        const mge::GpuModel* piece(PieceKind kind, int act) const;
        // Wall torches, banners and the bonfire: our own props (assets/game/props) when present, else KayKit
        const mge::GpuModel& torch() const { return own("prop_torch_wall", m_torch); }
        const mge::GpuModel& banner(int variant) const {
            const std::size_t v = std::size_t(variant) % m_banners.size();
            return own(std::string("prop_banner_") + char('a' + v), m_banners[v]);
        }
        const mge::GpuModel& chest(ChestKind kind) const {
            return kind == ChestKind::Golden ? m_chestGold : m_chest;
        }
        const mge::GpuModel& coins() const { return m_coins; }
        const mge::GpuModel& bonfire() const { return own("prop_bonfire", m_bonfireSword); }
        const mge::GpuModel& breakable(BreakableKind kind) const {
            return kind == BreakableKind::Barrel ? m_barrel : m_crates;
        }
        // Traps, gates and the trapdoor grate: our own act pieces (assets/game/env) when present, else KayKit
        const mge::GpuModel& spikes(int act) const { return ownPiece("spikes", act, m_spikes); }
        const mge::GpuModel& gate(int act) const { return ownPiece("gate", act, m_gate); }
        const mge::GpuModel& grate(bool open, int act) const {
            return open ? ownPiece("grate_open", act, m_grateOpen) : ownPiece("grate", act, m_grateClosed);
        }
        // Quaternius placeholders by name (assets/placeholder/<name>.gltf); an empty model if missing
        const mge::GpuModel& placeholder(const std::string& name) const;
        bool hasPlaceholder(const std::string& name) const { return m_placeholders.count(name) != 0; }

        const mge::GpuModel& item(ItemKind kind) const { return m_items[std::size_t(kind)]; }
        const mge::GpuModel& souls() const { return m_souls; }

        const mge::GpuModel& blade() const { return m_blade; }
        const mge::GpuModel& axe() const { return m_axe; }
        const mge::GpuModel& staff() const { return m_staff; }
        const mge::GpuModel& smallShield() const { return m_smallShield; }
        const mge::GpuModel& largeShield() const { return m_largeShield; }

    private:
        bool loadModel(mge::GpuDevice& device, const std::string& path, mge::GpuModel& out);
        // The own or placeholder model called `name` if it was loaded, else `fallback`
        const mge::GpuModel& own(const std::string& name, const mge::GpuModel& fallback) const {
            const auto it = m_placeholders.find(name);
            return it != m_placeholders.end() ? it->second : fallback;
        }
        // assets/game/env/env_<piece>_a<act + 1>.glb if it was loaded, else `fallback`
        const mge::GpuModel& ownPiece(const char* piece, int act, const mge::GpuModel& fallback) const;

        std::map<std::string, mge::GpuModel> m_placeholders;
        std::array<mge::GpuModel, kClassCount> m_heroes;
        std::array<mge::GpuModel, kWeaponCount> m_gear;
        mge::GpuModel m_shield, m_spellbook;
        std::array<mge::GpuModel, 4> m_skeletons;             // Minion, Warrior, Rogue, Mage
        std::array<std::array<mge::GpuModel, 2>, 3> m_floors; // [act][Floor, FloorAlt]
        mge::GpuModel m_wall, m_wallCracked, m_pillar, m_column, m_candles;
        mge::GpuModel m_barrel, m_crates, m_spikes, m_gate, m_grateOpen, m_grateClosed;
        mge::GpuModel m_torch;
        std::array<mge::GpuModel, 3> m_items; // Map, Compass, Lantern
        mge::GpuModel m_souls, m_anvil, m_grindstone, m_goldBars, m_ironBars, m_logs, m_stone, m_textiles,
            m_parts;
        std::array<mge::GpuModel, 3> m_banners;
        mge::GpuModel m_chest, m_chestGold, m_coins, m_bonfireSword;
        mge::GpuModel m_blade, m_axe, m_staff, m_smallShield, m_largeShield;
    };

} // namespace hd
