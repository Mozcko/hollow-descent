#pragma once

// Small geometry helpers shared by the Game*.cpp files (not part of the game's API)
#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>

namespace hd::detail {

    inline constexpr float kPi = 3.14159265f;

    inline float wrapAngle(float a) {
        while (a > kPi) a -= 2.0f * kPi;
        while (a < -kPi) a += 2.0f * kPi;
        return a;
    }
    inline float approachAngle(float from, float to, float maxStep) {
        return from + std::clamp(wrapAngle(to - from), -maxStep, maxStep);
    }
    inline float yawOf(const glm::vec3& v) {
        return std::atan2(v.x, v.z);
    }
    inline float flatDistance(const glm::vec3& a, const glm::vec3& b) {
        return glm::length(glm::vec2(a.x - b.x, a.z - b.z));
    }
    inline glm::vec3 flatDir(const glm::vec3& from, const glm::vec3& to) {
        glm::vec3 d = to - from;
        d.y = 0.0f;
        const float l = glm::length(d);
        return l > 1e-4f ? d / l : glm::vec3(0.0f, 0.0f, 1.0f);
    }
    // Target in front within reach and the cone
    inline bool inReach(const glm::vec3& from, float yaw, const glm::vec3& target, float reach,
                        float coneDegrees) {
        const glm::vec3 d = target - from;
        const float dist = glm::length(glm::vec2(d.x, d.z));
        if (dist > reach) return false;
        if (dist < 0.5f || coneDegrees >= 360.0f) return true;
        return std::abs(wrapAngle(yawOf(d) - yaw)) <= glm::radians(coneDegrees) * 0.5f;
    }
    inline float chestHeight(float scale) {
        return 1.1f * scale;
    }

} // namespace hd::detail
