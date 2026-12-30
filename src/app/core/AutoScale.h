#pragma once

#include <algorithm>

namespace hd {

    // Automatic resolution for slow machines: while frames take longer than 60 FPS allows, the 3D world is
    // drawn smaller, a step at a time. If that doesn't help (the processor is what's slow, not the graphics
    // card), it goes back to full size and leaves it alone for a while. When all has been smooth for some
    // time it tries one step larger; a try that fails waits twice as long before the next
    class AutoScale {
    public:
        float scale() const { return m_scale; }

        // Once per frame, with its length in seconds. True when the scale changed
        bool update(float dt, bool enabled) {
            if (!enabled) return reset();
            m_time += std::min(dt, 0.25f);
            ++m_frames;
            if (m_time < kWindow) return false;
            const float frame = m_time / float(m_frames);
            m_time = 0.0f;
            m_frames = 0;
            if (m_settling) { // The first window after a change has its hitch: not measured
                m_settling = false;
                return false;
            }
            m_rest = std::max(0.0f, m_rest - kWindow);
            if (frame > kSlow) {
                m_smooth = 0.0f;
                if (m_rest > 0.0f) return false;
                if (m_scale >= 1.0f) m_fullFrame = frame;
                if (m_tried) m_patience = std::min(m_patience * 2.0f, 120.0f);
                m_tried = false;
                if (m_scale <= kSmallest + 0.01f) {
                    if (frame < m_fullFrame * 0.9f) return false; // As small as it goes, and worth it
                    m_rest = 60.0f;
                    return set(1.0f);
                }
                return set(std::max(kSmallest, m_scale - kStep));
            }
            m_smooth += kWindow;
            if (m_scale < 1.0f && m_smooth >= m_patience) {
                m_smooth = 0.0f;
                m_tried = true;
                return set(std::min(1.0f, m_scale + kStep));
            }
            if (m_smooth >= 3.0f) m_tried = false; // The last try held
            return false;
        }

    private:
        static constexpr float kWindow = 0.5f, kSlow = 1.0f / 54.0f, kStep = 0.1f, kSmallest = 0.5f;

        bool set(float scale) {
            m_scale = scale;
            m_settling = true;
            return true;
        }
        bool reset() {
            const bool changed = m_scale < 1.0f;
            *this = AutoScale{};
            return changed;
        }

        float m_scale = 1.0f;
        float m_time = 0.0f;
        int m_frames = 0;
        float m_fullFrame = 0.0f; // A frame's length at full size
        float m_smooth = 0.0f;    // Seconds without a slow window
        float m_patience = 10.0f; // Seconds of that before trying a larger size
        float m_rest = 0.0f;      // Seconds left before trying again
        bool m_tried = false;     // The last change was a try upward
        bool m_settling = false;
    };

} // namespace hd
