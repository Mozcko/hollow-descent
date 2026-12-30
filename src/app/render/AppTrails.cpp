// The ribbon of light a blow leaves behind the weapon: where its edge has been in the last tenth of a second
#include "app/core/App.h"

#include <mge/procgen/MeshData.h>

namespace hd::app {

    namespace {
        constexpr float kTrailLife = 0.13f; // Seconds a point of the ribbon lasts
        constexpr int kSmooth = 4; // Pieces between two frames: a fast swing is an arc, not a polygon

        glm::vec3 catmull(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d,
                          float t) {
            return 0.5f * (2.0f * b + (c - a) * t + (2.0f * a - 5.0f * b + 4.0f * c - d) * t * t +
                           (3.0f * b - a - 3.0f * c + d) * t * t * t);
        }
    } // namespace

    // Once per frame, after the poses: adds where the weapon is now while a blow is going through
    void HollowDescentApp::updateTrails(float dt) {
        const hd::Player& p = m_game->player();
        const bool attack = p.action() == PlayerAction::LightAttack ||
                            p.action() == PlayerAction::HeavyAttack || p.action() == PlayerAction::Skill;
        const hd::AttackDef& a = p.currentAttack();
        const bool cutting = attack && p.weaponDef().grip != hd::Grip::Magic && !p.charging() &&
                             p.actionTime() > a.hitStart - 0.05f && p.actionTime() < a.hitEnd + 0.03f;
        for (std::size_t hand = 0; hand < m_trails.size(); ++hand) {
            std::vector<TrailPoint>& trail = m_trails[hand];
            for (TrailPoint& point : trail) point.age += dt;
            trail.erase(std::remove_if(trail.begin(), trail.end(),
                                       [](const TrailPoint& point) { return point.age > kTrailLife; }),
                        trail.end());
            const bool armed = hand == 0 || p.weaponDef().grip == hd::Grip::Dual;
            if (!cutting || dt <= 0.0f || !armed || hand >= m_playerGear.size() || m_playerGear[hand].empty())
                continue;
            const auto* world = m_registry.tryGet<mge::WorldTransform>(m_playerGear[hand].front());
            if (!world) continue;
            const float tip = weaponTip(m_gearWeapon);
            trail.push_back({glm::vec3(world->matrix * glm::vec4(0.0f, tip * 0.45f, 0.0f, 1.0f)),
                             glm::vec3(world->matrix * glm::vec4(0.0f, tip, 0.0f, 1.0f)), 0.0f});
        }
    }

    // How far the weapon reaches from the hand, in its own space (its highest point)
    auto HollowDescentApp::weaponTip(hd::WeaponId weapon) const -> float {
        const mge::GpuModel& model = weaponModel(weapon);
        float top = 0.2f;
        for (const mge::GpuModelNode& node : model.nodes) {
            if (node.meshIndex < 0) continue;
            for (const mge::GpuModelPrimitive& prim : model.meshes[std::size_t(node.meshIndex)].primitives)
                top = std::max(top, (node.modelMatrix * glm::vec4(prim.localBounds.max, 1.0f)).y);
        }
        return top;
    }

    // Before the render pass: the ribbons as one mesh
    void HollowDescentApp::buildTrails() {
        mge::MeshData mesh;
        for (const std::vector<TrailPoint>& trail : m_trails) {
            if (trail.size() < 2) continue;
            auto at = [&](std::ptrdiff_t i) -> const TrailPoint& {
                return trail[std::size_t(std::clamp<std::ptrdiff_t>(i, 0, std::ptrdiff_t(trail.size()) - 1))];
            };
            std::uint32_t last = 0;
            bool first = true;
            for (std::ptrdiff_t i = 0; i + 1 < std::ptrdiff_t(trail.size()); ++i)
                for (int k = first ? 0 : 1; k <= kSmooth; ++k) {
                    const float t = float(k) / float(kSmooth);
                    const float age = glm::mix(at(i).age, at(i + 1).age, t) / kTrailLife;
                    const float alpha = 0.5f * (1.0f - age) * (1.0f - age);
                    const glm::vec3 up(0.0f, 1.0f, 0.0f);
                    const std::uint32_t base =
                        mesh.addVertex(catmull(at(i - 1).base, at(i).base, at(i + 1).base, at(i + 2).base, t),
                                       up, glm::vec4(1.0f, 1.0f, 1.0f, 0.0f));
                    mesh.addVertex(catmull(at(i - 1).tip, at(i).tip, at(i + 1).tip, at(i + 2).tip, t), up,
                                   glm::vec4(1.0f, 1.0f, 1.0f, alpha));
                    if (!first) mesh.addQuad(last, last + 1, base + 1, base);
                    last = base;
                    first = false;
                }
        }
        m_trailMesh.update(m_gpu->device(), mesh);
        m_trailShown = !mesh.indices.empty();
    }

    // Unlit, in the colour of what the weapon carries (its status), steel for the others
    void HollowDescentApp::drawTrails() {
        if (!m_trailShown) return;
        glm::vec3 colour(0.86f, 0.88f, 0.95f);
        const hd::Player& p = m_game->player();
        hd::Status s = p.weaponDef().status;
        if (p.action() == PlayerAction::Skill && p.skill().status != hd::Status::Count) s = p.skill().status;
        if (s != hd::Status::Count) colour = glm::mix(colour, statusColour(s), 0.65f);
        if (m_game->player().charge() >= 1.0f) colour = {1.0f, 0.82f, 0.45f};
        mge::MeshMaterial light;
        light.flash = glm::vec4(colour, 1.0f);
        light.doubleSided = true;
        light.receivesDecals = false;
        m_renderer->draw(m_trailMesh.mesh(), glm::mat4(1.0f), nullptr, mge::MeshPass::Transparent, light);
    }

} // namespace hd::app
