#include "game/Dungeon.h"

#include <mge/core/Random.h>
#include <mge/procgen/MeshOps.h>
#include <mge/procgen/Primitives.h>

#include <algorithm>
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

        EnemyKind pickKind(mge::Pcg32& rng, int depth) {
            // Weights per act: minion, warrior, rogue, mage
            static constexpr std::array<std::array<int, 4>, 3> kWeights{
                {{60, 15, 25, 0}, {30, 25, 30, 15}, {15, 35, 25, 25}}};
            std::array<int, 4> w = kWeights[std::size_t(std::clamp(actOf(depth), 0, 2))];
            if (depth >= 2) w[3] = std::max(w[3], 10);
            const int total = w[0] + w[1] + w[2] + w[3];
            int r = int(rng.nextBounded(std::uint32_t(total)));
            for (int i = 0; i < 4; ++i) {
                if (r < w[std::size_t(i)]) return EnemyKind(i);
                r -= w[std::size_t(i)];
            }
            return EnemyKind::Minion;
        }
    } // namespace

    glm::vec3 Room::center() const {
        return {float(min.x + max.x) * 0.5f * kCell, 0.0f, float(min.y + max.y) * 0.5f * kCell};
    }

    bool Dungeon::floor(const glm::ivec2& c) const {
        if (c.x < 0 || c.y < 0 || c.x >= m_width || c.y >= m_height) return false;
        return m_cells[std::size_t(c.y * m_width + c.x)] != 0;
    }

    void Dungeon::carveRoom(const Room& room) {
        for (int z = room.min.y; z < room.max.y; ++z)
            for (int x = room.min.x; x < room.max.x; ++x) m_cells[std::size_t(z * m_width + x)] = 1;
    }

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

    Dungeon Dungeon::generate(std::uint32_t seed, int depth, const DungeonSettings& settings) {
        for (std::uint32_t attempt = 0;; ++attempt) {
            Dungeon d;
            d.m_width = settings.width;
            d.m_height = settings.height;
            d.m_depth = depth;
            d.m_cells.assign(std::size_t(d.m_width * d.m_height), 0);
            mge::Pcg32 rng(mge::hash2i(int(seed), depth, 0x5eedu + attempt), 7);

            auto overlaps = [&](const Room& r) {
                for (const Room& o : d.m_rooms)
                    if (r.min.x - 1 < o.max.x && r.max.x + 1 > o.min.x && r.min.y - 1 < o.max.y &&
                        r.max.y + 1 > o.min.y)
                        return true;
                return false;
            };
            auto tryPlace = [&](glm::ivec2 size) {
                for (int i = 0; i < 30; ++i) {
                    Room r;
                    r.min = {randRange(rng, 1, d.m_width - 1 - size.x),
                             randRange(rng, 1, d.m_height - 1 - size.y)};
                    r.max = r.min + size;
                    if (!overlaps(r)) {
                        d.m_rooms.push_back(r);
                        return true;
                    }
                }
                return false;
            };
            tryPlace({2, 2});                         // Start: the bonfire room
            if (isBossDepth(depth)) tryPlace({4, 4}); // The boss arena
            for (int i = 0; i < settings.roomAttempts && int(d.m_rooms.size()) < settings.maxRooms; ++i)
                tryPlace({randRange(rng, 2, 4), randRange(rng, 2, 3) + (rng.nextFloat01() < 0.3f ? 1 : 0)});
            if (d.m_rooms.size() < 5) continue;

            for (const Room& r : d.m_rooms) d.carveRoom(r);
            auto cellOf = [&](const Room& r) {
                return glm::ivec2(randRange(rng, r.min.x, r.max.x - 1), randRange(rng, r.min.y, r.max.y - 1));
            };
            // Each room joins its nearest earlier room (a tree); some get a second corridor (loops)
            for (std::size_t i = 1; i < d.m_rooms.size(); ++i) {
                std::vector<std::pair<float, std::size_t>> byDistance;
                for (std::size_t j = 0; j < i; ++j)
                    byDistance.emplace_back(glm::length(d.m_rooms[i].center() - d.m_rooms[j].center()), j);
                std::sort(byDistance.begin(), byDistance.end());
                d.carveCorridor(cellOf(d.m_rooms[i]), cellOf(d.m_rooms[byDistance[0].second]),
                                rng.nextFloat01() < 0.5f);
                if (byDistance.size() > 1 && rng.nextFloat01() < settings.extraLoops)
                    d.carveCorridor(cellOf(d.m_rooms[i]), cellOf(d.m_rooms[byDistance[1].second]),
                                    rng.nextFloat01() < 0.5f);
            }

            // The exit is the room farthest from the start (the boss arena on boss floors)
            const glm::ivec2 startCell = Dungeon::cellAt(d.m_rooms[0].center() - glm::vec3(0.1f));
            int best = -1;
            for (std::size_t i = 1; i < d.m_rooms.size(); ++i) {
                const int dist =
                    d.walkDistance(startCell, Dungeon::cellAt(d.m_rooms[i].center() - glm::vec3(0.1f)));
                if (dist > best) {
                    best = dist;
                    d.m_exitRoom = int(i);
                }
            }
            if (isBossDepth(depth)) {
                d.m_exitRoom = 1;
                // The arena must not be a short walk from the bonfire
                if (d.walkDistance(startCell, Dungeon::cellAt(d.m_rooms[1].center() - glm::vec3(0.1f))) < 5)
                    continue;
            }
            d.buildPieces(seed);
            d.placeContent(seed);
            d.buildCollision();
            d.buildNavmesh();
            return d;
        }
    }

    void Dungeon::buildPieces(std::uint32_t seed) {
        mge::Pcg32 rng(mge::hash2i(int(seed), m_depth, 0xdec0u), 11);
        // Floors
        for (int z = 0; z < m_height; ++z)
            for (int x = 0; x < m_width; ++x) {
                if (!floor({x, z})) continue;
                const PieceKind kind = rng.nextFloat01() < 0.2f ? PieceKind::FloorAlt : PieceKind::Floor;
                m_pieces.push_back({kind, cellCenter({x, z}), float(rng.nextBounded(4)) * kPi * 0.5f});
            }
        auto inRoom = [&](const glm::ivec2& c) {
            return std::any_of(m_rooms.begin(), m_rooms.end(), [&](const Room& r) { return r.contains(c); });
        };
        // Walls on every edge between a floor cell and a solid one, facing the floor
        for (int z = 0; z < m_height; ++z)
            for (int x = 0; x < m_width; ++x) {
                const glm::ivec2 c{x, z};
                if (!floor(c)) continue;
                for (const glm::ivec2& dir : kDirs) {
                    if (floor(c + dir)) continue;
                    const glm::vec3 inward(-float(dir.x), 0.0f, -float(dir.y));
                    const glm::vec3 edge = cellCenter(c) - inward * (kCell * 0.5f);
                    const float yaw = std::atan2(inward.x, inward.z);
                    PieceKind kind = PieceKind::Wall;
                    const float r = rng.nextFloat01();
                    if (inRoom(c) && r < 0.16f)
                        kind = PieceKind::WallTorch;
                    else if (inRoom(c) && r < 0.24f)
                        kind = PieceKind::WallBanner;
                    else if (r < 0.36f)
                        kind = PieceKind::WallCracked;
                    m_pieces.push_back({kind, edge, yaw});
                    const bool alongX = dir.x == 0;
                    m_obstacles.push_back({edge + glm::vec3(0.0f, kWallHeight * 0.5f, 0.0f),
                                           alongX ? glm::vec3(kCell, kWallHeight, kWallThickness)
                                                  : glm::vec3(kWallThickness, kWallHeight, kCell)});
                }
            }
        // Pillars where walls meet at an angle, hiding the joints
        for (int vz = 0; vz <= m_height; ++vz)
            for (int vx = 0; vx <= m_width; ++vx) {
                const bool q00 = floor({vx - 1, vz - 1}), q10 = floor({vx, vz - 1}),
                           q01 = floor({vx - 1, vz}), q11 = floor({vx, vz});
                const int quadrants = int(q00) + int(q10) + int(q01) + int(q11);
                // Edges leaving the vertex: walled when exactly one side is floor
                const bool north = q01 != q11; // +z edge between (vx-1, vz) and (vx, vz)
                const bool south = q00 != q10;
                const bool east = q10 != q11; // +x edge between (vx, vz-1) and (vx, vz)
                const bool west = q00 != q01;
                const int walls = int(north) + int(south) + int(east) + int(west);
                const bool straight = walls == 2 && ((north && south) || (east && west));
                if (walls == 0 || quadrants < 2 || straight) continue;
                const glm::vec3 p(float(vx) * kCell, 0.0f, float(vz) * kCell);
                m_pieces.push_back({PieceKind::Pillar, p, 0.0f});
                m_obstacles.push_back(
                    {p + glm::vec3(0.0f, kWallHeight * 0.5f, 0.0f), {1.5f, kWallHeight, 1.5f}});
            }
    }

    bool Dungeon::blocked(const glm::vec2& p, float margin) const {
        for (const Obstacle& o : m_obstacles)
            if (std::abs(p.x - o.center.x) < o.size.x * 0.5f + margin &&
                std::abs(p.y - o.center.z) < o.size.z * 0.5f + margin)
                return true;
        return false;
    }

    bool Dungeon::freeSpot(const glm::vec3& p, float margin) const {
        if (!floor(cellAt(p))) return false;
        return !blocked({p.x, p.z}, margin);
    }

    void Dungeon::placeContent(std::uint32_t seed) {
        mge::Pcg32 rng(mge::hash2i(int(seed), m_depth, 0xc0de5u), 13);
        const Room& start = m_rooms[0];
        m_bonfire = start.center();
        m_playerStart = m_bonfire + glm::vec3(0.0f, 0.0f, 1.8f);
        m_obstacles.push_back({m_bonfire + glm::vec3(0.0f, 0.25f, 0.0f), {1.2f, 0.5f, 1.2f}});
        const Room& exitRoom = m_rooms[std::size_t(m_exitRoom)];
        m_exit = exitRoom.center();
        m_pieces.push_back({PieceKind::Grate, m_exit, 0.0f});

        auto addProp = [&](PieceKind kind, const glm::vec3& p, const glm::vec3& size) {
            m_pieces.push_back({kind, p, float(rng.nextBounded(4)) * kPi * 0.5f});
            m_obstacles.push_back({p + glm::vec3(0.0f, size.y * 0.5f, 0.0f), size});
        };
        // Columns inside big rooms (not the start or the boss arena); barrels and crates in corners
        for (std::size_t i = 1; i < m_rooms.size(); ++i) {
            const Room& r = m_rooms[i];
            const bool arena = int(i) == m_exitRoom && bossFloor();
            if (!arena && r.size().x >= 3 && r.size().y >= 3 && rng.nextFloat01() < 0.6f) {
                for (const int vx : {r.min.x + 1, r.max.x - 1})
                    for (const int vz : {r.min.y + 1, r.max.y - 1})
                        addProp(PieceKind::Column, glm::vec3(float(vx) * kCell, 0.0f, float(vz) * kCell),
                                {0.7f, 1.4f, 0.7f});
            }
            const std::array<glm::ivec2, 4> corners{r.min, glm::ivec2(r.max.x - 1, r.min.y),
                                                    glm::ivec2(r.min.x, r.max.y - 1), r.max - glm::ivec2(1)};
            for (const glm::ivec2& c : corners) {
                if (arena || rng.nextFloat01() > 0.35f) continue;
                // Only true corners (walls on both outer sides), so no corridor gets blocked
                const glm::ivec2 out(c.x == r.min.x ? -1 : 1, c.y == r.min.y ? -1 : 1);
                if (floor(c + glm::ivec2(out.x, 0)) || floor(c + glm::ivec2(0, out.y))) continue;
                const glm::vec3 p = cellCenter(c) + glm::vec3(float(out.x), 0.0f, float(out.y)) * 0.5f;
                if (rng.nextFloat01() < 0.5f)
                    addProp(PieceKind::Barrel, p, {1.6f, 2.0f, 1.6f});
                else
                    addProp(PieceKind::Crates, p, {1.8f, 1.6f, 1.8f});
            }
        }

        // Enemies: a few per room (more deeper), a rare one in corridors; a boss in the arena
        auto spotIn = [&](const Room& r, glm::vec3& out) {
            for (int tries = 0; tries < 40; ++tries) {
                const glm::vec3 p(
                    randFloat(rng, float(r.min.x) * kCell + 1.6f, float(r.max.x) * kCell - 1.6f), 0.0f,
                    randFloat(rng, float(r.min.y) * kCell + 1.6f, float(r.max.y) * kCell - 1.6f));
                if (!freeSpot(p, 0.8f)) continue;
                if (std::any_of(m_enemies.begin(), m_enemies.end(),
                                [&](const EnemySpawn& e) { return glm::length(e.position - p) < 2.0f; }))
                    continue;
                out = p;
                return true;
            }
            return false;
        };
        for (std::size_t i = 1; i < m_rooms.size(); ++i) {
            const Room& r = m_rooms[i];
            const bool arena = int(i) == m_exitRoom && bossFloor();
            int count = std::clamp(r.area() / 3 + (m_depth - 1) / 2, 1, 5);
            if (arena) {
                m_enemies.push_back(
                    {EnemyKind::Boss, r.center() + glm::vec3(0.0f, 0.0f, 0.0f), 0.0f, int(i)});
                count = actOf(m_depth) >= 1 ? 2 : 0;
            }
            for (int n = 0; n < count; ++n) {
                glm::vec3 p;
                if (!spotIn(r, p)) break;
                m_enemies.push_back({arena ? EnemyKind::Minion : pickKind(rng, m_depth), p,
                                     randFloat(rng, -kPi, kPi), int(i)});
            }
        }
        if (m_depth >= 2) {
            for (int z = 0; z < m_height; ++z)
                for (int x = 0; x < m_width; ++x) {
                    const glm::ivec2 c{x, z};
                    if (!floor(c) || rng.nextFloat01() > 0.06f) continue;
                    if (std::any_of(m_rooms.begin(), m_rooms.end(),
                                    [&](const Room& r) { return r.contains(c); }))
                        continue;
                    if (freeSpot(cellCenter(c), 0.5f))
                        m_enemies.push_back(
                            {EnemyKind::Minion, cellCenter(c), randFloat(rng, -kPi, kPi), -1});
                }
        }

        // Chests in rooms other than the start and the exit
        std::vector<std::size_t> candidates;
        for (std::size_t i = 1; i < m_rooms.size(); ++i)
            if (int(i) != m_exitRoom) candidates.push_back(i);
        const int chests = 1 + (rng.nextFloat01() < 0.5f ? 1 : 0);
        for (int n = 0; n < chests && !candidates.empty(); ++n) {
            const std::size_t pick = rng.nextBounded(std::uint32_t(candidates.size()));
            const Room& r = m_rooms[candidates[pick]];
            candidates.erase(candidates.begin() + std::ptrdiff_t(pick));
            glm::vec3 p;
            if (!spotIn(r, p)) continue;
            m_chests.push_back({p, float(rng.nextBounded(4)) * kPi * 0.5f});
            m_obstacles.push_back({p + glm::vec3(0.0f, 0.5f, 0.0f), {1.6f, 1.0f, 1.2f}});
        }

        // The echo of a past run lies in a middle room
        std::size_t echo = m_rooms.size() / 2;
        if (int(echo) == m_exitRoom || echo == 0) echo = (echo + 1) % m_rooms.size();
        if (echo == 0) echo = 1;
        m_echoSpot = m_rooms[echo].center();
        if (!freeSpot(m_echoSpot, 0.5f)) m_echoSpot += glm::vec3(kCell * 0.5f, 0.0f, kCell * 0.5f);
    }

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
            mge::MeshData box = mge::primitives::box(o.size);
            for (glm::vec3& p : box.positions) p += o.center;
            mge::appendMesh(mesh, box);
        }
        m_collider = mge::MeshCollider::fromMesh(mesh);
    }

    void Dungeon::buildNavmesh() {
        // 0.5 m quads on the floor, minus the obstacles grown by the agents' radius
        constexpr float kSub = 0.5f;
        constexpr int kPerCell = int(kCell / kSub);
        std::vector<glm::vec3> positions;
        std::vector<std::uint32_t> indices;
        for (int z = 0; z < m_height; ++z)
            for (int x = 0; x < m_width; ++x) {
                if (!floor({x, z})) continue;
                for (int sz = 0; sz < kPerCell; ++sz)
                    for (int sx = 0; sx < kPerCell; ++sx) {
                        const float x0 = float(x) * kCell + float(sx) * kSub;
                        const float z0 = float(z) * kCell + float(sz) * kSub;
                        if (blocked({x0 + kSub * 0.5f, z0 + kSub * 0.5f}, 0.45f)) continue;
                        const auto base = std::uint32_t(positions.size());
                        positions.insert(
                            positions.end(),
                            {{x0, 0, z0}, {x0, 0, z0 + kSub}, {x0 + kSub, 0, z0 + kSub}, {x0 + kSub, 0, z0}});
                        indices.insert(indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
                    }
            }
        m_navmesh = mge::NavMesh::build(positions, indices);
    }

    std::string Dungeon::toString() const {
        std::string s;
        for (int z = 0; z < m_height; ++z) {
            for (int x = 0; x < m_width; ++x) {
                const glm::ivec2 c{x, z};
                char ch = floor(c) ? '.' : '#';
                if (m_rooms[0].contains(c)) ch = 'S';
                if (m_rooms[std::size_t(m_exitRoom)].contains(c)) ch = 'X';
                s += ch;
            }
            s += '\n';
        }
        return s;
    }

} // namespace hd
