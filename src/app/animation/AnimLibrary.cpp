#include "app/animation/AnimLibrary.h"

#include <mge/core/Log.h>
#include <mge/gltf/GltfAnimation.h>
#include <mge/gltf/GltfLoader.h>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace hd {

    // Loads the shared clips (the Universal Animation Library and our own HD_ clips)
    bool AnimLibrary::load() {
        // The UAL packs share one joint order; our own clips (hd_clips.glb, re-exported from Blender) may
        // not, so their channels are mapped by joint name onto the UAL skeleton and its rest pose
        for (const char* file : {"anim/ual1.gltf", "anim/ual2.gltf", "anim/hd_clips.glb"}) {
            const std::optional<mge::GltfModel> model = mge::loadGltfFile(file);
            if (!model || model->skins.empty()) {
                MGE_LOG_ERROR("Anim", "Could not load ", file);
                return false;
            }
            const std::optional<mge::Skeleton> skeleton = mge::buildSkeleton(*model, 0);
            if (!skeleton) return false;
            if (m_source.jointCount() == 0) m_source = *skeleton;
            for (mge::AnimationClip& clip : mge::buildAnimationClips(*model, 0)) {
                if (find(clip.name) >= 0) continue; // UAL2 repeats A_TPose
                m_clips.push_back(remap(clip, *skeleton));
            }
        }
        MGE_LOG_INFO("Anim", m_clips.size(), " clips on a ", m_source.jointCount(), "-joint skeleton");
        return valid();
    }

    // Retargets a clip to another skeleton by joint name, relative to each rest pose
    mge::AnimationClip AnimLibrary::remap(const mge::AnimationClip& clip, const mge::Skeleton& from) const {
        mge::AnimationClip out;
        out.name = clip.name;
        for (const mge::AnimationChannel& ch : clip.channels) {
            if (ch.joint < 0 || ch.joint >= from.jointCount()) continue;
            const int joint = m_source.find(from.joint(ch.joint).name);
            if (joint < 0) continue;
            mge::AnimationChannel copy = ch;
            copy.joint = joint;
            if (ch.path == mge::AnimationPath::Rotation) {
                const glm::quat correction =
                    m_source.joint(joint).rest.rotation * glm::inverse(from.joint(ch.joint).rest.rotation);
                for (glm::vec4& v : copy.values) {
                    const glm::quat q = correction * glm::quat(v.w, v.x, v.y, v.z);
                    v = glm::vec4(q.x, q.y, q.z, q.w);
                }
            }
            out.channels.push_back(std::move(copy));
        }
        out.computeDuration();
        out.duration = clip.duration;
        return out;
    }

    int AnimLibrary::find(std::string_view name) const {
        for (std::size_t i = 0; i < m_clips.size(); ++i)
            if (m_clips[i].name == name) return int(i);
        return -1;
    }

    // Every clip retargeted to a skeleton (cached per skeleton)
    const std::vector<mge::AnimationClip>& AnimLibrary::clipsFor(const mge::Skeleton& target) {
        auto it = m_retargeted.find(&target);
        if (it != m_retargeted.end()) return it->second;
        // Joint map by name, and the hip height ratio for the pelvis translation. Rotations are retargeted as
        // offsets from the rest pose (target rest × source rest⁻¹ × clip)
        std::vector<int> map(std::size_t(m_source.jointCount()), -1);
        for (int j = 0; j < m_source.jointCount(); ++j)
            map[std::size_t(j)] = target.find(m_source.joint(j).name);
        const int srcPelvis = m_source.find("pelvis"), dstPelvis = target.find("pelvis");
        float ratio = 1.0f;
        if (srcPelvis >= 0 && dstPelvis >= 0) {
            const float a = glm::length(m_source.joint(srcPelvis).rest.position);
            const float b = glm::length(target.joint(dstPelvis).rest.position);
            if (a > 1e-4f) ratio = b / a;
        }
        std::vector<mge::AnimationClip> out;
        out.reserve(m_clips.size());
        for (const mge::AnimationClip& clip : m_clips) {
            mge::AnimationClip c;
            c.name = clip.name;
            for (const mge::AnimationChannel& ch : clip.channels) {
                const int joint =
                    ch.joint >= 0 && ch.joint < int(map.size()) ? map[std::size_t(ch.joint)] : -1;
                if (joint < 0 || ch.path == mge::AnimationPath::Scale) continue;
                if (ch.path == mge::AnimationPath::Translation && ch.joint != srcPelvis) continue;
                mge::AnimationChannel copy = ch;
                copy.joint = joint;
                if (ch.path == mge::AnimationPath::Translation) {
                    for (glm::vec4& v : copy.values) v = glm::vec4(glm::vec3(v) * ratio, v.w);
                } else {
                    // The clip's rotation relative to the source rest, applied on the target's rest: models
                    // whose bones rest a little differently (other proportions) keep the pose's intent
                    const glm::quat correction = target.joint(joint).rest.rotation *
                                                 glm::inverse(m_source.joint(ch.joint).rest.rotation);
                    for (glm::vec4& v : copy.values) {
                        const glm::quat q = correction * glm::quat(v.w, v.x, v.y, v.z);
                        v = glm::vec4(q.x, q.y, q.z, q.w);
                    }
                }
                c.channels.push_back(std::move(copy));
            }
            c.computeDuration();
            c.duration = clip.duration; // Keep the original length even if a channel was dropped
            out.push_back(std::move(c));
        }
        return m_retargeted.emplace(&target, std::move(out)).first->second;
    }

} // namespace hd
