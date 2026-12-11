#pragma once

#include <mge/core/anim/AnimationClip.h>
#include <mge/core/anim/Skeleton.h>

#include <map>
#include <string>
#include <string_view>
#include <vector>

// The shared humanoid animations (Quaternius Universal Animation Library 1 and 2, CC0, in assets/anim): one
// skeleton, ~85 clips. Every model on that rig (bodies, outfit parts, monsters) plays them: clips are
// retargeted by joint name to each model's skeleton (rotations as they are; the pelvis translation scaled to
// the model's hip height), so models with fewer joints (no fingers) or other proportions work too.
namespace hd {

    class AnimLibrary {
    public:
        bool load(); // assets/anim/ual1.gltf + ual2.gltf
        bool valid() const { return !m_clips.empty(); }

        // The clips for a skeleton (cached by its address: models live for the whole game)
        const std::vector<mge::AnimationClip>& clipsFor(const mge::Skeleton& target);
        // Index of a clip by name in any clipsFor() result (same order), or -1
        int find(std::string_view name) const;

    private:
        mge::Skeleton m_source;
        std::vector<mge::AnimationClip> m_clips;
        std::map<const mge::Skeleton*, std::vector<mge::AnimationClip>> m_retargeted;
    };

} // namespace hd
