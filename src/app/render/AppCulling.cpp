// What isn't drawn: models off screen or behind walls, characters nobody can see, and the shadow casters of
// each cascade, in instanced batches
#include "app/core/App.h"

namespace hd::app {

    namespace {
        // The clip space of what can be seen at all: the camera's, but no farther than the fog lets through
        glm::mat4 seenThroughFog(const glm::mat4& view, float fovY, float aspect, float reach) {
            return glm::perspectiveRH_ZO(fovY, aspect, 0.1f, reach) * view;
        }
    } // namespace

    // The frustum of this frame. It also decides which creatures are posed in the next one (animate)
    void HollowDescentApp::setSeen(const glm::mat4& view, float fovY, float aspect) {
        m_seen = mge::Frustum::fromViewProjection(seenThroughFog(view, fovY, aspect, kSightReach));
        m_seenSet = true;
    }

    // Whether a character there can matter to the picture: in view, or near enough to it to cast its shadow
    // into it
    auto HollowDescentApp::nearView(const mge::Sphere& body) const -> bool {
        return !m_seenSet || m_seen.intersects(mge::Sphere{body.center, body.radius + kShadowReach});
    }

    // Around a creature with everything it carries: blades, horns, banners, a body on the floor
    auto HollowDescentApp::boundsOf(const glm::vec3& feet, float scale) -> mge::Sphere {
        return {feet + glm::vec3(0.0f, 1.1f * scale, 0.0f), 2.4f * scale};
    }

    // Every character but the hero, with its bounds
    void HollowDescentApp::eachActor(const std::function<void(hd::Actor&, const mge::Sphere&)>& visit) {
        for (std::size_t i = 0; i < m_enemyViews.size() && i < m_game->enemies().size(); ++i) {
            const hd::Enemy& e = m_game->enemies()[i];
            visit(m_enemyViews[i].actor,
                  boundsOf(enemyPose(i).position, m_game->rules.stats(e.kind).scale * e.size));
        }
        for (std::size_t i = 0; i < m_chestActors.size() && i < m_game->chests().size(); ++i)
            visit(m_chestActors[i], boundsOf(m_game->chests()[i].position, 1.0f));
        const hd::Dungeon& dungeon = m_game->dungeon();
        if (m_merchant.valid()) visit(m_merchant, boundsOf(dungeon.merchant(), 1.2f));
        if (dungeon.hasLyra() && m_lyra.valid()) visit(m_lyra, boundsOf(dungeon.lyra(), 1.2f));
        if (dungeon.hasKrag() && m_krag.valid()) visit(m_krag, boundsOf(dungeon.krag(), 1.2f));
    }

    // Leaves out of the drawing the characters that `keep` refuses, until showActors: the engine skips a
    // skinned model without matrices, so theirs are set aside
    void HollowDescentApp::hideActors(const std::function<bool(const mge::Sphere&)>& keep) {
        eachActor([&](hd::Actor& actor, const mge::Sphere& body) {
            if (keep(body)) return;
            actor.eachSkin(m_registry, [&](mge::SkinnedModelComponent& skin) {
                if (skin.skin.empty()) return; // Already hidden
                m_hiddenSkins.emplace_back(&skin, std::move(skin.skin));
                skin.skin.clear();
            });
        });
    }

    void HollowDescentApp::showActors() {
        for (auto& [component, matrices] : m_hiddenSkins) component->skin = std::move(matrices);
        m_perf.hiddenActors = m_hiddenSkins.size();
        m_hiddenSkins.clear();
    }

    // The sun's shadow map. The casters go in instanced batches by 12 m cells, uploaded once and used by all
    // the cascades; each cascade takes the cells that reach it
    void HollowDescentApp::renderShadows(mge::CommandBuffer& cmd, const glm::mat4& view, float fovY,
                                         float aspect, const glm::vec3& sun, bool skinned) {
        constexpr float kCell = 12.0f;
        m_shadowInstances->clear();
        const std::vector<mge::InstanceBatch> batches =
            mge::batchQueue(m_queue, m_shadowInstances->instances(), kCell);
        m_shadowInstances->upload();
        m_shadowBounds.assign(batches.size(), mge::Aabb{});
        for (std::size_t b = 0; b < batches.size(); ++b) {
            if (!batches[b].instanced) continue;
            for (std::uint32_t i = 0; i < batches[b].count; ++i) {
                const mge::Sphere s = mge::worldBounds(
                    *batches[b].mesh, m_shadowInstances->instances()[batches[b].first + i].model);
                m_shadowBounds[b].min = glm::min(m_shadowBounds[b].min, s.center - s.radius);
                m_shadowBounds[b].max = glm::max(m_shadowBounds[b].max, s.center + s.radius);
            }
        }
        const mge::ShadowCascades cascades =
            mge::computeShadowCascades(view, fovY, aspect, 0.1f, sun, m_shadows->settings());
        m_perf.shadowDraws = 0;
        m_shadows->render(cmd, cascades, [&](mge::ShadowPass& pass) {
            for (std::size_t b = 0; b < batches.size(); ++b) {
                const mge::InstanceBatch& batch = batches[b];
                if (batch.pass == mge::MeshPass::Transparent) continue; // Casts none
                if (!batch.instanced || batch.pass == mge::MeshPass::Cutout) {
                    for (std::uint32_t i = 0; i < std::max(batch.count, 1u); ++i)
                        pass.draw(*batch.mesh,
                                  batch.instanced ? m_shadowInstances->instances()[batch.first + i].model
                                                  : batch.model,
                                  batch.texture, batch.pass == mge::MeshPass::Cutout);
                } else if (pass.frustum().intersects(m_shadowBounds[b])) {
                    pass.drawInstanced(*batch.mesh, *m_shadowInstances, batch.first, batch.count);
                }
            }
            if (skinned) mge::drawSkinnedModels(m_registry, pass, *m_palette);
            m_perf.shadowDraws += pass.drawCalls();
        });
    }

    // Removes from the queue what the camera can't see (nor would through the fog) or what the occluders
    // (walls) hide; returns how many
    auto HollowDescentApp::cullHidden(const glm::mat4& viewProj, const glm::vec3& eye) -> std::size_t {
        const Timed timed(m_perf.cullAcc);
        m_occlusion.begin(viewProj);
        for (const mge::Aabb& box : m_occluders) {
            const glm::vec3 nearest = glm::clamp(eye, box.min, box.max);
            if (glm::length(nearest - eye) > kOccluderRange) continue; // Far walls hide little, cost the same
            if (glm::all(glm::greaterThan(eye, box.min - 0.3f)) &&
                glm::all(glm::lessThan(eye, box.max + 0.3f)))
                continue; // The camera inside (or touching) a wall must not hide the whole room
            if (m_seen.intersects(box) && !cutThrough(box)) m_occlusion.addOccluder(box);
        }
        m_occlusion.finish();
        return m_queue.cull(&m_seen, &m_occlusion);
    }

} // namespace hd::app
