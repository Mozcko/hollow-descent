#pragma once

#include "game/Dungeon.h"

#include <mge/graphics/GpuModel.h>

#include <array>
#include <string>

// The KayKit models the game uses (CC0, assets/kaykit), uploaded once. Release with clear() before the GPU
// device goes away.
namespace hd {

    class Kit {
    public:
        bool load(mge::GpuDevice& device);
        void clear();

        const mge::GpuModel& knight() const { return m_knight; }
        const mge::GpuModel& skeleton(EnemyKind kind) const;
        // The model of a dungeon piece; floors change with the act
        const mge::GpuModel* piece(PieceKind kind, int act) const;
        const mge::GpuModel& torch() const { return m_torch; }
        const mge::GpuModel& banner(int variant) const {
            return m_banners[std::size_t(variant) % m_banners.size()];
        }
        const mge::GpuModel& chest() const { return m_chest; }
        const mge::GpuModel& chestGold() const { return m_chestGold; }
        const mge::GpuModel& coins() const { return m_coins; }
        const mge::GpuModel& bonfireSword() const { return m_bonfireSword; }
        const mge::GpuModel& candles() const { return m_candles; }

        const mge::GpuModel& blade() const { return m_blade; }
        const mge::GpuModel& axe() const { return m_axe; }
        const mge::GpuModel& staff() const { return m_staff; }
        const mge::GpuModel& smallShield() const { return m_smallShield; }
        const mge::GpuModel& largeShield() const { return m_largeShield; }

    private:
        bool loadModel(mge::GpuDevice& device, const std::string& path, mge::GpuModel& out);

        mge::GpuModel m_knight;
        std::array<mge::GpuModel, 4> m_skeletons;             // Minion, Warrior, Rogue, Mage (boss = warrior)
        std::array<std::array<mge::GpuModel, 2>, 3> m_floors; // [act][Floor, FloorAlt]
        mge::GpuModel m_wall, m_wallCracked, m_pillar, m_barrel, m_crates, m_column, m_grate;
        mge::GpuModel m_torch;
        std::array<mge::GpuModel, 3> m_banners;
        mge::GpuModel m_chest, m_chestGold, m_coins, m_bonfireSword, m_candles;
        mge::GpuModel m_blade, m_axe, m_staff, m_smallShield, m_largeShield;
    };

} // namespace hd
