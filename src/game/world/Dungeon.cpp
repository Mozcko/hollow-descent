#include "game/world/Dungeon.h"

#include "game/world/Encounters.h"
#include "game/core/Lessons.h"

#include "game/core/Rules.h"

#include <mge/core/Random.h>
#include <mge/procgen/MeshData.h>
#include <mge/procgen/MeshOps.h>
#include <mge/procgen/Primitives.h>

#include <algorithm>
#include <limits>
#include <array>
#include <cmath>
#include <queue>

namespace hd {

    namespace {
        constexpr float kPi = 3.14159265f;
        constexpr std::array<glm::ivec2, 4> kDirs{glm::ivec2(0, 1), glm::ivec2(0, -1), glm::ivec2(1, 0),
                                                  glm::ivec2(-1, 0)};

        int randRange(mge::Pcg32& rng, int lo, int hi) { // [lo, hi]
            return lo + int(rng.nextBounded(std::uint32_t(hi - lo + 1)));
        }
        float randFloat(mge::Pcg32& rng, float lo, float hi) {
            return lo + (hi - lo) * rng.nextFloat01();
        }
    } // namespace

    glm::vec3 Room::center() const {
        return {float(min.x + max.x) * 0.5f * kCell, 0.0f, float(min.y + max.y) * 0.5f * kCell};
    }

    bool Room::containsPoint(const glm::vec3& p, float margin) const {
        return p.x >= float(min.x) * kCell + margin && p.x <= float(max.x) * kCell - margin &&
               p.z >= float(min.y) * kCell + margin && p.z <= float(max.y) * kCell - margin;
    }

    DungeonSettings DungeonSettings::forDepth(int depth) {
        static constexpr std::array<int, kActs> kRooms{12, 14, 16, 18};
        static constexpr std::array<int, kActs> kSide{17, 18, 20, 21};
        const std::size_t act = std::size_t(std::clamp(actOf(depth), 0, kActs - 1));
        DungeonSettings s;
        s.width = s.height = kSide[act];
        s.maxRooms = kRooms[act];
        s.roomAttempts = 240;
        return s;
    }

    // True for a walkable cell (rooms and corridors); outside the grid is solid
    bool Dungeon::floor(const glm::ivec2& c) const {
        if (c.x < 0 || c.y < 0 || c.x >= m_width || c.y >= m_height) return false;
        return m_cells[std::size_t(c.y * m_width + c.x)] != 0;
    }

    // The room containing a cell, or -1 (a corridor or rock)
    int Dungeon::roomAt(const glm::ivec2& cell) const {
        for (std::size_t i = 0; i < m_rooms.size(); ++i)
            if (m_rooms[i].contains(cell)) return int(i);
        return -1;
    }

    bool Dungeon::trapAt(const glm::ivec2& cell) const {
        return std::any_of(m_traps.begin(), m_traps.end(),
                           [&](const SpikeTrap& t) { return cellAt(t.center) == cell; });
    }

    // Opens a room's cells
    void Dungeon::carveRoom(const Room& room) {
        for (int z = room.min.y; z < room.max.y; ++z)
            for (int x = room.min.x; x < room.max.x; ++x) m_cells[std::size_t(z * m_width + x)] = 1;
    }

    // Opens an L-shaped corridor between two cells (along x then z, or z then x)
    void Dungeon::carveCorridor(const glm::ivec2& a, const glm::ivec2& b, bool horizontalFirst) {
        glm::ivec2 p = a;
        auto carve = [&] { m_cells[std::size_t(p.y * m_width + p.x)] = 1; };
        carve();
        auto walkX = [&] {
            while (p.x != b.x) {
                p.x += b.x > p.x ? 1 : -1;
                carve();
            }
        };
        auto walkZ = [&] {
            while (p.y != b.y) {
                p.y += b.y > p.y ? 1 : -1;
                carve();
            }
        };
        if (horizontalFirst) {
            walkX();
            walkZ();
        } else {
            walkZ();
            walkX();
        }
    }

    // Steps from a to b over floor cells (breadth-first search); used to keep the boss far from the start
    int Dungeon::walkDistance(const glm::ivec2& a, const glm::ivec2& b) const {
        if (!floor(a) || !floor(b)) return -1;
        std::vector<int> dist(m_cells.size(), -1);
        std::queue<glm::ivec2> open;
        dist[std::size_t(a.y * m_width + a.x)] = 0;
        open.push(a);
        while (!open.empty()) {
            const glm::ivec2 c = open.front();
            open.pop();
            const int d = dist[std::size_t(c.y * m_width + c.x)];
            if (c == b) return d;
            for (const glm::ivec2& dir : kDirs) {
                const glm::ivec2 n = c + dir;
                if (!floor(n) || dist[std::size_t(n.y * m_width + n.x)] >= 0) continue;
                dist[std::size_t(n.y * m_width + n.x)] = d + 1;
                open.push(n);
            }
        }
        return -1;
    }

    // Generates a floor, Isaac-style, on a grid of 4 m cells. The same seed and depth always give the same
    // floor:
    //   1. place the start room (2x2) and the boss room (4x4), then as many ordinary rooms as fit;
    //   2. join every room to its nearest earlier one with corridors (a tree, sometimes with loops); the boss
    //      room hangs off the end;
    //   3. give some rooms a role: treasure, shrine, forge, soul altar, the Peddler;
    //   4. scatter spike traps;
    //   5. build the wall / floor pieces the view draws, the content (creatures, chests, props), the
    //   collision
    //      and the navmesh.
    // A layout that fails a check (too few rooms, boss too close) is thrown away and tried again.
    Dungeon Dungeon::generate(std::uint32_t seed, int depth, const DungeonSettings& settings) {
        for (std::uint32_t attempt = 0;; ++attempt) {
            Dungeon d;
            d.m_width = settings.width;
            d.m_height = settings.height;
            d.m_depth = depth;
            d.m_settings = settings;
            d.m_cells.assign(std::size_t(d.m_width * d.m_height), 0);
            mge::Pcg32 rng(mge::hash2i(int(seed), depth, 0x5eedu + attempt), 7);

            auto overlaps = [&](const Room& r) {
                for (const Room& o : d.m_rooms)
                    if (r.min.x - 1 < o.max.x && r.max.x + 1 > o.min.x && r.min.y - 1 < o.max.y &&
                        r.max.y + 1 > o.min.y)
                        return true;
                return false;
            };
            auto tryPlace = [&](glm::ivec2 size, RoomType type) {
                for (int i = 0; i < 30; ++i) {
                    Room r;
                    r.min = {randRange(rng, 1, d.m_width - 1 - size.x),
                             randRange(rng, 1, d.m_height - 1 - size.y)};
                    r.max = r.min + size;
                    r.type = type;
                    if (!overlaps(r)) {
                        d.m_rooms.push_back(r);
                        return true;
                    }
                }
                return false;
            };
            if (!tryPlace({2, 2}, RoomType::Start) || !tryPlace({4, 4}, RoomType::Boss)) continue;
            for (int i = 0; i < settings.roomAttempts && int(d.m_rooms.size()) < settings.maxRooms; ++i)
                tryPlace({randRange(rng, 2, 4) + (rng.nextFloat01() < 0.15f ? 1 : 0),
                          randRange(rng, 2, 3) + (rng.nextFloat01() < 0.3f ? 1 : 0)},
                         RoomType::Normal);
            if (int(d.m_rooms.size()) < std::max(6, settings.maxRooms * 3 / 4)) continue;

            for (const Room& r : d.m_rooms) d.carveRoom(r);
            auto cellOf = [&](const Room& r) {
                return glm::ivec2(randRange(rng, r.min.x, r.max.x - 1), randRange(rng, r.min.y, r.max.y - 1));
            };
            // Each room joins its nearest earlier room (a tree, loops sometimes). The boss room (index 1) is
            // left out and joined last, to its nearest ordinary room, so it hangs off the far end of the map
            for (std::size_t i = 2; i < d.m_rooms.size(); ++i) {
                std::vector<std::pair<float, std::size_t>> byDistance;
                for (std::size_t j = 0; j < i; ++j)
                    if (j != 1)
                        byDistance.emplace_back(glm::length(d.m_rooms[i].center() - d.m_rooms[j].center()),
                                                j);
                std::sort(byDistance.begin(), byDistance.end());
                d.carveCorridor(cellOf(d.m_rooms[i]), cellOf(d.m_rooms[byDistance[0].second]),
                                rng.nextFloat01() < 0.5f);
                ++d.m_rooms[i].links;
                ++d.m_rooms[byDistance[0].second].links;
                if (byDistance.size() > 1 && rng.nextFloat01() < settings.extraLoops) {
                    d.carveCorridor(cellOf(d.m_rooms[i]), cellOf(d.m_rooms[byDistance[1].second]),
                                    rng.nextFloat01() < 0.5f);
                    ++d.m_rooms[i].links;
                    ++d.m_rooms[byDistance[1].second].links;
                }
            }
            {
                std::size_t nearest = 2;
                for (std::size_t j = 2; j < d.m_rooms.size(); ++j)
                    if (glm::length(d.m_rooms[j].center() - d.m_rooms[1].center()) <
                        glm::length(d.m_rooms[nearest].center() - d.m_rooms[1].center()))
                        nearest = j;
                d.carveCorridor(cellOf(d.m_rooms[1]), cellOf(d.m_rooms[nearest]), rng.nextFloat01() < 0.5f);
                ++d.m_rooms[1].links;
                ++d.m_rooms[nearest].links;
            }
            // The boss room must be a real walk from the bonfire
            const glm::ivec2 startCell = d.m_rooms[0].min;
            if (d.walkDistance(startCell, d.m_rooms[1].min) < 6) continue;

            // A treasure room, at the end of a side branch when there is one (a reward for exploring), and
            // sometimes a shrine
            std::vector<std::size_t> others, deadEnds;
            for (std::size_t i = 2; i < d.m_rooms.size(); ++i) {
                if (d.m_rooms[i].links == 1) deadEnds.push_back(others.size());
                others.push_back(i);
            }
            const std::size_t treasure = deadEnds.empty()
                                             ? rng.nextBounded(std::uint32_t(others.size()))
                                             : deadEnds[rng.nextBounded(std::uint32_t(deadEnds.size()))];
            d.m_rooms[others[treasure]].type = RoomType::Treasure;
            others.erase(others.begin() + std::ptrdiff_t(treasure));
            if (rng.nextFloat01() < 0.45f && others.size() > 2) {
                const std::size_t shrine = rng.nextBounded(std::uint32_t(others.size()));
                d.m_rooms[others[shrine]].type = RoomType::Shrine;
                others.erase(others.begin() + std::ptrdiff_t(shrine));
            }
            // And sometimes a forge
            std::vector<std::size_t> roomy; // The forge needs space around the anvil
            for (const std::size_t i : others)
                if (d.m_rooms[i].size().x >= 3 && d.m_rooms[i].size().y >= 3) roomy.push_back(i);
            if (rng.nextFloat01() < 0.45f && others.size() > 2 && !roomy.empty())
                d.m_rooms[roomy[rng.nextBounded(std::uint32_t(roomy.size()))]].type = RoomType::Forge;
            // Sometimes a soul altar, sometimes the Peddler (their own random stream: the rest of the floor
            // stays as it was)
            {
                mge::Pcg32 shops(mge::hash2i(int(seed), depth, 0x5409u + attempt), 11);
                auto place = [&](RoomType type, float chance) {
                    std::vector<std::size_t> free;
                    for (const std::size_t i : others)
                        if (d.m_rooms[i].type == RoomType::Normal) free.push_back(i);
                    if (free.size() > 2 && shops.nextFloat01() < chance)
                        d.m_rooms[free[shops.nextBounded(std::uint32_t(free.size()))]].type = type;
                };
                place(RoomType::Altar, kAltarChance);
                place(RoomType::Merchant, kMerchantChance);
                // A challenge needs room to fight in: the biggest left, on some floors
                int widest = -1;
                for (const std::size_t i : others)
                    if (d.m_rooms[i].type == RoomType::Normal && d.m_rooms[i].size().x >= 3 &&
                        d.m_rooms[i].size().y >= 3 &&
                        (widest < 0 || d.m_rooms[i].area() > d.m_rooms[std::size_t(widest)].area()))
                        widest = int(i);
                if (depth >= 2 && widest >= 0 && shops.nextFloat01() < kChallengeChance)
                    d.m_rooms[std::size_t(widest)].type = RoomType::Challenge;
            }

            // Spike traps: in corridors, and one in some ordinary rooms (never next to the bonfire or the
            // gates)
            for (int z = 0; z < d.m_height; ++z)
                for (int x = 0; x < d.m_width; ++x) {
                    const glm::ivec2 c{x, z};
                    if (!d.floor(c) || d.roomAt(c) >= 0) continue;
                    bool nearSpecial = false;
                    for (const glm::ivec2& dir : kDirs) {
                        const int r = d.roomAt(c + dir);
                        if (r >= 0 && d.m_rooms[std::size_t(r)].type != RoomType::Normal) nearSpecial = true;
                    }
                    if (!nearSpecial && rng.nextFloat01() < 0.14f)
                        d.m_traps.push_back({cellCenter(c), randFloat(rng, 0.0f, 3.0f)});
                }
            for (const Room& r : d.m_rooms)
                if (r.type == RoomType::Normal && rng.nextFloat01() < 0.3f)
                    d.m_traps.push_back({cellCenter(cellOf(r)), randFloat(rng, 0.0f, 3.0f)});

            d.buildPieces(seed);
            d.placeContent(seed);
            d.buildCollision();
            d.buildNavmesh();
            return d;
        }
    }

    // Turns the grid into pieces for the view to draw (floors, walls, gates, pillars, room furniture) and the
    // obstacles that collide. Each special room places its own furniture here
    void Dungeon::buildPieces(std::uint32_t seed) {
        mge::Pcg32 rng(mge::hash2i(int(seed), m_depth, 0xdec0u), 11);
        for (int z = 0; z < m_height; ++z)
            for (int x = 0; x < m_width; ++x) {
                if (!floor({x, z}) || trapAt({x, z}) || glm::ivec2(x, z) == trapdoorCell()) continue;
                const PieceKind kind = rng.nextFloat01() < 0.2f ? PieceKind::FloorAlt : PieceKind::Floor;
                m_pieces.push_back({kind, cellCenter({x, z}), float(rng.nextBounded(4)) * kPi * 0.5f});
            }
        // Walls on every edge between a floor cell and a solid one, facing the floor; gates on the boss
        // room's openings
        for (int z = 0; z < m_height; ++z)
            for (int x = 0; x < m_width; ++x) {
                const glm::ivec2 c{x, z};
                if (!floor(c)) continue;
                const int room = roomAt(c);
                for (const glm::ivec2& dir : kDirs) {
                    const glm::vec3 inward(-float(dir.x), 0.0f, -float(dir.y));
                    const glm::vec3 edge = cellCenter(c) - inward * (kCell * 0.5f);
                    const float yaw = std::atan2(inward.x, inward.z);
                    const bool alongX = dir.x == 0;
                    const glm::vec3 wallSize = alongX ? glm::vec3(kCell, kWallHeight, kWallThickness)
                                                      : glm::vec3(kWallThickness, kWallHeight, kCell);
                    if (floor(c + dir)) {
                        const bool gated =
                            room >= 0 && (m_rooms[std::size_t(room)].type == RoomType::Boss ||
                                          m_rooms[std::size_t(room)].type == RoomType::Challenge);
                        if (gated && roomAt(c + dir) != room) {
                            m_gates.push_back({edge, yaw, room});
                            Obstacle gate{edge + glm::vec3(0.0f, kWallHeight * 0.5f, 0.0f), wallSize};
                            gate.gate = true;
                            gate.room = room;
                            m_obstacles.push_back(gate);
                        }
                        continue;
                    }
                    PieceKind kind = PieceKind::Wall;
                    const float r = rng.nextFloat01();
                    const bool decorated = room >= 0;
                    const float torches =
                        room >= 0 && m_rooms[std::size_t(room)].type == RoomType::Boss ? 0.35f : 0.16f;
                    if (decorated && r < torches)
                        kind = PieceKind::WallTorch;
                    else if (decorated && r < torches + 0.08f)
                        kind = PieceKind::WallBanner;
                    else if (r < 0.36f)
                        kind = PieceKind::WallCracked;
                    m_pieces.push_back({kind, edge, yaw});
                    m_obstacles.push_back({edge + glm::vec3(0.0f, kWallHeight * 0.5f, 0.0f), wallSize});
                }
            }
        // Pillars where walls meet at an angle, hiding the joints
        for (int vz = 0; vz <= m_height; ++vz)
            for (int vx = 0; vx <= m_width; ++vx) {
                const bool q00 = floor({vx - 1, vz - 1}), q10 = floor({vx, vz - 1}),
                           q01 = floor({vx - 1, vz}), q11 = floor({vx, vz});
                const int quadrants = int(q00) + int(q10) + int(q01) + int(q11);
                const bool north = q01 != q11, south = q00 != q10, east = q10 != q11, west = q00 != q01;
                const int walls = int(north) + int(south) + int(east) + int(west);
                const bool straight = walls == 2 && ((north && south) || (east && west));
                if (walls == 0 || quadrants < 2 || straight) continue;
                const glm::vec3 p(float(vx) * kCell, 0.0f, float(vz) * kCell);
                m_pieces.push_back({PieceKind::Pillar, p, 0.0f});
                m_obstacles.push_back(
                    {p + glm::vec3(0.0f, kWallHeight * 0.5f, 0.0f), {1.5f, kWallHeight, 1.5f}});
            }
    }

    // True when nothing solid (rock or a closed gate's cell) lies between a and b
    bool Dungeon::lineOfSight(const glm::vec3& a, const glm::vec3& b) const {
        // Grid traversal (Amanatides & Woo): visit every cell the segment touches, in order
        glm::ivec2 cell = cellAt(a);
        const glm::ivec2 last = cellAt(b);
        if (!floor(cell)) return false;
        const glm::vec2 from{a.x / kCell, a.z / kCell};
        const glm::vec2 delta{(b.x - a.x) / kCell, (b.z - a.z) / kCell};
        const glm::ivec2 step{delta.x > 0.0f ? 1 : -1, delta.y > 0.0f ? 1 : -1};
        auto boundary = [&](int axis) { // Segment fraction to the next cell border on that axis (inf if none)
            if (delta[axis] == 0.0f) return std::numeric_limits<float>::infinity();
            const float next = float(cell[axis] + (step[axis] > 0 ? 1 : 0));
            return (next - from[axis]) / delta[axis];
        };
        const glm::vec2 stride{
            delta.x != 0.0f ? std::abs(1.0f / delta.x) : std::numeric_limits<float>::infinity(),
            delta.y != 0.0f ? std::abs(1.0f / delta.y) : std::numeric_limits<float>::infinity()};
        glm::vec2 t{boundary(0), boundary(1)};
        for (int guard = 0; cell != last && guard < 4 * (m_width + m_height); ++guard) {
            if (t.x < t.y) {
                cell.x += step.x;
                t.x += stride.x;
            } else {
                cell.y += step.y;
                t.y += stride.y;
            }
            if (!floor(cell)) return false;
        }
        return true;
    }

    // Is this point (with `margin` around it) inside rock or an obstacle?
    bool Dungeon::blocked(const glm::vec2& p, float margin) const {
        for (const Obstacle& o : m_obstacles)
            if (std::abs(p.x - o.center.x) < o.size.x * 0.5f + margin &&
                std::abs(p.y - o.center.z) < o.size.z * 0.5f + margin)
                return true;
        return false;
    }

    bool Dungeon::freeSpot(const glm::vec3& p, float margin) const {
        if (!floor(cellAt(p)) || trapAt(cellAt(p))) return false;
        return !blocked({p.x, p.z}, margin);
    }

    // Fills the rooms: creatures (a pack per ordinary room, more with depth, some elite), the boss, chests,
    // weapons, breakable barrels and crates, decoration, floor items. Nothing that blocks goes in a doorway
    void Dungeon::placeContent(std::uint32_t seed) {
        mge::Pcg32 rng(mge::hash2i(int(seed), m_depth, 0xc0de5u), 13);
        m_bonfire = m_rooms[0].center();
        m_playerStart = m_bonfire + glm::vec3(0.0f, 0.0f, 1.8f);
        m_obstacles.push_back({m_bonfire + glm::vec3(0.0f, 0.25f, 0.0f), {1.2f, 0.5f, 1.2f}});

        // Openings of the rooms: nothing that blocks is placed in front of them
        std::vector<glm::vec3> doors;
        for (const Room& r : m_rooms)
            for (int z = r.min.y; z < r.max.y; ++z)
                for (int x = r.min.x; x < r.max.x; ++x)
                    for (const glm::ivec2& dir : kDirs) {
                        const glm::ivec2 c{x, z};
                        if (!r.contains(c + dir) && floor(c + dir))
                            doors.push_back(cellCenter(c) +
                                            glm::vec3(float(dir.x), 0.0f, float(dir.y)) * (kCell * 0.5f));
                    }
        auto nearDoor = [&](const glm::vec3& p) {
            return std::any_of(doors.begin(), doors.end(),
                               [&](const glm::vec3& d) { return glm::length(d - p) < 3.2f; });
        };
        auto spotIn = [&](const Room& r, float margin, glm::vec3& out) {
            for (int tries = 0; tries < 40; ++tries) {
                const glm::vec3 p(
                    randFloat(rng, float(r.min.x) * kCell + 1.6f, float(r.max.x) * kCell - 1.6f), 0.0f,
                    randFloat(rng, float(r.min.y) * kCell + 1.6f, float(r.max.y) * kCell - 1.6f));
                if (!freeSpot(p, margin) || nearDoor(p)) continue;
                if (std::any_of(m_enemies.begin(), m_enemies.end(),
                                [&](const EnemySpawn& e) { return glm::length(e.position - p) < 2.0f; }))
                    continue;
                out = p;
                return true;
            }
            return false;
        };
        auto addBreakable = [&](BreakableKind kind, const glm::vec3& p) {
            m_breakables.push_back({kind, p, float(rng.nextBounded(4)) * kPi * 0.5f});
            const glm::vec3 size =
                kind == BreakableKind::Barrel ? glm::vec3(1.6f, 2.0f, 1.6f) : glm::vec3(1.8f, 1.6f, 1.8f);
            Obstacle o{p + glm::vec3(0.0f, size.y * 0.5f, 0.0f), size};
            o.breakable = int(m_breakables.size()) - 1;
            m_obstacles.push_back(o);
        };

        auto addDecor = [&](PieceKind kind, const glm::vec3& p, const glm::vec3& size) {
            m_pieces.push_back({kind, p, float(rng.nextBounded(4)) * kPi * 0.5f});
            m_obstacles.push_back({p + glm::vec3(0.0f, size.y * 0.5f, 0.0f), size});
        };
        for (std::size_t i = 1; i < m_rooms.size(); ++i) {
            const Room& r = m_rooms[i];
            switch (r.type) {
            case RoomType::Forge: {
                m_hasForge = true;
                m_forge = r.center();
                m_pieces.push_back({PieceKind::Anvil, m_forge, 0.0f});
                m_obstacles.push_back({m_forge + glm::vec3(-0.1f, 0.4f, 0.0f), {1.8f, 0.8f, 0.9f}});
                addDecor(PieceKind::Grindstone, m_forge + glm::vec3(2.6f, 0.0f, 0.0f), {1.6f, 1.6f, 1.6f});
                addDecor(PieceKind::IronBars, m_forge + glm::vec3(-2.6f, 0.0f, -1.2f), {0.9f, 0.8f, 0.9f});
                addDecor(PieceKind::PartsPile, m_forge + glm::vec3(-2.4f, 0.0f, 1.6f), {1.0f, 1.4f, 0.9f});
                m_hasKrag = true;
                m_krag = m_forge + glm::vec3(1.5f, 0.0f, -1.4f);
                m_obstacles.push_back({m_krag + glm::vec3(0.0f, 0.9f, 0.0f), {0.8f, 1.8f, 0.8f}});
                for (const glm::vec2 o : {glm::vec2(-1, 0), glm::vec2(1, 0)})
                    m_pieces.push_back(
                        {PieceKind::Candles, m_forge + glm::vec3(o.x * 1.2f, 0.0f, -1.6f), 0.0f});
                continue;
            }
            case RoomType::Altar: {
                m_hasAltar = true;
                const glm::vec3 c = r.center();
                m_pieces.push_back({PieceKind::SoulAltar, c, 0.0f});
                m_obstacles.push_back({c + glm::vec3(0.0f, 0.5f, 0.0f), {1.6f, 1.0f, 1.0f}});
                m_altar = c + glm::vec3(0.0f, 0.0f, 1.2f); // Its front (+z), where you stand to offer
                for (const glm::vec2 o : {glm::vec2(-1, 0), glm::vec2(1, 0)})
                    m_pieces.push_back({PieceKind::Candles, c + glm::vec3(o.x * 1.6f, 0.0f, -0.4f), 0.0f});
                continue;
            }
            case RoomType::Merchant: {
                m_hasMerchant = true;
                m_merchant = r.center();
                m_obstacles.push_back({m_merchant + glm::vec3(0.0f, 0.9f, 0.0f), {0.8f, 1.8f, 0.8f}});
                addDecor(PieceKind::MerchantGoods, m_merchant + glm::vec3(1.6f, 0.0f, -0.6f),
                         {1.4f, 1.2f, 1.2f});
                continue;
            }
            case RoomType::Boss: {
                m_enemies.push_back(
                    {bossOfDepth(m_depth), r.center() + glm::vec3(0.0f, 0.0f, 0.0f), 0.0f, int(i)});
                // Candles on the four inner corners
                for (const glm::vec2 o :
                     {glm::vec2(-1, -1), glm::vec2(1, -1), glm::vec2(-1, 1), glm::vec2(1, 1)})
                    m_pieces.push_back(
                        {PieceKind::Candles, r.center() + glm::vec3(o.x, 0.0f, o.y) * 5.5f, 0.0f});
                continue;
            }
            case RoomType::Treasure:
                m_chests.push_back({r.center(), 0.0f, ChestKind::Golden});
                if (championOnFloor(m_depth)) { // The hardest of the floor's own that fights by hand
                    mge::Pcg32 marks(mge::hash2i(int(m_depth), int(r.min.x * 64 + r.min.y), 0xc4a3u));
                    EnemySpawn guard;
                    int threat = -1;
                    for (const RosterEntry& e : rosterOfDepth(m_depth))
                        if (e.weight > 0 && !kRules.stats(e.kind).ranged && threatOf(e.kind) > threat) {
                            threat = threatOf(e.kind);
                            guard.kind = e.kind;
                        }
                    guard.position = r.center() + glm::vec3(0.0f, 0.0f, -2.0f);
                    guard.room = int(i);
                    guard.champion = true;
                    const std::uint32_t kinds = std::uint32_t(Elite::Count) - 1;
                    const std::uint32_t one = marks.nextBounded(kinds);
                    guard.elite = Elite(1 + one);
                    if (actOf(m_depth) >= 2) // Two marks only from stratum III, like any elite
                        guard.elite2 = Elite(1 + (one + 1 + marks.nextBounded(kinds - 1)) % kinds);
                    m_enemies.push_back(guard);
                }
                m_obstacles.push_back({r.center() + glm::vec3(0.0f, 0.5f, 0.0f), {1.6f, 1.0f, 1.2f}});
                if (rng.nextFloat01() < 0.5f)
                    m_weapons.push_back(
                        {r.center() + glm::vec3(0.0f, 0.0f, 2.2f), WeaponId(rng.nextBounded(kWeaponCount))});
                // Gold bars in the corners of big treasure rooms
                if (r.size().x >= 3 && r.size().y >= 3)
                    for (const glm::vec2 o :
                         {glm::vec2(-1, -1), glm::vec2(1, -1), glm::vec2(-1, 1), glm::vec2(1, 1)}) {
                        const glm::vec3 p =
                            r.center() + glm::vec3(o.x * (float(r.size().x) * kCell * 0.5f - 1.4f), 0.0f,
                                                   o.y * (float(r.size().y) * kCell * 0.5f - 1.4f));
                        if (freeSpot(p, 0.4f)) addDecor(PieceKind::GoldBars, p, {0.8f, 0.75f, 0.8f});
                    }
                continue;
            case RoomType::Challenge:
                m_chests.push_back({r.center(), 0.0f, ChestKind::Challenge});
                m_obstacles.push_back({r.center() + glm::vec3(0.0f, 0.5f, 0.0f), {1.6f, 1.0f, 1.2f}});
                for (const glm::vec2 o :
                     {glm::vec2(-1, -1), glm::vec2(1, -1), glm::vec2(-1, 1), glm::vec2(1, 1)})
                    m_pieces.push_back(
                        {PieceKind::Candles, r.center() + glm::vec3(o.x, 0.0f, o.y) * 1.9f, 0.0f});
                continue;
            case RoomType::Shrine:
                m_chests.push_back({r.center(), 0.0f, ChestKind::Shrine});
                m_pieces.push_back({PieceKind::Column, r.center(), 0.0f});
                m_obstacles.push_back({r.center() + glm::vec3(0.0f, 0.7f, 0.0f), {0.9f, 1.4f, 0.9f}});
                for (const glm::vec2 o :
                     {glm::vec2(-1, 0), glm::vec2(1, 0), glm::vec2(0, -1), glm::vec2(0, 1)})
                    m_pieces.push_back(
                        {PieceKind::Candles, r.center() + glm::vec3(o.x, 0.0f, o.y) * 1.6f, 0.0f});
                continue;
            case RoomType::Start:
            case RoomType::Normal: break;
            }
            // Columns inside big rooms, barrels and crates in corners and along walls
            if (r.size().x >= 3 && r.size().y >= 3 && rng.nextFloat01() < 0.5f) {
                for (const int vx : {r.min.x + 1, r.max.x - 1})
                    for (const int vz : {r.min.y + 1, r.max.y - 1}) {
                        const glm::vec3 p(float(vx) * kCell, 0.0f, float(vz) * kCell);
                        m_pieces.push_back({PieceKind::Column, p, 0.0f});
                        m_obstacles.push_back({p + glm::vec3(0.0f, 0.7f, 0.0f), {0.7f, 1.4f, 0.7f}});
                    }
            }
            const std::array<glm::ivec2, 4> corners{r.min, glm::ivec2(r.max.x - 1, r.min.y),
                                                    glm::ivec2(r.min.x, r.max.y - 1), r.max - glm::ivec2(1)};
            for (const glm::ivec2& c : corners) {
                const float roll = rng.nextFloat01();
                if (roll > 0.7f || trapAt(c)) continue;
                // Only true corners (walls on both outer sides), so no corridor gets blocked
                const glm::ivec2 out(c.x == r.min.x ? -1 : 1, c.y == r.min.y ? -1 : 1);
                if (floor(c + glm::ivec2(out.x, 0)) || floor(c + glm::ivec2(0, out.y))) continue;
                const glm::vec3 p = cellCenter(c) + glm::vec3(float(out.x), 0.0f, float(out.y)) * 0.5f;
                if (roll < 0.45f) {
                    addBreakable(rng.nextFloat01() < 0.5f ? BreakableKind::Barrel : BreakableKind::Crates, p);
                } else {
                    // Stores of the dead: logs, stone, cloth, scrap
                    static constexpr PieceKind kDecor[] = {PieceKind::WoodLogs, PieceKind::StoneChunks,
                                                           PieceKind::Textiles, PieceKind::PartsPile};
                    addDecor(kDecor[rng.nextBounded(4)], p, {1.7f, 1.5f, 1.7f});
                }
            }
            // Enemies: a threat budget by the room's size alone (a crawler costs 2, a golem 5; Rules.h
            // threatOf), so deeper rooms hold fewer, harder creatures instead of more of them. Who comes and
            // how they stand: Encounters.h
            const int budget = 2 * std::clamp(r.area() / 3, 1, 5) + m_settings.extraThreat;
            const int firstEnemy = int(m_enemies.size());
            const EncounterPlan plan = planEncounter(rng, m_depth, budget);
            for (std::size_t n = 0; n < plan.kinds.size(); ++n) {
                const EnemyKind kind = plan.kinds[n];
                const bool first = int(m_enemies.size()) == firstEnemy;
                // The best of a few places for its part in the plan (lower is better)
                const auto cost = [&](const glm::vec3& p) {
                    float door = 1e9f;
                    for (const glm::vec3& d : doors) door = std::min(door, glm::length(d - p));
                    switch (plan.type) {
                    case Encounter::Pack:
                        return first ? 0.0f : glm::length(p - m_enemies[std::size_t(firstEnemy)].position);
                    case Encounter::Line: return kRules.stats(kind).ranged ? -door : door;
                    case Encounter::Ambush: return glm::length(p - r.center()) * (n == 0 ? 1.0f : -1.0f);
                    case Encounter::Loose: break;
                    }
                    return 0.0f;
                };
                glm::vec3 p, other;
                if (!spotIn(r, 0.8f, p)) break;
                if (plan.type != Encounter::Loose)
                    for (int k = 0; k < 9; ++k)
                        if (spotIn(r, 0.8f, other) && cost(other) < cost(p)) p = other;
                EnemySpawn spawn{kind, p, randFloat(rng, -kPi, kPi), int(i)};
                if (plan.type == Encounter::Ambush && n > 0) {
                    spawn.lurking = true;
                    spawn.yaw = std::atan2(r.center().x - p.x, r.center().z - p.z);
                }
                m_enemies.push_back(spawn);
            }
            // At most one elite per room, from the second stratum on
            if (actOf(m_depth) >= m_settings.elitesFromAct && int(m_enemies.size()) > firstEnemy &&
                rng.nextFloat01() < m_settings.eliteChance * float(actOf(m_depth) + 1)) {
                const int pick =
                    firstEnemy + int(rng.nextBounded(std::uint32_t(int(m_enemies.size()) - firstEnemy)));
                const std::uint32_t kinds = std::uint32_t(Elite::Count) - 1;
                const std::uint32_t one = rng.nextBounded(kinds);
                m_enemies[std::size_t(pick)].elite = Elite(1 + one);
                // From the third stratum on, half of them carry a second one
                if (m_settings.doubleElites || (actOf(m_depth) >= 2 && rng.nextFloat01() < 0.5f))
                    m_enemies[std::size_t(pick)].elite2 =
                        Elite(1 + (one + 1 + rng.nextBounded(kinds - 1)) % kinds);
            }
            // A wooden chest in some rooms (more often at the end of a side branch: exploring pays), a weapon
            // on the floor in fewer
            glm::vec3 p;
            if (rng.nextFloat01() < (r.links == 1 ? 0.45f : 0.16f) && spotIn(r, 1.7f, p)) {
                const float yaw = float(rng.nextBounded(4)) * kPi * 0.5f;
                const bool cursed = m_depth >= 2 && rng.nextFloat01() < kCursedChance;
                m_chests.push_back({p, yaw, cursed ? ChestKind::Cursed : ChestKind::Wooden});
                m_obstacles.push_back({p + glm::vec3(0.0f, 0.5f, 0.0f), {1.6f, 1.0f, 1.2f}});
            }
            if (rng.nextFloat01() < 0.1f && spotIn(r, 0.8f, p))
                m_weapons.push_back({p, WeaponId(rng.nextBounded(kWeaponCount))});
        }
        // An Isaac-style item on some floors: a map, a compass, or the lantern
        if (rng.nextFloat01() < 0.55f) {
            std::vector<std::size_t> normal;
            for (std::size_t i = 1; i < m_rooms.size(); ++i)
                if (m_rooms[i].type == RoomType::Normal) normal.push_back(i);
            glm::vec3 p;
            if (!normal.empty() &&
                spotIn(m_rooms[normal[rng.nextBounded(std::uint32_t(normal.size()))]], 0.8f, p)) {
                const float roll = rng.nextFloat01();
                const ItemKind kind = roll < 0.25f   ? ItemKind::Map
                                      : roll < 0.50f ? ItemKind::Compass
                                      : roll < 0.65f ? ItemKind::Lantern
                                      : roll < 0.85f ? ItemKind::WayfinderBell
                                                     : ItemKind::PactSignet;
                m_items.push_back({p, kind});
            }
        }
        // A lone crawler in a few corridors from the second floor on (rarer than a room: the floors are long)
        if (m_depth >= 2) {
            for (int z = 0; z < m_height; ++z)
                for (int x = 0; x < m_width; ++x) {
                    const glm::ivec2 c{x, z};
                    if (!floor(c) || roomAt(c) >= 0 || rng.nextFloat01() > 0.035f) continue;
                    if (freeSpot(cellCenter(c), 0.5f))
                        m_enemies.push_back(
                            {EnemyKind::Minion, cellCenter(c), randFloat(rng, -kPi, kPi), -1});
                }
        }
        // Friendly lore NPCs near the start bonfire, well clear of the bonfire & player walkway (>= 2.8 m):
        // Archivist Lyra on odd depths, Forgemaster Krag on even depths (if no forge room placed him already)
        {
            const Room& start = m_rooms[0];
            auto findNpcSpot = [&](glm::vec3& out) {
                const glm::vec3 c = start.center();
                static constexpr glm::vec2 kOffsets[] = {{-2.8f, -2.4f}, {2.8f, -2.4f}, {-2.8f, 2.4f},
                                                         {2.8f, 2.4f},   {-3.2f, 0.0f}, {3.2f, 0.0f}};
                for (const glm::vec2 o : kOffsets) {
                    const glm::vec3 p = c + glm::vec3(o.x, 0.0f, o.y);
                    if (start.containsPoint(p, 1.1f) && freeSpot(p, 0.7f) &&
                        glm::length(p - m_bonfire) >= 2.6f && glm::length(p - m_playerStart) >= 2.6f) {
                        out = p;
                        return true;
                    }
                }
                return false;
            };
            glm::vec3 spot;
            if ((m_depth % 2 == 1) && findNpcSpot(spot)) {
                m_hasLyra = true;
                m_lyra = spot;
                m_obstacles.push_back({m_lyra + glm::vec3(0.0f, 0.9f, 0.0f), {0.8f, 1.8f, 0.8f}});
            } else if (!m_hasKrag && findNpcSpot(spot)) {
                m_hasKrag = true;
                m_krag = spot;
                m_obstacles.push_back({m_krag + glm::vec3(0.0f, 0.9f, 0.0f), {0.8f, 1.8f, 0.8f}});
            }
        }
        // Carved lore tablets (1-2 per floor) in normal/treasure/shrine rooms
        {
            std::vector<std::size_t> loreRooms;
            for (std::size_t i = 1; i < m_rooms.size(); ++i)
                if ((m_rooms[i].type == RoomType::Normal || m_rooms[i].type == RoomType::Shrine ||
                     m_rooms[i].type == RoomType::Treasure) &&
                    m_rooms[i].area() > 4) // In a tiny one it could shut the door
                    loreRooms.push_back(i);
            const int targetTablets = std::min(2, int(loreRooms.size()));
            for (int t = 0; t < targetTablets; ++t) {
                const std::size_t pick = rng.nextBounded(std::uint32_t(loreRooms.size()));
                const std::size_t ri = loreRooms[pick];
                loreRooms.erase(loreRooms.begin() + std::ptrdiff_t(pick)); // Two could shut a small room
                glm::vec3 p;
                if (!spotIn(m_rooms[ri], 1.1f, p)) continue;
                const int codexId = (m_depth - 1 + t * 4) % 10;
                m_tablets.push_back({p, float(rng.nextBounded(4)) * kPi * 0.5f, codexId});
                m_obstacles.push_back({p + glm::vec3(0.0f, 0.7f, 0.0f), {1.0f, 1.4f, 0.8f}});
            }
        }
        // Things to try, in one or two ordinary rooms, never the same twice on a floor. After everything
        // else (but the lessons), so the rest of the floor doesn't depend on them
        {
            std::vector<std::size_t> rooms;
            for (std::size_t i = 1; i < m_rooms.size(); ++i)
                if (m_rooms[i].type == RoomType::Normal && m_rooms[i].area() > 4) // Room to walk round it
                    rooms.push_back(i);
            for (const float chance : {0.8f, 0.4f}) {
                if (rooms.empty() || rng.nextFloat01() > chance) continue;
                const std::size_t pick = rng.nextBounded(std::uint32_t(rooms.size()));
                const auto kind = RoomEvent(rng.nextBounded(std::uint32_t(kRoomEventCount)));
                glm::vec3 p;
                if ((!m_events.empty() && m_events[0].kind == kind) || !spotIn(m_rooms[rooms[pick]], 1.9f, p))
                    continue;
                m_events.push_back({kind, p, float(rng.nextBounded(4)) * kPi * 0.5f});
                m_obstacles.push_back({p + glm::vec3(0.0f, 0.5f, 0.0f), {1.2f, 1.0f, 1.2f}});
                rooms.erase(rooms.begin() + std::ptrdiff_t(pick));
            }
        }
        // The lessons: two by the bonfire, then one in each of the nearest rooms with someone to try them on
        if (m_settings.lessons && m_depth == 1) {
            std::vector<std::size_t> near;
            for (std::size_t i = 1; i < m_rooms.size(); ++i)
                if (m_rooms[i].type == RoomType::Normal) near.push_back(i);
            const glm::vec3 start = m_rooms[0].center();
            std::sort(near.begin(), near.end(), [&](std::size_t a, std::size_t b) {
                return glm::length(m_rooms[a].center() - start) < glm::length(m_rooms[b].center() - start);
            });
            for (int k = 0; k < kLessonCount; ++k) {
                const std::size_t in =
                    k < 2 || near.empty() ? 0 : near[std::min(std::size_t(k - 2), near.size() - 1)];
                glm::vec3 p;
                bool placed = false;
                glm::vec3 other;
                for (int tries = 0; tries < 8; ++tries) { // The one furthest from the middle
                    if (!spotIn(m_rooms[in], 1.0f, other)) continue;
                    const glm::vec3 c = m_rooms[in].center();
                    if (!placed || glm::length(other - c) > glm::length(p - c)) p = other;
                    placed = true;
                }
                if (!placed) continue;
                m_tablets.push_back({p, 0.0f, 0, k});
                m_obstacles.push_back({p + glm::vec3(0.0f, 0.7f, 0.0f), {1.0f, 1.4f, 0.8f}});
            }
        }
        m_broken.assign(m_breakables.size(), false);
    }

    // The gates of the boss room or of a challenge room, one at a time: closed during the fight (they collide
    // and block the navmesh)
    void Dungeon::setGatesClosed(bool closed, int room) {
        if (room < 0) room = m_bossRoom;
        if (gatesClosed(room) == closed) return;
        m_closedRoom = closed ? room : -1;
        buildCollision();
    }

    // A barrel or crate breaks: it stops colliding
    void Dungeon::breakProp(int breakable) {
        if (breakable < 0 || std::size_t(breakable) >= m_broken.size() || m_broken[std::size_t(breakable)])
            return;
        m_broken[std::size_t(breakable)] = true;
        buildCollision();
    }

    // The collision world: floor slabs, walls and the obstacles, as boxes for the capsule moves and raycasts
    void Dungeon::buildCollision() {
        mge::MeshData mesh;
        for (int z = 0; z < m_height; ++z)
            for (int x = 0; x < m_width; ++x) {
                if (!floor({x, z})) continue;
                mge::MeshData tile = mge::primitives::box({kCell, 0.4f, kCell});
                for (glm::vec3& p : tile.positions) p += cellCenter({x, z}) + glm::vec3(0.0f, -0.2f, 0.0f);
                mge::appendMesh(mesh, tile);
            }
        for (const Obstacle& o : m_obstacles) {
            if (o.gate && (o.room < 0 || o.room != m_closedRoom)) continue;
            if (o.breakable >= 0 && m_broken[std::size_t(o.breakable)]) continue;
            mge::MeshData box = mge::primitives::box(o.size);
            for (glm::vec3& p : box.positions) p += o.center;
            mge::appendMesh(mesh, box);
        }
        m_collider = mge::MeshCollider::fromMesh(mesh);
    }

    // The navigation mesh the creatures path on
    void Dungeon::buildNavmesh() {
        // 0.5 m quads on the floor, minus the obstacles (not the open gates) grown by the agents' radius
        constexpr float kSub = 0.5f;
        constexpr int kPerCell = int(kCell / kSub);
        std::vector<glm::vec3> positions;
        std::vector<std::uint32_t> indices;
        auto blockedNow = [&](const glm::vec2& p) {
            for (const Obstacle& o : m_obstacles)
                if (!o.gate && std::abs(p.x - o.center.x) < o.size.x * 0.5f + 0.45f &&
                    std::abs(p.y - o.center.z) < o.size.z * 0.5f + 0.45f)
                    return true;
            return false;
        };
        for (int z = 0; z < m_height; ++z)
            for (int x = 0; x < m_width; ++x) {
                if (!floor({x, z})) continue;
                for (int sz = 0; sz < kPerCell; ++sz)
                    for (int sx = 0; sx < kPerCell; ++sx) {
                        const float x0 = float(x) * kCell + float(sx) * kSub;
                        const float z0 = float(z) * kCell + float(sz) * kSub;
                        if (blockedNow({x0 + kSub * 0.5f, z0 + kSub * 0.5f})) continue;
                        const auto base = std::uint32_t(positions.size());
                        positions.insert(
                            positions.end(),
                            {{x0, 0, z0}, {x0, 0, z0 + kSub}, {x0 + kSub, 0, z0 + kSub}, {x0 + kSub, 0, z0}});
                        indices.insert(indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
                    }
            }
        m_navmesh = mge::NavMesh::build(positions, indices);
    }

    // An ASCII picture of the floor (debugging and tests)
    std::string Dungeon::toString() const {
        std::string s;
        for (int z = 0; z < m_height; ++z) {
            for (int x = 0; x < m_width; ++x) {
                const glm::ivec2 c{x, z};
                char ch = floor(c) ? '.' : '#';
                if (const int r = roomAt(c); r >= 0) {
                    static const char kChars[] = {'S', 'r', 'T', 'H', 'B', 'F', 'A', 'M', 'C'};
                    ch = kChars[std::size_t(m_rooms[std::size_t(r)].type)];
                }
                if (trapAt(c)) ch = '^';
                s += ch;
            }
            s += '\n';
        }
        return s;
    }

} // namespace hd
