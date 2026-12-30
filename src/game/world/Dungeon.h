#pragma once

#include "game/core/RoomEvents.h"
#include "game/core/Types.h"

#include <mge/core/nav/NavMesh.h>
#include <mge/physics/MeshCollider.h>

#include <glm/glm.hpp>

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

// Procedural dungeon floors on a grid of 4 m cells (the size of the floor tiles and walls).
// Deterministic: the same seed and depth always give the same floor. Units are metres, y up; cell (x, z)
// covers [x * 4, x * 4 + 4) × [z * 4, z * 4 + 4) on the ground plane.
//
// Like The Binding of Isaac, every floor has a start room (here, a bonfire), ordinary rooms, a treasure
// room, sometimes a shrine, and a boss room whose gates close during the fight. The way down (a trapdoor)
// opens in the middle of the boss room once the boss is dead.
namespace hd {

    inline constexpr float kCell = 4.0f;
    inline constexpr float kWallHeight = 4.0f;
    inline constexpr float kWallThickness = 1.0f;
    inline constexpr float kAltarChance = 0.35f;     // Of a floor having a soul altar
    inline constexpr float kMerchantChance = 0.3f;   // …and the Peddler
    inline constexpr float kChallengeChance = 0.45f; // …and a challenge room, from floor 2
    inline constexpr float kCursedChance = 0.25f;    // Of a wooden chest being a cursed one, from floor 2

    enum class RoomType : std::uint8_t {
        Start,
        Normal,
        Treasure,
        Shrine,
        Boss,
        Forge,    // An anvil: weapons are upgraded with souls
        Altar,    // A soul altar: a few things for souls, no one minding it
        Merchant, // The Peddler, with his wares
        Challenge // Shuts and sends waves when its chest is opened
    };

    // A rectangle of cells
    struct Room {
        glm::ivec2 min{0}; // Inclusive
        glm::ivec2 max{0}; // Exclusive
        RoomType type = RoomType::Normal;
        int links = 0; // Corridors generation dug to it: 1 = a dead end, a side branch off the way through
        glm::ivec2 size() const { return max - min; }
        int area() const { return size().x * size().y; }
        glm::vec3 center() const;
        bool contains(const glm::ivec2& c) const {
            return c.x >= min.x && c.y >= min.y && c.x < max.x && c.y < max.y;
        }
        // Inside the room, at least `margin` metres from its edges
        bool containsPoint(const glm::vec3& p, float margin = 0.0f) const;
    };

    // What the view places: each kind maps to a model of the kit. yaw in radians (0 = facing +z)
    enum class PieceKind : std::uint8_t {
        Floor,
        FloorAlt,
        Wall,
        WallCracked,
        WallTorch, // A wall with a mounted torch (the view adds a light)
        WallBanner,
        Pillar,
        Column,
        Candles, // Shrine and boss room dressing
        // Forge
        Anvil,
        Grindstone,
        // Decoration with collision
        GoldBars,
        IronBars,
        WoodLogs,
        StoneChunks,
        Textiles,
        PartsPile,
        // Shops
        SoulAltar,
        MerchantGoods, // The Peddler's pack and crates beside him
    };
    struct Piece {
        PieceKind kind;
        glm::vec3 position{0.0f};
        float yaw = 0.0f;
    };

    struct EnemySpawn {
        EnemyKind kind = EnemyKind::Minion;
        glm::vec3 position{0.0f};
        float yaw = 0.0f;
        int room = -1;
        Elite elite = Elite::None, elite2 = Elite::None;
        bool lurking = false;  // Part of an ambush
        bool champion = false; // Guards the golden chest (ChampionRules)
    };

    enum class ChestKind : std::uint8_t {
        Wooden,   // Relic choice, mostly common
        Golden,   // The treasure room's: mostly rare
        Shrine,   // An altar: cursed relics, or a pact
        Cursed,   // Two choices, and a curse until the next floor
        Challenge // In the middle of its room: opening it brings the waves
    };
    struct ChestSpawn {
        glm::vec3 position{0.0f};
        float yaw = 0.0f;
        ChestKind kind = ChestKind::Wooden;
    };

    struct ItemSpawn {
        glm::vec3 position{0.0f};
        ItemKind kind = ItemKind::Map;
    };

    struct WeaponSpawn {
        glm::vec3 position{0.0f};
        WeaponId weapon = WeaponId::Sword;
    };

    struct TabletSpawn {
        glm::vec3 position{0.0f};
        float yaw = 0.0f;
        int codexId = 0;
        int lesson = -1; // One of the first floor's lessons (core/Lessons.h) instead of the codex
    };

    // Something to try (core/RoomEvents.h)
    struct RoomEventSpawn {
        RoomEvent kind = RoomEvent::Spring;
        glm::vec3 position{0.0f};
        float yaw = 0.0f;
    };

    // A 4 × 4 m tile of spikes that rises and sinks in a cycle
    struct SpikeTrap {
        glm::vec3 center{0.0f};
        float phase = 0.0f; // Offset into the cycle, seconds
    };

    enum class BreakableKind : std::uint8_t {
        Barrel,
        Crates
    };
    struct BreakableSpawn {
        BreakableKind kind = BreakableKind::Barrel;
        glm::vec3 position{0.0f};
        float yaw = 0.0f;
    };

    // An opening of the boss room (or a challenge room), closed by a gate during the fight
    struct Gate {
        glm::vec3 position{0.0f}; // Edge midpoint
        float yaw = 0.0f;         // Facing into the room
        int room = -1;
    };

    // Axis-aligned box: walls, pillars, props, gates (collision and navmesh holes)
    struct Obstacle {
        glm::vec3 center{0.0f};
        glm::vec3 size{1.0f};
        int breakable = -1; // Index into breakables() (gone when broken)
        bool gate = false;  // Solid only while the gates of its room are closed
        int room = -1;      // A gate's
    };

    struct DungeonSettings {
        int width = 14; // Cells
        int height = 14;
        int roomAttempts = 80;
        int maxRooms = 9;
        // What the descent levels change
        int elitesFromAct = 1;     // The first stratum with elites
        float eliteChance = 0.08f; // Per room and stratum
        bool doubleElites = false; // All of them carry two modifiers
        bool lessons = false;      // The first floor teaches
        int extraThreat = 0;       // In every room's budget
        float extraLoops = 0.3f;   // Chance per room of a second corridor (loops instead of a tree)

        // Floors grow with the stratum: 12, 14, 16 and 18 rooms, on a grid that keeps them as spread out
        static DungeonSettings forDepth(int depth);
    };

    class Dungeon {
    public:
        static Dungeon generate(std::uint32_t seed, int depth) {
            return generate(seed, depth, DungeonSettings::forDepth(depth));
        }
        static Dungeon generate(std::uint32_t seed, int depth, const DungeonSettings& settings);

        int width() const { return m_width; }
        int height() const { return m_height; }
        bool floor(const glm::ivec2& c) const;
        // True when the straight line a → b (ground plane) crosses only floor cells: no wall between them
        bool lineOfSight(const glm::vec3& a, const glm::vec3& b) const;
        const std::vector<Room>& rooms() const { return m_rooms; }
        int bossRoom() const { return m_bossRoom; }
        int roomAt(const glm::ivec2& cell) const; // -1 in corridors
        int depth() const { return m_depth; }

        glm::vec3 playerStart() const { return m_playerStart; }
        glm::vec3 bonfire() const { return m_bonfire; }
        // The way down: the centre of a cell next to the boss room's middle (a whole floor tile of its own)
        glm::vec3 trapdoor() const { return cellCenter(trapdoorCell()); }
        glm::ivec2 trapdoorCell() const {
            const Room& r = m_rooms[std::size_t(m_bossRoom)];
            return r.min + r.size() / 2;
        }
        const std::vector<Piece>& pieces() const { return m_pieces; }
        const std::vector<EnemySpawn>& enemies() const { return m_enemies; }
        const std::vector<ChestSpawn>& chests() const { return m_chests; }
        const std::vector<WeaponSpawn>& weapons() const { return m_weapons; }
        const std::vector<ItemSpawn>& items() const { return m_items; }
        // The anvil of the forge room (only when hasForge())
        bool hasForge() const { return m_hasForge; }
        glm::vec3 forge() const { return m_forge; }
        // The shops (only when has…): the altar's front, and where the Peddler stands
        bool hasAltar() const { return m_hasAltar; }
        glm::vec3 altar() const { return m_altar; }
        bool hasMerchant() const { return m_hasMerchant; }
        glm::vec3 merchant() const { return m_merchant; }
        bool hasLyra() const { return m_hasLyra; }
        glm::vec3 lyra() const { return m_lyra; }
        bool hasKrag() const { return m_hasKrag; }
        glm::vec3 krag() const { return m_krag; }
        const std::vector<TabletSpawn>& tablets() const { return m_tablets; }
        const std::vector<RoomEventSpawn>& events() const { return m_events; }
        const std::vector<SpikeTrap>& traps() const { return m_traps; }
        const std::vector<BreakableSpawn>& breakables() const { return m_breakables; }
        const std::vector<Gate>& gates() const { return m_gates; }
        const std::vector<Obstacle>& obstacles() const { return m_obstacles; }

        const mge::MeshCollider& collider() const { return m_collider; }
        const mge::NavMesh& navmesh() const { return m_navmesh; }

        // Changing what is solid rebuilds the collision mesh (the navmesh keeps the props as holes)
        void setGatesClosed(bool closed, int room = -1); // -1: the boss room
        bool gatesClosed(int room = -1) const { return m_closedRoom == (room < 0 ? m_bossRoom : room); }
        bool freeSpot(const glm::vec3& p, float margin) const; // Floor, with nothing solid that near
        void breakProp(int breakable);
        bool propBroken(int breakable) const { return m_broken[std::size_t(breakable)]; }

        static glm::vec3 cellCenter(const glm::ivec2& c) {
            return {(float(c.x) + 0.5f) * kCell, 0.0f, (float(c.y) + 0.5f) * kCell};
        }
        static glm::ivec2 cellAt(const glm::vec3& p) {
            return {int(std::floor(p.x / kCell)), int(std::floor(p.z / kCell))};
        }
        // Cells on the shortest walk from a to b (-1 if unreachable)
        int walkDistance(const glm::ivec2& a, const glm::ivec2& b) const;
        // ASCII map for tests and logs: '#' solid, '.' corridor, 'S' start, 'B' boss, 'T' treasure, 'H'
        // shrine, 'r' room, '^' spikes
        std::string toString() const;

    private:
        void carveRoom(const Room& room);
        void carveCorridor(const glm::ivec2& a, const glm::ivec2& b, bool horizontalFirst);
        void buildPieces(std::uint32_t seed);
        void placeContent(std::uint32_t seed);
        void buildCollision();
        void buildNavmesh();
        bool blocked(const glm::vec2& p, float margin) const;
        bool trapAt(const glm::ivec2& cell) const;

        int m_width = 0;
        int m_height = 0;
        int m_depth = 1;
        std::vector<std::uint8_t> m_cells; // 1 = floor
        std::vector<Room> m_rooms;
        int m_bossRoom = 1;
        glm::vec3 m_playerStart{0.0f};
        glm::vec3 m_bonfire{0.0f};
        std::vector<Piece> m_pieces;
        std::vector<EnemySpawn> m_enemies;
        std::vector<ChestSpawn> m_chests;
        std::vector<WeaponSpawn> m_weapons;
        std::vector<ItemSpawn> m_items;
        bool m_hasForge = false;
        glm::vec3 m_forge{0.0f};
        bool m_hasAltar = false, m_hasMerchant = false;
        glm::vec3 m_altar{0.0f}, m_merchant{0.0f};
        bool m_hasLyra = false, m_hasKrag = false;
        glm::vec3 m_lyra{0.0f}, m_krag{0.0f};
        std::vector<TabletSpawn> m_tablets;
        std::vector<RoomEventSpawn> m_events;
        std::vector<SpikeTrap> m_traps;
        std::vector<BreakableSpawn> m_breakables;
        std::vector<bool> m_broken;
        std::vector<Gate> m_gates;
        int m_closedRoom = -1; // The room whose gates are shut
        DungeonSettings m_settings;
        std::vector<Obstacle> m_obstacles;
        mge::MeshCollider m_collider;
        mge::NavMesh m_navmesh;
    };

} // namespace hd
