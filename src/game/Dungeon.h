#pragma once

#include <mge/core/nav/NavMesh.h>
#include <mge/physics/MeshCollider.h>
#include <mge/procgen/MeshData.h>

#include <glm/glm.hpp>

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

// Procedural dungeon floors on a grid of 4 m cells (the size of KayKit's large floor tiles and walls).
// Headless and deterministic: the same seed and depth always give the same floor. Units are metres, y up;
// cell (x, z) covers [x * 4, x * 4 + 4) × [z * 4, z * 4 + 4) on the ground plane.
namespace hd {

    inline constexpr float kCell = 4.0f;
    inline constexpr float kWallHeight = 4.0f;
    inline constexpr float kWallThickness = 1.0f;

    // Floors with a boss guarding the way down: every third floor; the last one ends the run
    inline constexpr int kFloorsPerAct = 3;
    inline constexpr int kFinalDepth = 9;
    inline bool isBossDepth(int depth) {
        return depth % kFloorsPerAct == 0;
    }
    inline int actOf(int depth) {
        return (depth - 1) / kFloorsPerAct; // 0, 1, 2
    }

    enum class EnemyKind : std::uint8_t {
        Minion,
        Warrior,
        Rogue,
        Mage,
        Boss
    };

    // A rectangle of cells
    struct Room {
        glm::ivec2 min{0}; // Inclusive
        glm::ivec2 max{0}; // Exclusive
        glm::ivec2 size() const { return max - min; }
        int area() const { return size().x * size().y; }
        glm::vec3 center() const;
        bool contains(const glm::ivec2& c) const {
            return c.x >= min.x && c.y >= min.y && c.x < max.x && c.y < max.y;
        }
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
        Barrel,
        Crates,
        Column,
        Grate // The way down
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
        int room = 0;
    };

    struct ChestSpawn {
        glm::vec3 position{0.0f};
        float yaw = 0.0f;
    };

    // Axis-aligned box: walls, pillars and props (collision and navmesh holes)
    struct Obstacle {
        glm::vec3 center{0.0f};
        glm::vec3 size{1.0f};
    };

    struct DungeonSettings {
        int width = 14; // Cells
        int height = 14;
        int roomAttempts = 80;
        int maxRooms = 9;
        float extraLoops = 0.3f; // Chance per room of a second corridor (loops instead of a tree)
    };

    class Dungeon {
    public:
        static Dungeon generate(std::uint32_t seed, int depth, const DungeonSettings& settings = {});

        int width() const { return m_width; }
        int height() const { return m_height; }
        bool floor(const glm::ivec2& c) const;
        const std::vector<Room>& rooms() const { return m_rooms; }
        int startRoom() const { return 0; }
        int exitRoom() const { return m_exitRoom; }
        int depth() const { return m_depth; }
        bool bossFloor() const { return isBossDepth(m_depth); }

        glm::vec3 playerStart() const { return m_playerStart; }
        glm::vec3 bonfire() const { return m_bonfire; }
        glm::vec3 exit() const { return m_exit; }
        const std::vector<Piece>& pieces() const { return m_pieces; }
        const std::vector<EnemySpawn>& enemies() const { return m_enemies; }
        const std::vector<ChestSpawn>& chests() const { return m_chests; }
        const std::vector<Obstacle>& obstacles() const { return m_obstacles; }
        // Where the echo of a past run lies on this depth (a room that is neither the start nor the exit)
        glm::vec3 echoSpot() const { return m_echoSpot; }

        const mge::MeshCollider& collider() const { return m_collider; }
        const mge::NavMesh& navmesh() const { return m_navmesh; }

        static glm::vec3 cellCenter(const glm::ivec2& c) {
            return {(float(c.x) + 0.5f) * kCell, 0.0f, (float(c.y) + 0.5f) * kCell};
        }
        static glm::ivec2 cellAt(const glm::vec3& p) {
            return {int(std::floor(p.x / kCell)), int(std::floor(p.z / kCell))};
        }
        // Cells on the shortest walk from a to b (-1 if unreachable)
        int walkDistance(const glm::ivec2& a, const glm::ivec2& b) const;
        // ASCII map for tests and logs: '#' solid, '.' floor, 'S' start room, 'X' exit room
        std::string toString() const;

    private:
        void carveRoom(const Room& room);
        void carveCorridor(const glm::ivec2& a, const glm::ivec2& b, bool horizontalFirst);
        void placeContent(std::uint32_t seed);
        void buildPieces(std::uint32_t seed);
        void buildCollision();
        void buildNavmesh();
        bool blocked(const glm::vec2& p, float margin) const;
        bool freeSpot(const glm::vec3& p, float margin) const;

        int m_width = 0;
        int m_height = 0;
        int m_depth = 1;
        std::vector<std::uint8_t> m_cells; // 1 = floor
        std::vector<Room> m_rooms;
        int m_exitRoom = 0;
        glm::vec3 m_playerStart{0.0f};
        glm::vec3 m_bonfire{0.0f};
        glm::vec3 m_exit{0.0f};
        glm::vec3 m_echoSpot{0.0f};
        std::vector<Piece> m_pieces;
        std::vector<EnemySpawn> m_enemies;
        std::vector<ChestSpawn> m_chests;
        std::vector<Obstacle> m_obstacles;
        mge::MeshCollider m_collider;
        mge::NavMesh m_navmesh;
    };

} // namespace hd
