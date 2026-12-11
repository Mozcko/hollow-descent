#include "app/Actor.h"

#include <mge/core/anim/AnimationClip.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>

namespace hd {

    void Actor::spawn(mge::Registry& registry, const mge::GpuModel& model,
                      const std::vector<std::string_view>& hidden) {
        m_model = &model;
        m_skin = model.skins.empty() ? nullptr : &model.skins[0];
        m_root = registry.create();
        registry.add<mge::Transform>(m_root, mge::Transform{});
        const mge::ModelInstance instance = mge::instantiateModel(registry, model);
        m_entities = instance.entities;
        for (const mge::Entity e : instance.rootEntities) registry.add<mge::Parent>(e, mge::Parent{m_root});
        m_skinned.clear();
        for (std::size_t i = 0; i < model.nodes.size(); ++i) {
            const mge::Entity e = instance.entities[i];
            if (std::find(hidden.begin(), hidden.end(), std::string_view(model.nodes[i].name)) !=
                hidden.end())
                registry.remove<mge::ModelMeshComponent>(e);
            if (registry.has<mge::SkinnedModelComponent>(e)) m_skinned.push_back(e);
        }
        m_jointEntities.clear();
        if (m_skin) {
            for (const mge::Joint& joint : m_skin->skeleton.joints()) {
                mge::Entity found{};
                for (std::size_t i = 0; i < model.nodes.size(); ++i)
                    if (model.nodes[i].name == joint.name) found = instance.entities[i];
                m_jointEntities.push_back(found);
            }
            m_pose = m_skin->skeleton.restPose();
            m_previousPose = m_pose;
        }
        m_clip = m_previousClip = -1;
    }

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
        m_entities.insert(m_entities.end(), out.begin(), out.end());
        return out;
    }

    void Actor::detach(mge::Registry& registry, Attachment& attachment) {
        for (const mge::Entity e : attachment)
            if (registry.valid(e)) registry.destroy(e);
        attachment.clear();
    }

    void Actor::destroy(mge::Registry& registry) {
        for (const mge::Entity e : m_entities)
            if (registry.valid(e)) registry.destroy(e);
        if (registry.valid(m_root)) registry.destroy(m_root);
        m_entities.clear();
        m_jointEntities.clear();
        m_skinned.clear();
        m_model = nullptr;
        m_skin = nullptr;
    }

    mge::Entity Actor::jointEntity(std::string_view joint) const {
        if (!m_skin) return {};
        const int index = m_skin->skeleton.find(joint);
        return index >= 0 ? m_jointEntities[std::size_t(index)] : mge::Entity{};
    }

    int Actor::clip(std::string_view name) const {
        return m_skin ? m_skin->findClip(name) : -1;
    }

    float Actor::duration(int clip) const {
        if (!m_skin || clip < 0 || std::size_t(clip) >= m_skin->clips.size()) return 1.0f;
        return std::max(m_skin->clips[std::size_t(clip)].duration, 1e-3f);
    }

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

    void Actor::update(mge::Registry& registry, float dt, const glm::vec3& position, float yaw, float scale) {
        if (!m_model) return;
        mge::Transform& root = registry.get<mge::Transform>(m_root);
        root.position = position;
        root.rotation = glm::angleAxis(yaw, glm::vec3(0.0f, 1.0f, 0.0f));
        root.scale = glm::vec3(scale);
        if (!m_skin) return;

        const mge::Skeleton& skeleton = m_skin->skeleton;
        m_pose = skeleton.restPose();
        if (m_clip >= 0 && std::size_t(m_clip) < m_skin->clips.size())
            mge::samplePose(m_skin->clips[std::size_t(m_clip)], m_time, m_loop, m_pose);
        if (m_previousClip >= 0) {
            m_fade += dt;
            if (m_previousLoop) m_previousTime += dt;
            if (m_fade >= m_fadeDuration) {
                m_previousClip = -1;
            } else {
                m_previousPose = skeleton.restPose();
                mge::samplePose(m_skin->clips[std::size_t(m_previousClip)], m_previousTime, m_previousLoop,
                                m_previousPose);
                mge::blendPoses(m_previousPose, m_pose, m_fade / m_fadeDuration, m_pose);
            }
        }
        // Joint entities follow the pose, so whatever hangs from a bone moves with it
        for (std::size_t j = 0; j < m_jointEntities.size(); ++j)
            if (registry.valid(m_jointEntities[j]))
                registry.get<mge::Transform>(m_jointEntities[j]) = m_pose.local[j];
        mge::computeSkinMatrices(skeleton, m_pose, m_skinMatrices);
        for (const mge::Entity e : m_skinned)
            registry.get<mge::SkinnedModelComponent>(e).skin = m_skinMatrices;
    }

} // namespace hd
