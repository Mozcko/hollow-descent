#pragma once

#include <mge/audio/AudioModule.h>
#include <mge/synth/Instrument.h>

#include <cstdint>
#include <string>
#include <string_view>

// Procedural Animalese-style character voice blips triggered per revealed character of dialogue or prologue
// text, using miniGameEngine's synth Instrument API on AudioBus::Voice.
namespace hd::app {

    enum class VoiceProfile : std::uint8_t {
        Narrator,
        Peddler,
        Krag,
        Lyra,
        Custodian,
        Tablet
    };

    mge::Instrument voiceInstrument(VoiceProfile profile);

    class TypewriterSpeech {
    public:
        void start(std::string text, VoiceProfile profile);
        void clear();
        void update(float dt, mge::AudioModule* audio);
        void revealAll();
        bool finished() const { return m_shown >= m_text.size(); }
        bool active() const { return !m_text.empty(); }
        std::string_view visible() const { return std::string_view(m_text).substr(0, m_shown); }
        std::string_view full() const { return m_text; }

    private:
        std::string m_text;
        VoiceProfile m_profile = VoiceProfile::Narrator;
        std::size_t m_shown = 0;
        float m_timer = 0.0f;
        float m_pause = 0.0f;
        std::uint32_t m_step = 0;
    };

} // namespace hd::app
