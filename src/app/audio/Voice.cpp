#include "app/audio/Voice.h"

#include <mge/core/Random.h>

#include <algorithm>
#include <cctype>
#include <cmath>

namespace hd::app {

    namespace {
        struct ProfileSpec {
            float baseHz;
            float charRate; // Characters per second
            float blipDur;  // Seconds
            float gain;
            float spread; // Semitone variation
            mge::Waveform wave;
            mge::FilterMode filter;
            float cutoff;
        };

        ProfileSpec specFor(VoiceProfile p) {
            switch (p) {
            case VoiceProfile::Narrator:
                return {196.0f, 34.0f, 0.055f, 0.16f, 4.0f, mge::Waveform::Triangle, mge::FilterMode::LowPass,
                        1400.0f};
            case VoiceProfile::Peddler:
                return {165.0f, 32.0f, 0.060f, 0.20f, 5.0f, mge::Waveform::Square, mge::FilterMode::LowPass,
                        1050.0f};
            case VoiceProfile::Krag:
                return {118.0f, 26.0f, 0.075f, 0.24f, 3.5f, mge::Waveform::Saw, mge::FilterMode::LowPass,
                        800.0f};
            case VoiceProfile::Lyra:
                return {
                    330.0f, 38.0f, 0.052f, 0.17f, 6.0f, mge::Waveform::Triangle, mge::FilterMode::BandPass,
                    1800.0f};
            case VoiceProfile::Custodian:
                return {98.0f, 22.0f, 0.090f, 0.25f, 3.0f, mge::Waveform::Saw, mge::FilterMode::LowPass,
                        650.0f};
            case VoiceProfile::Tablet:
                return {420.0f, 30.0f, 0.065f, 0.14f, 7.0f, mge::Waveform::Sine, mge::FilterMode::HighPass,
                        350.0f};
            }
            return {220.0f, 32.0f, 0.055f, 0.16f, 4.0f, mge::Waveform::Triangle, mge::FilterMode::LowPass,
                    1400.0f};
        }

        float vowelSemitone(char c) {
            switch (std::tolower(static_cast<unsigned char>(c))) {
            case 'a': return 2.0f;
            case 'e': return 5.0f;
            case 'i': return 7.0f;
            case 'o': return 0.0f;
            case 'u': return -2.0f;
            default: return 0.0f;
            }
        }
    } // namespace

    mge::Instrument voiceInstrument(VoiceProfile profile) {
        const ProfileSpec s = specFor(profile);
        mge::Instrument inst;
        inst.wave = s.wave;
        inst.pulseWidth = 0.42f;
        inst.filter = s.filter;
        inst.cutoff = s.cutoff;
        inst.resonance = 0.15f;
        inst.gain = s.gain;
        inst.envelope.attack = 0.006f;
        inst.envelope.decay = s.blipDur * 0.65f;
        inst.envelope.sustain = 0.2f;
        inst.envelope.release = 0.025f;
        return inst;
    }

    void TypewriterSpeech::start(std::string text, VoiceProfile profile) {
        m_text = std::move(text);
        m_profile = profile;
        m_shown = 0;
        m_timer = 0.0f;
        m_pause = 0.0f;
        m_step = 0;
    }

    void TypewriterSpeech::clear() {
        m_text.clear();
        m_shown = 0;
        m_timer = 0.0f;
        m_pause = 0.0f;
    }

    void TypewriterSpeech::revealAll() {
        m_shown = m_text.size();
        m_pause = 0.0f;
    }

    void TypewriterSpeech::update(float dt, mge::AudioModule* audio) {
        if (finished() || dt <= 0.0f) return;
        if (m_pause > 0.0f) {
            m_pause = std::max(0.0f, m_pause - dt);
            return;
        }
        const ProfileSpec s = specFor(m_profile);
        const float interval = 1.0f / std::max(8.0f, s.charRate);
        m_timer += dt;
        while (m_timer >= interval && m_shown < m_text.size()) {
            m_timer -= interval;
            const char ch = m_text[m_shown++];
            ++m_step;
            if (ch == '.' || ch == '!' || ch == '?') {
                m_pause = 0.20f;
                break;
            }
            if (ch == ',' || ch == ';' || ch == ':') {
                m_pause = 0.10f;
                break;
            }
            if (audio && std::isalpha(static_cast<unsigned char>(ch)) && (m_step % 2 == 1)) {
                const float jitter =
                    (float(mge::hash2i(int(m_step), int(ch), 0x701c3u) % 100u) / 100.0f - 0.5f) * s.spread;
                const float semi = vowelSemitone(ch) + jitter;
                const float freq = s.baseHz * std::pow(2.0f, semi / 12.0f);
                mge::Instrument inst = voiceInstrument(m_profile);
                inst.pitchSlide = (ch == 'i' || ch == 'e') ? 8.0f : -6.0f;
                audio->playNote(inst, freq, 0.72f, s.blipDur, mge::AudioBus::Voice);
            }
        }
    }

} // namespace hd::app
