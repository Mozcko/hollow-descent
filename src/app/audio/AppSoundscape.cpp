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

} // namespace hd::app
