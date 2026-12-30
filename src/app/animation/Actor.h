#pragma once

#include <mge/core/ecs/Registry.h>
#include <mge/core/ecs/Transform.h>
#include <mge/graphics/GpuModel.h>

#include <glm/glm.hpp>

#include <string_view>
#include <vector>

// An animated character placed in the registry: a body model plus layers (outfit pieces, hair, monsters'
// extra parts) skinned to the same rig, one pose driving all of them, crossfades between clips, and static
// models held by joints (weapons). Clips come from the body's own file or from a shared library
// (AnimLibrary). The view decides the clip and its time every frame from the rules (play), then calls update.
namespace hd {

    // The entities of something attached to a joint (destroy with Actor::detach)
    using Attachment = std::vector<mge::Entity>;

    class Actor {
    public:
        // Instantiates `body` (its first skin drives the pose) and hides the named mesh nodes. `clips`: a
        // shared library for this skeleton (AnimLibrary::clipsFor), or nullptr for the model's own clips
        void spawn(mge::Registry& registry, const mge::GpuModel& body,
                   const std::vector<mge::AnimationClip>* clips = nullptr,
                   const std::vector<std::string_view>& hidden = {});
        // Another skinned model on the same rig (joints matched by name), posed with the body
        void addLayer(mge::Registry& registry, const mge::GpuModel& model,
                      const std::vector<std::string_view>& hidden = {});
        // A static model held by a joint (e.g. "hand_r"), offset in the joint's space
        Attachment attach(mge::Registry& registry, const mge::GpuModel& model, std::string_view joint,
                          const mge::Transform& offset = {});
        static void detach(mge::Registry& registry, Attachment& attachment);
        void destroy(mge::Registry& registry);
        bool valid() const { return m_body.model != nullptr; }

        int clip(std::string_view name) const; // -1 if there is no such clip
        float duration(int clip) const;
        // The clip to show and its time in seconds; a new clip crossfades from the previous one (eased; a
        // change in the middle of a crossfade starts from the pose on screen, so nothing jumps)
        void play(int clip, float time, bool loop, float fade = 0.15f);
        // A clip for the upper body only (from the spine up, eased in at the waist) over the main clip, which
        // keeps the legs: drinking or raising the shield while walking, a flinch while running. `weight` is
        // where the layer heads (0 = off); it moves there over `fade` seconds. clip < 0 keeps the last one
        void playUpper(int clip, float time, bool loop, float weight, float fade = 0.15f);
        // The arms that carry a weapon while moving: `clip`'s arms (the right one, or both) over the main
        // clip, which keeps the legs and the chest. Under playUpper. clip < 0 lets them go over `fade`
        // seconds
        void playArms(int clip, float time, bool both, float fade = 0.15f);
        // Places the root and computes the pose (call once per frame, before TransformSystem::update)
        void update(mge::Registry& registry, float dt, const glm::vec3& position, float yaw,
                    float scale = 1.0f) {
            update(registry, dt, position, yaw, glm::vec3(scale));
        }
        // Per-axis scale: a build (broader, slimmer, taller) on the same rig and clips
        void update(mge::Registry& registry, float dt, const glm::vec3& position, float yaw,
                    const glm::vec3& scale);
        // The cheap part of update, for an actor out of view: it moves and its crossfades go on, but the pose
        // stays, so it comes back into view in the right place and state
        void advance(mge::Registry& registry, float dt, const glm::vec3& position, float yaw,
                     const glm::vec3& scale);
        mge::Entity root() const { return m_root; }
        // Mixes everything this actor shows (body, layers, held models) toward flash.rgb by flash.a (0 = off)
        void setFlash(mge::Registry& registry, const glm::vec4& flash);

        // Every skinned part of the character that is drawn (its body and what it wears)
        template <typename Visit> void eachSkin(mge::Registry& registry, Visit&& visit) {
            const auto parts = [&](const Layer& layer) {
                for (const mge::Entity e : layer.skinned)
                    if (registry.valid(e) && registry.has<mge::SkinnedModelComponent>(e))
                        visit(registry.get<mge::SkinnedModelComponent>(e));
            };
            parts(m_body);
            for (const Layer& layer : m_layers) parts(layer);
        }

    private:
        struct Layer {
            const mge::GpuModel* model = nullptr;
            const mge::Skeleton* skeleton = nullptr;
            std::vector<mge::Entity> entities;
            std::vector<mge::Entity> jointEntities; // Per joint of this layer's skeleton (may be invalid)
            std::vector<mge::Entity> skinned;
            std::vector<int> fromBody; // This layer's joint → the body's joint (-1 = keep the rest pose)
            mge::Pose pose;
            std::vector<glm::mat4> skin;
        };
        Layer instantiate(mge::Registry& registry, const mge::GpuModel& model,
                          const std::vector<std::string_view>& hidden);
        mge::Entity jointEntity(std::string_view joint) const;
        const std::vector<mge::AnimationClip>& clips() const;

        Layer m_body;
        std::vector<Layer> m_layers;
        const std::vector<mge::AnimationClip>* m_clips = nullptr;
        mge::Entity m_root{};
        std::vector<mge::Entity> m_attached;
        int m_clip = -1;
        float m_time = 0.0f;
        bool m_loop = true;
        int m_previousClip = -1;
        float m_previousTime = 0.0f;
        bool m_previousLoop = true;
        float m_fade = 0.0f, m_fadeDuration = 0.0f;
        mge::Pose m_previousPose;
        bool m_frozenFrom = false; // The crossfade starts from m_shown (a change during a crossfade)
        mge::Pose m_shown;         // The pose of the last update
        // The upper-body layer
        int m_upperClip = -1;
        float m_upperTime = 0.0f;
        bool m_upperLoop = false;
        float m_upperTarget = 0.0f, m_upperWeight = 0.0f, m_upperRate = 6.0f;
        // The arms layer
        int m_armsClip = -1;
        float m_armsTime = 0.0f;
        float m_armsTarget = 0.0f, m_armsWeight = 0.0f, m_armsRate = 6.0f;
        bool m_armsBoth = false;
        std::vector<float> m_rightArmMask, m_bothArmsMask;
        std::vector<float> m_upperMask; // Per joint of the body: 0 legs and hips .. 1 chest, arms, head
        mge::Pose m_upperPose;
    };

} // namespace hd
