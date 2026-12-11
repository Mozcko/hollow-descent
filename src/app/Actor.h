#pragma once

#include <mge/core/ecs/Registry.h>
#include <mge/core/ecs/Transform.h>
#include <mge/graphics/GpuModel.h>

#include <glm/glm.hpp>

#include <initializer_list>
#include <string_view>
#include <vector>

// A KayKit character placed in the registry: the model's entities under one root, its joints driven by the
// animation (so helmets, capes and attached weapons follow the bones), and crossfades between clips.
// The view decides the clip and its time every frame from the rules (play), then calls update.
namespace hd {

    // The entities of something attached to a joint (destroy with Actor::detach)
    using Attachment = std::vector<mge::Entity>;

    class Actor {
    public:
        // Instantiates `model` (its first skin) and hides the named mesh nodes (e.g. the built-in weapons)
        void spawn(mge::Registry& registry, const mge::GpuModel& model,
                   const std::vector<std::string_view>& hidden = {});
        // A static model held by a joint (e.g. "handslot.r"), offset in the joint's space
        Attachment attach(mge::Registry& registry, const mge::GpuModel& model, std::string_view joint,
                          const mge::Transform& offset = {});
        static void detach(mge::Registry& registry, Attachment& attachment);
        void destroy(mge::Registry& registry);
        bool valid() const { return m_model != nullptr; }

        int clip(std::string_view name) const; // -1 if the model has no such clip
        float duration(int clip) const;
        // The clip to show and its time in seconds; a new clip crossfades from the previous one
        void play(int clip, float time, bool loop, float fade = 0.15f);
        // Places the root and computes the pose (call once per frame, before TransformSystem::update)
        void update(mge::Registry& registry, float dt, const glm::vec3& position, float yaw,
                    float scale = 1.0f);
        mge::Entity root() const { return m_root; }

    private:
        mge::Entity jointEntity(std::string_view joint) const;

        const mge::GpuModel* m_model = nullptr;
        const mge::GpuModelSkin* m_skin = nullptr;
        mge::Entity m_root{};
        std::vector<mge::Entity> m_entities;      // Model nodes, then attachments
        std::vector<mge::Entity> m_jointEntities; // Per skeleton joint (node entity), may be invalid
        std::vector<mge::Entity> m_skinned;       // Entities with a SkinnedModelComponent
        int m_clip = -1;
        float m_time = 0.0f;
        bool m_loop = true;
        int m_previousClip = -1;
        float m_previousTime = 0.0f;
        bool m_previousLoop = true;
        float m_fade = 0.0f, m_fadeDuration = 0.0f;
        mge::Pose m_pose, m_previousPose;
        std::vector<glm::mat4> m_skinMatrices;
    };

} // namespace hd
