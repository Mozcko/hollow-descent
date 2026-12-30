#include "app/animation/Actor.h"

#include <mge/core/anim/AnimationClip.h>
#include <mge/core/anim/AnimatorPose.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>

namespace hd {

    namespace {
        const std::vector<mge::AnimationClip> kNoClips;

        // Eases a crossfade: slow out of the old pose, slow into the new one
        float ease(float t) {
            t = std::clamp(t, 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }
        // out = a → b by each joint's weight (translation and scale lerped, rotation slerped)
        void blendMasked(const mge::Pose& a, const mge::Pose& b, const std::vector<float>& weights,
                         float scale, mge::Pose& out) {
            for (std::size_t j = 0; j < out.local.size() && j < weights.size(); ++j) {
                const float w = weights[j] * scale;
                if (w <= 0.0f) {
                    out.local[j] = a.local[j];
                    continue;
                }
                const mge::Transform& x = a.local[j];
                const mge::Transform& y = b.local[j];
                out.local[j].position = glm::mix(x.position, y.position, w);
                out.local[j].scale = glm::mix(x.scale, y.scale, w);
                out.local[j].rotation = glm::slerp(x.rotation, y.rotation, w);
            }
        }
    } // namespace

    // Creates the entities of one model (body or outfit piece) under the actor's root
    Actor::Layer Actor::instantiate(mge::Registry& registry, const mge::GpuModel& model,
                                    const std::vector<std::string_view>& hidden) {
        Layer layer;
        layer.model = &model;
        const mge::GpuModelSkin* skin = model.skins.empty() ? nullptr : &model.skins[0];
        layer.skeleton = skin ? &skin->skeleton : nullptr;
        const mge::ModelInstance instance = mge::instantiateModel(registry, model);
        layer.entities = instance.entities;
        for (const mge::Entity e : instance.rootEntities) registry.add<mge::Parent>(e, mge::Parent{m_root});
        for (std::size_t i = 0; i < model.nodes.size(); ++i) {
            const mge::Entity e = instance.entities[i];
            if (std::find(hidden.begin(), hidden.end(), std::string_view(model.nodes[i].name)) !=
                hidden.end()) {
                registry.remove<mge::ModelMeshComponent>(e);
                registry.remove<mge::SkinnedModelComponent>(e);
            }
            if (registry.has<mge::SkinnedModelComponent>(e)) layer.skinned.push_back(e);
        }
        if (layer.skeleton) {
            for (const mge::Joint& joint : layer.skeleton->joints()) {
                mge::Entity found{};
                // A joint is a node without a mesh: a mesh node may share a bone's name (a "thigh_l" piece)
                for (std::size_t i = 0; i < model.nodes.size() && !registry.valid(found); ++i)
                    if (model.nodes[i].meshIndex < 0 && model.nodes[i].name == joint.name)
                        found = instance.entities[i];
                layer.jointEntities.push_back(found);
            }
            layer.pose = layer.skeleton->restPose();
        }
        return layer;
    }

    // Creates the character from its body model; its skeleton drives every layer added later
    void Actor::spawn(mge::Registry& registry, const mge::GpuModel& body,
                      const std::vector<mge::AnimationClip>* clips,
                      const std::vector<std::string_view>& hidden) {
        m_root = registry.create();
        registry.add<mge::Transform>(m_root, mge::Transform{});
        m_body = instantiate(registry, body, hidden);
        m_clips = clips;
        m_layers.clear();
        m_clip = m_previousClip = m_upperClip = -1;
        m_upperWeight = m_upperTarget = 0.0f;
        m_upperMask.clear();
        m_rightArmMask.clear();
        m_bothArmsMask.clear();
        if (const mge::Skeleton* skeleton = m_body.skeleton) {
            // The upper body: spine_01 and everything above it, half at spine_01 and most at spine_02 so the
            // waist turns with the legs
            m_upperMask = mge::maskFromJoint(*skeleton, skeleton->find("spine_01"));
            const auto soften = [&](const char* joint, float w) {
                const int j = skeleton->find(joint);
                if (j >= 0 && std::size_t(j) < m_upperMask.size()) m_upperMask[std::size_t(j)] = w;
            };
            soften("spine_01", 0.5f);
            soften("spine_02", 0.8f);
            // From the upper arms on: the shoulders keep the rhythm of the steps
            m_rightArmMask = mge::maskFromJoint(*skeleton, skeleton->find("upperarm_r"));
            m_bothArmsMask = mge::maskFromJoint(*skeleton, skeleton->find("upperarm_l"));
            for (std::size_t j = 0; j < m_bothArmsMask.size() && j < m_rightArmMask.size(); ++j)
                m_bothArmsMask[j] = std::max(m_bothArmsMask[j], m_rightArmMask[j]);
        }
    }

    // Adds clothes or armour skinned to the same rig: its joints follow the body's skeleton
    void Actor::addLayer(mge::Registry& registry, const mge::GpuModel& model,
                         const std::vector<std::string_view>& hidden) {
        Layer layer = instantiate(registry, model, hidden);
        if (layer.skeleton && m_body.skeleton) {
            for (const mge::Joint& joint : layer.skeleton->joints())
                layer.fromBody.push_back(m_body.skeleton->find(joint.name));
        }
        m_layers.push_back(std::move(layer));
    }

    // Tints the whole character (the white flash when hit)
    void Actor::setFlash(mge::Registry& registry, const glm::vec4& flash) {
        auto skinned = [&](const Layer& layer) {
            for (const mge::Entity e : layer.skinned)
                if (registry.valid(e) && registry.has<mge::SkinnedModelComponent>(e))
                    registry.get<mge::SkinnedModelComponent>(e).material.flash = flash;
        };
        skinned(m_body);
        for (const Layer& layer : m_layers) skinned(layer);
        for (const mge::Entity e : m_attached)
            if (registry.valid(e) && registry.has<mge::ModelMeshComponent>(e))
                registry.get<mge::ModelMeshComponent>(e).material.flash = flash;
    }

    // Fixes a rigid model (weapon, shield) to a joint, with an offset
    Attachment Actor::attach(mge::Registry& registry, const mge::GpuModel& model, std::string_view joint,
                             const mge::Transform& offset) {
        Attachment out;
        const mge::Entity parent = jointEntity(joint);
        if (!registry.valid(parent)) return out;
        const mge::Entity holder = registry.create();
        registry.add<mge::Transform>(holder, offset);
        registry.add<mge::Parent>(holder, mge::Parent{parent});
        out.push_back(holder);
        const mge::ModelInstance instance = mge::instantiateModel(registry, model);
        for (const mge::Entity e : instance.rootEntities) registry.add<mge::Parent>(e, mge::Parent{holder});
        out.insert(out.end(), instance.entities.begin(), instance.entities.end());
        m_attached.insert(m_attached.end(), out.begin(), out.end());
        return out;
    }

    void Actor::detach(mge::Registry& registry, Attachment& attachment) {
        for (const mge::Entity e : attachment)
            if (registry.valid(e)) registry.destroy(e);
        attachment.clear();
    }

    // Removes every entity of the character
    void Actor::destroy(mge::Registry& registry) {
        auto kill = [&](const std::vector<mge::Entity>& list) {
            for (const mge::Entity e : list)
                if (registry.valid(e)) registry.destroy(e);
        };
        kill(m_body.entities);
        for (const Layer& l : m_layers) kill(l.entities);
        kill(m_attached);
        if (registry.valid(m_root)) registry.destroy(m_root);
        m_body = {};
        m_layers.clear();
        m_attached.clear();
        m_clips = nullptr;
    }

    // The entity of a joint by name, or none
    mge::Entity Actor::jointEntity(std::string_view joint) const {
        if (!m_body.skeleton) return {};
        const int index = m_body.skeleton->find(joint);
        return index >= 0 ? m_body.jointEntities[std::size_t(index)] : mge::Entity{};
    }

    const std::vector<mge::AnimationClip>& Actor::clips() const {
        if (m_clips) return *m_clips;
        if (m_body.model && !m_body.model->skins.empty()) return m_body.model->skins[0].clips;
        return kNoClips;
    }

    // A clip's index by name (-1 if missing), and its length in seconds
    int Actor::clip(std::string_view name) const {
        const auto& all = clips();
        for (std::size_t i = 0; i < all.size(); ++i)
            if (all[i].name == name) return int(i);
        return -1;
    }

    float Actor::duration(int clip) const {
        const auto& all = clips();
        if (clip < 0 || std::size_t(clip) >= all.size()) return 1.0f;
        return std::max(all[std::size_t(clip)].duration, 1e-3f);
    }

    // Shows `clip` at `time` seconds. Changing clip crossfades from the old one over `fade` seconds.
    // The caller owns the time, so animation follows the rules' timers exactly
    void Actor::play(int clip, float time, bool loop, float fade) {
        if (clip != m_clip) {
            if (m_clip >= 0 && fade > 0.0f) {
                // Already crossfading: start from what is on screen, not from the clip that was fading in
                m_frozenFrom = m_previousClip >= 0 && !m_shown.local.empty();
                if (m_frozenFrom) m_previousPose = m_shown;
                m_previousClip = m_clip;
                m_previousTime = m_time;
                m_previousLoop = m_loop;
                m_fade = 0.0f;
                m_fadeDuration = fade;
            } else {
                m_previousClip = -1;
                m_frozenFrom = false;
            }
            m_clip = clip;
        }
        m_time = time;
        m_loop = loop;
    }

    void Actor::playUpper(int clip, float time, bool loop, float weight, float fade) {
        if (clip >= 0) {
            m_upperClip = clip;
            m_upperTime = time;
            m_upperLoop = loop;
        }
        m_upperTarget = m_upperClip >= 0 ? std::clamp(weight, 0.0f, 1.0f) : 0.0f;
        m_upperRate = 1.0f / std::max(fade, 0.01f);
    }

    void Actor::playArms(int clip, float time, bool both, float fade) {
        if (clip >= 0) {
            m_armsClip = clip;
            m_armsTime = time;
            m_armsBoth = both;
        }
        m_armsTarget = clip >= 0 ? 1.0f : 0.0f;
        m_armsRate = 1.0f / std::max(fade, 0.01f);
    }

    // Poses the skeleton (blending during a crossfade) and places the character in the world
    void Actor::advance(mge::Registry& registry, float dt, const glm::vec3& position, float yaw,
                        const glm::vec3& scale) {
        if (!m_body.model) return;
        mge::Transform& root = registry.get<mge::Transform>(m_root);
        root.position = position;
        root.rotation = glm::angleAxis(yaw, glm::vec3(0.0f, 1.0f, 0.0f));
        root.scale = scale;
        if (m_previousClip >= 0) {
            m_fade += dt;
            if (m_previousLoop) m_previousTime += dt;
            if (m_fade >= m_fadeDuration || std::size_t(m_previousClip) >= clips().size()) {
                m_previousClip = -1;
                m_frozenFrom = false;
            }
        }
        const float step = dt * m_upperRate;
        m_upperWeight += std::clamp(m_upperTarget - m_upperWeight, -step, step);
        const float armsStep = dt * m_armsRate;
        m_armsWeight += std::clamp(m_armsTarget - m_armsWeight, -armsStep, armsStep);
    }

    void Actor::update(mge::Registry& registry, float dt, const glm::vec3& position, float yaw,
                       const glm::vec3& scale) {
        advance(registry, dt, position, yaw, scale);
        if (!m_body.model || !m_body.skeleton) return;

        const auto& all = clips();
        const mge::Skeleton& skeleton = *m_body.skeleton;
        mge::Pose& pose = m_body.pose;
        pose = skeleton.restPose();
        if (m_clip >= 0 && std::size_t(m_clip) < all.size())
            mge::samplePose(all[std::size_t(m_clip)], m_time, m_loop, pose);
        if (m_previousClip >= 0) {
            if (!m_frozenFrom) {
                m_previousPose = skeleton.restPose();
                mge::samplePose(all[std::size_t(m_previousClip)], m_previousTime, m_previousLoop,
                                m_previousPose);
            }
            mge::blendPoses(m_previousPose, pose, ease(m_fade / m_fadeDuration), pose);
        }
        // The arms that carry the weapon, then the upper body, each over the last by its mask
        const std::vector<float>& arms = m_armsBoth ? m_bothArmsMask : m_rightArmMask;
        if (m_armsWeight > 0.001f && m_armsClip >= 0 && std::size_t(m_armsClip) < all.size() &&
            arms.size() == pose.local.size()) {
            m_upperPose = pose;
            mge::samplePose(all[std::size_t(m_armsClip)], m_armsTime, true, m_upperPose);
            blendMasked(pose, m_upperPose, arms, ease(m_armsWeight), pose);
        }
        if (m_upperWeight > 0.001f && m_upperClip >= 0 && std::size_t(m_upperClip) < all.size() &&
            m_upperMask.size() == pose.local.size()) {
            m_upperPose = pose; // Joints the clip doesn't animate keep the main pose
            mge::samplePose(all[std::size_t(m_upperClip)], m_upperTime, m_upperLoop, m_upperPose);
            blendMasked(pose, m_upperPose, m_upperMask, ease(m_upperWeight), pose);
        }
        m_shown = pose;
        // Joint entities follow the pose (whatever hangs from a bone moves with it); the skins follow too
        for (std::size_t j = 0; j < m_body.jointEntities.size(); ++j)
            if (registry.valid(m_body.jointEntities[j]))
                registry.get<mge::Transform>(m_body.jointEntities[j]) = pose.local[j];
        mge::computeSkinMatrices(skeleton, pose, m_body.skin);
        for (const mge::Entity e : m_body.skinned)
            registry.get<mge::SkinnedModelComponent>(e).skin = m_body.skin;
        for (Layer& layer : m_layers) {
            if (!layer.skeleton) continue;
            layer.pose = layer.skeleton->restPose();
            for (std::size_t j = 0; j < layer.fromBody.size(); ++j)
                if (layer.fromBody[j] >= 0) layer.pose.local[j] = pose.local[std::size_t(layer.fromBody[j])];
            mge::computeSkinMatrices(*layer.skeleton, layer.pose, layer.skin);
            for (const mge::Entity e : layer.skinned)
                registry.get<mge::SkinnedModelComponent>(e).skin = layer.skin;
        }
    }

} // namespace hd
