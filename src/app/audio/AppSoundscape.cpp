// The soundscape: the hero's footsteps on whatever is underfoot, and each stratum's ambience (a looping bed
// and distant sounds scattered around the hero). View only: the rules never hear any of it
#include "app/core/App.h"

namespace hd::app {

    namespace {
        // Distant one-shots by stratum (indices into the ambience sounds: drip, creak, clang, hiss, chime,
        // stones)
        constexpr std::array<std::array<int, 3>, hd::kActs> kAmbientSets{{
            {5, 1, 0}, // The Barracks: rubble, old timber, a drip
            {0, 0, 5}, // The Galleries: water above all
            {2, 3, 5}, // The Forges: hammers, steam vents
            {4, 4, 5}, // The Hollow Heart: crystal ringing
        }};
        constexpr float kBedGain = 0.55f; // The bed under the music and the effects

        // Which voice a creature has: beasts growl, spirits (echoes, shades) wail, constructs grind and groan
        std::size_t voiceFamily(hd::EnemyKind kind) {
            switch (kind) {
            case hd::EnemyKind::Mage:
            case hd::EnemyKind::Hexer:
            case hd::EnemyKind::Shade:
            case hd::EnemyKind::AbyssalWeaver: return 1;
            case hd::EnemyKind::Husk:
            case hd::EnemyKind::Golem:
            case hd::EnemyKind::ForgeColossus:
            case hd::EnemyKind::Warden: return 2;
            default: return 0;
            }
        }
        // How its feet sound: 0 none (spirits glide), 1 chitin taps, 2 heavy thuds
        int footfallWeight(hd::EnemyKind kind, float scale) {
            if (voiceFamily(kind) == 1) return 0;
            return scale >= 1.1f || voiceFamily(kind) == 2 ? 2 : 1;
        }
        // Bigger creatures speak lower
        float voicePitch(float scale) {
            return std::clamp(1.0f / std::pow(scale, 0.8f), 0.6f, 1.25f);
        }
    } // namespace

    // What the floor under `p` is made of: the dungeon piece of its cell (Dungeon::pieces), by stratum. The
    // second floor tile is earth in the Galleries, planks in the Forges and crystal-set stone in the Heart;
    // spike traps and the trapdoor are iron
    auto HollowDescentApp::surfaceAt(const glm::vec3& p) const -> Surface {
        const hd::Dungeon& d = m_game->dungeon();
        const glm::ivec2 cell = hd::Dungeon::cellAt(p);
        if (cell == d.trapdoorCell()) return Surface::Metal;
        for (const hd::SpikeTrap& trap : d.traps())
            if (hd::Dungeon::cellAt(trap.center) == cell) return Surface::Metal;
        const glm::vec3 centre = hd::Dungeon::cellCenter(cell);
        for (const hd::Piece& piece : d.pieces()) {
            if (piece.kind != hd::PieceKind::FloorAlt) continue;
            if (std::abs(piece.position.x - centre.x) < 0.1f &&
                std::abs(piece.position.z - centre.z) < 0.1f) {
                switch (hd::actOf(m_game->depth())) {
                case 1: return Surface::Earth;
                case 2: return Surface::Wood;
                case 3: return Surface::Crystal;
                default: return Surface::Stone;
                }
            }
        }
        return Surface::Stone;
    }

    // A foot lands: the surface's step, louder the faster the hero goes, with mail shifting under heavy
    // armour
    void HollowDescentApp::footstep(float speed) {
        if (!m_game) return;
        const float gain = std::clamp(0.12f + 0.045f * speed, 0.15f, 0.5f);
        play(m_sndStep[std::size_t(surfaceAt(m_game->player().position()))], gain);
        const float load = m_game->player().loadFactor();
        if (load > 0.4f) play(m_sndStepMail, gain * 0.6f * load);
    }

    // The ambience of the stratum the hero is in: its bed, faded in over two seconds (and out on the title,
    // at death and on the way between strata), and every 4 to 11 s a distant sound from some direction,
    // muffled by the stone between
    void HollowDescentApp::updateAmbience(float dt) {
        if (!m_audio) return;
        mge::Mixer& mixer = m_audio->mixer();
        const bool inRun = m_game && m_screen != Screen::Title && m_screen != Screen::ClassSelect &&
                           m_screen != Screen::Prologue && !m_game->player().dead();
        const int act = inRun ? std::clamp(hd::actOf(m_game->depth()), 0, hd::kActs - 1) : -1;
        if (act != m_ambAct) {
            // Fade the old bed out first; start the new one once it is silent
            m_ambGain = std::max(0.0f, m_ambGain - dt * 0.5f);
            if (m_ambVoice) mixer.setVoiceParams(m_ambVoice, m_ambGain * kBedGain, 0.0f);
            if (m_ambGain > 0.0f) return;
            if (m_ambVoice) mixer.stopNote(m_ambVoice);
            m_ambVoice = {};
            m_ambAct = act;
            if (act < 0 || m_sndAmbBed[std::size_t(act)].takes.empty()) return;
            mge::SampleVoiceDesc bed;
            bed.gain = 0.0f;
            bed.loop = true;
            bed.priority = 10; // Never stolen by a burst of effects
            m_ambVoice = mixer.playSampleVoice(m_sndAmbBed[std::size_t(act)].takes.front(), bed);
            return;
        }
        if (act < 0) return;
        if (m_ambGain < 1.0f) {
            m_ambGain = std::min(1.0f, m_ambGain + dt * 0.5f);
            if (m_ambVoice) mixer.setVoiceParams(m_ambVoice, m_ambGain * kBedGain, 0.0f);
        }
        m_ambNext -= dt;
        if (m_ambNext > 0.0f) return;
        auto random = [this] { // xorshift32, 0..1
            m_sfxRandom ^= m_sfxRandom << 13;
            m_sfxRandom ^= m_sfxRandom >> 17;
            m_sfxRandom ^= m_sfxRandom << 5;
            return float(m_sfxRandom & 0xFFFFFFu) / float(0xFFFFFF);
        };
        m_ambNext = 4.0f + 7.0f * random();
        const std::array<const Sound*, 6> sounds{&m_sndAmbDrip, &m_sndAmbCreak, &m_sndAmbClang,
                                                 &m_sndAmbHiss, &m_sndAmbChime, &m_sndAmbStones};
        const auto& set = kAmbientSets[std::size_t(act)];
        const Sound& sound = *sounds[std::size_t(set[std::size_t(random() * 3.0f) % 3])];
        playVoice(sound, 0.12f + 0.2f * random(), 1.4f * random() - 0.7f, 1800.0f + 4000.0f * random());
    }

    void HollowDescentApp::creatureSounds(EnemyView& v, const hd::Enemy& e, float dt) {
        if (!m_game) return;
        const hd::EnemyStats& stats = m_game->rules.stats(e.kind);
        const CreatureVoice& voice = m_crtVoices[voiceFamily(e.kind)];
        const float pitch = voicePitch(stats.scale);
        const float distance = glm::length(e.position - m_game->player().position());
        if (e.state != v.heard) {
            if (e.state == hd::EnemyState::Notice && m_clock - m_lastAlert > 0.35f) {
                m_lastAlert = m_clock;
                play(voice.alert, 0.5f, e.position, pitch);
            } else if (e.state == hd::EnemyState::Stagger) {
                play(voice.hurt, 0.45f, e.position, pitch);
            }
            v.heard = e.state;
        }
        // Now and then, while it hasn't noticed the hero, a breath or a murmur if the hero is near enough
        const bool unaware = e.state == hd::EnemyState::Idle || e.state == hd::EnemyState::Wander;
        v.voiceTimer -= dt;
        if (v.voiceTimer <= 0.0f) {
            v.voiceTimer = 6.0f + float((m_sfxRandom >> 8) % 700) / 100.0f; // 6..13 s
            m_sfxRandom = m_sfxRandom * 1664525u + 1013904223u;
            if (unaware && distance < 14.0f) play(voice.idle, 0.2f, e.position, pitch);
        }
    }

    // A creature's foot lands (same touchdowns as the hero's clips): heavy ones thud and carry, small ones
    // tap and are heard only close by
    void HollowDescentApp::creatureFootfall(const hd::Enemy& e, float phaseBefore, float phaseAfter,
                                            bool walking) {
        if (!m_game) return;
        const float scale = m_game->rules.stats(e.kind).scale;
        const int weight = footfallWeight(e.kind, scale);
        if (weight == 0) return;
        const float distance = glm::length(e.position - m_game->player().position());
        if (distance > (weight == 2 ? 22.0f : 11.0f)) return;
        const std::array<float, 2> feet =
            walking ? std::array<float, 2>{0.47f, 0.97f} : std::array<float, 2>{0.0f, 0.5f};
        const float lo = std::min(phaseBefore, phaseAfter), hi = std::max(phaseBefore, phaseAfter);
        for (const float f : feet)
            if (f + std::floor(hi - f) > lo) {
                if (weight == 2)
                    play(m_sndCrtStepHeavy, 0.25f * scale, e.position, voicePitch(scale));
                else
                    play(m_sndCrtStepLight, 0.12f, e.position);
            }
    }

} // namespace hd::app
