#include "app/animation/Actor.h"

#include <mge/core/anim/AnimationClip.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>

namespace hd {

    namespace {
        const std::vector<mge::AnimationClip> kNoClips;
    }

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
        m_clip = m_previousClip = -1;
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
                m_previousClip = m_clip;
                m_previousTime = m_time;
                m_previousLoop = m_loop;
                m_fade = 0.0f;
                m_fadeDuration = fade;
            } else {
                m_previousClip = -1;
            }
            m_clip = clip;
        }
        m_time = time;
        m_loop = loop;
    }

    // Poses the skeleton (blending during a crossfade) and places the character in the world
    void Actor::update(mge::Registry& registry, float dt, const glm::vec3& position, float yaw,
                       const glm::vec3& scale) {
        if (!m_body.model) return;
        mge::Transform& root = registry.get<mge::Transform>(m_root);
        root.position = position;
        root.rotation = glm::angleAxis(yaw, glm::vec3(0.0f, 1.0f, 0.0f));
        root.scale = scale;
        if (!m_body.skeleton) return;

        const auto& all = clips();
        const mge::Skeleton& skeleton = *m_body.skeleton;
        mge::Pose& pose = m_body.pose;
        pose = skeleton.restPose();
        if (m_clip >= 0 && std::size_t(m_clip) < all.size())
            mge::samplePose(all[std::size_t(m_clip)], m_time, m_loop, pose);
        if (m_previousClip >= 0) {
            m_fade += dt;
            if (m_previousLoop) m_previousTime += dt;
            if (m_fade >= m_fadeDuration || std::size_t(m_previousClip) >= all.size()) {
                m_previousClip = -1;
            } else {
                m_previousPose = skeleton.restPose();
                mge::samplePose(all[std::size_t(m_previousClip)], m_previousTime, m_previousLoop,
                                m_previousPose);
                mge::blendPoses(m_previousPose, pose, m_fade / m_fadeDuration, pose);
            }
        }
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
