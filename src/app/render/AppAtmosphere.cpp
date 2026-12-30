// The air of the dungeon: the mist that catches the light, the rim light on characters, and the walls that
// are cut down when they stand between the camera and the hero
#include "app/core/App.h"

namespace hd::app {

    // Mist lying on the floor, seen where torches, fire and moonlight cross it. Thicker the deeper
    auto HollowDescentApp::mist() const -> mge::VolumetricFogSettings {
        const int act = std::clamp(hd::actOf(m_game->depth()), 0, hd::kActs - 1);
        static const glm::vec3 color[hd::kActs] = {
            {0.80f, 0.86f, 1.0f}, {0.72f, 1.0f, 0.92f}, {1.0f, 0.78f, 0.68f}, {1.0f, 0.88f, 0.62f}};
        static const float density[hd::kActs] = {0.042f, 0.052f, 0.055f, 0.050f};
        mge::VolumetricFogSettings fog;
        fog.enabled = m_settings.mist;
        fog.density = density[act];
        fog.color = color[act];
        fog.anisotropy = 0.25f;
        fog.sun = 0.8f;
        fog.localLights = m_backdrop ? 0.7f : 2.0f; // The title's camera is right beside the fire
        fog.ambient = 0.35f;
        fog.baseHeight = 0.4f;
        fog.heightFalloff = 0.30f;
        fog.distance = 40.0f;
        fog.noise = 0.6f;
        fog.noiseSize = 5.0f;
        fog.wind = {0.25f, 0.0f, 0.12f};
        fog.samples = 1;
        return fog;
    }

    // The rim pass's parameters for this frame (see render/shaders/character_rim.frag): the hero and the
    // five nearest creatures in view
    void HollowDescentApp::updateRim(const glm::mat4& viewProj, float fovY) {
        if (m_rimPass < 0) return;
        std::array<glm::vec4, 4> params{};
        static const glm::vec3 light[hd::kActs] = {
            {0.50f, 0.62f, 0.95f}, {0.42f, 0.85f, 0.75f}, {0.95f, 0.50f, 0.36f}, {0.95f, 0.76f, 0.36f}};
        const int act = std::clamp(hd::actOf(m_game->depth()), 0, hd::kActs - 1);
        params[0] = glm::vec4(light[act] * 0.55f, 1.0f / std::tan(fovY * 0.5f));

        int count = 0;
        const auto add = [&](const glm::vec3& feet, float height) {
            const glm::vec4 clip = viewProj * glm::vec4(feet + glm::vec3(0.0f, height * 0.5f, 0.0f), 1.0f);
            if (count >= 6 || clip.w < 0.3f || clip.w > 40.0f) return;
            const glm::vec2 uv(clip.x / clip.w * 0.5f + 0.5f, 0.5f - clip.y / clip.w * 0.5f);
            if (uv.x < -0.5f || uv.x > 1.5f || uv.y < -0.5f || uv.y > 1.5f) return;
            const auto pack = [](float a, float b) {
                return std::round(std::clamp(a, 0.0f, 4095.0f)) * 4096.0f +
                       std::round(std::clamp(b, 0.0f, 4095.0f));
            };
            const glm::vec2 packed(pack((uv.x + 0.5f) * 2047.5f, (uv.y + 0.5f) * 2047.5f),
                                   pack(clip.w * 100.0f, height * 50.0f));
            glm::vec4& pair = params[std::size_t(1 + count / 2)];
            (count % 2 == 0 ? pair.x : pair.z) = packed.x;
            (count % 2 == 0 ? pair.y : pair.w) = packed.y;
            ++count;
        };
        const glm::vec3 hero = heroPose().position;
        add(hero, 1.9f);
        std::vector<std::pair<float, const hd::Enemy*>> near;
        for (const hd::Enemy& e : m_game->enemies())
            if (e.alive()) near.push_back({glm::distance(e.position, hero), &e});
        std::sort(near.begin(), near.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        for (const auto& [distance, enemy] : near)
            if (distance < 24.0f) add(enemy->position, 2.0f * m_game->rules.stats(enemy->kind).scale);
        m_post->setPassParams(m_rimPass, params);
    }

    // Notes a wall or pillar that may be cut down
    void HollowDescentApp::addCutaway(const hd::Piece& piece, const std::vector<mge::Entity>& placed) {
        const bool post = piece.kind == hd::PieceKind::Pillar || piece.kind == hd::PieceKind::Column;
        const bool alongX = std::abs(std::cos(piece.yaw)) > 0.5f; // A wall faces along its yaw
        Cutaway c;
        c.center = {piece.position.x, piece.position.z};
        c.half = post ? glm::vec2(0.6f) : alongX ? glm::vec2(2.0f, 0.5f) : glm::vec2(0.5f, 2.0f);
        c.wall = !post;
        c.alongX = alongX;
        const int index = int(m_cutaways.size());
        m_cutaways.push_back(c);
        for (const mge::Entity e : placed) {
            if (m_cutawayOf.size() <= e.index) m_cutawayOf.resize(e.index + 1, -1);
            m_cutawayOf[e.index] = index;
        }
    }

    // Lowers what stands between the camera and the hero, and raises the rest again. A wall is cut with its
    // neighbours in the same line, so a gap is never narrower than the hero's surroundings
    void HollowDescentApp::updateCutaways(const glm::vec3& eye) {
        const float dt = std::clamp(m_clock - m_cutawayClock, 0.0f, 0.1f);
        m_cutawayClock = m_clock;
        const glm::vec3 hero = heroPose().position;
        const glm::vec2 from(eye.x, eye.z), to(hero.x, hero.z);
        // Whether the way from the camera to the hero, seen from above, crosses the box: the first part of it
        // with room to spare, because what is close to the camera covers more of the screen
        const auto crosses = [&](const Cutaway& c, float margin, float until) {
            const glm::vec2 lo = c.center - c.half - margin, hi = c.center + c.half + margin, way = to - from;
            float enter = 0.0f, leave = until;
            for (int axis = 0; axis < 2; ++axis) {
                if (std::abs(way[axis]) < 1e-5f) {
                    if (from[axis] < lo[axis] || from[axis] > hi[axis]) return false;
                    continue;
                }
                float a = (lo[axis] - from[axis]) / way[axis], b = (hi[axis] - from[axis]) / way[axis];
                if (a > b) std::swap(a, b);
                enter = std::max(enter, a);
                leave = std::min(leave, b);
            }
            // A wall at the hero's own back is behind the camera's view of it, not in the way
            return enter <= leave && enter < 0.97f;
        };
        m_cutting.clear();
        if (!m_backdrop)
            for (std::size_t i = 0; i < m_cutaways.size(); ++i)
                if (glm::distance(m_cutaways[i].center, to) < 14.0f &&
                    (crosses(m_cutaways[i], 0.3f, 1.0f) || crosses(m_cutaways[i], 1.1f, 0.4f)))
                    m_cutting.push_back(int(i));
        const std::size_t direct = m_cutting.size();
        for (std::size_t i = 0; i < m_cutaways.size(); ++i) {
            Cutaway& c = m_cutaways[i];
            bool cut = false;
            for (std::size_t k = 0; k < direct && !cut; ++k) {
                const Cutaway& hit = m_cutaways[std::size_t(m_cutting[k])];
                const glm::vec2 apart = glm::abs(hit.center - c.center);
                cut = std::size_t(m_cutting[k]) == i ||
                      (c.wall && hit.wall && c.alongX == hit.alongX &&
                       (c.alongX ? apart.x < 4.1f && apart.y < 0.1f : apart.y < 4.1f && apart.x < 0.1f));
            }
            c.amount = std::clamp(c.amount + (cut ? dt : -dt) / 0.18f, 0.0f, 1.0f);
        }
    }

    // The cut pieces of the queue, drawn low. After the shadow map: they still cast their whole shadow
    void HollowDescentApp::applyCutaways() {
        if (std::none_of(m_cutaways.begin(), m_cutaways.end(),
                         [](const Cutaway& c) { return c.amount > 0.0f; }))
            return;
        constexpr float kStump = 0.07f; // Of the piece's height
        m_cutQueue.assign(m_queue.items().begin(), m_queue.items().end());
        m_queue.clear();
        for (mge::DrawItem& item : m_cutQueue) {
            const std::size_t entity = std::size_t(item.object >> 32); // Its index + 1 (enqueueModelEntities)
            const int index = entity > 0 && entity <= m_cutawayOf.size() ? m_cutawayOf[entity - 1] : -1;
            if (index >= 0 && m_cutaways[std::size_t(index)].amount > 0.0f) {
                const float t = glm::smoothstep(0.0f, 1.0f, m_cutaways[std::size_t(index)].amount);
                item.model =
                    glm::scale(glm::mat4(1.0f), {1.0f, glm::mix(1.0f, kStump, t), 1.0f}) * item.model;
            }
            m_queue.add(item);
        }
    }

    // Whether a wall of this box is (partly) cut down, and so hides nothing
    auto HollowDescentApp::cutThrough(const mge::Aabb& box) const -> bool {
        return std::any_of(m_cutaways.begin(), m_cutaways.end(), [&](const Cutaway& c) {
            return c.amount > 0.0f && c.center.x + c.half.x > box.min.x &&
                   c.center.x - c.half.x < box.max.x && c.center.y + c.half.y > box.min.z &&
                   c.center.y - c.half.y < box.max.z;
        });
    }

} // namespace hd::app
