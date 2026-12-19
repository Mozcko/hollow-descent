// What the game's events look and sound like: messages, banners, sounds, effects
#include "app/core/App.h"

namespace hd::app {

    // A short line of text in the middle of the screen
    void HollowDescentApp::showMessage(const std::string& text, float seconds) {
        m_message = text;
        m_messageTimer = seconds;
    }

    void HollowDescentApp::showBanner(const std::string& title, const std::string& subtitle,
                                      const std::string& epitaph) {
        m_bannerTitle = title;
        m_bannerSubtitle = subtitle;
        m_bannerEpitaph = epitaph;
        m_bannerTimer = epitaph.empty() ? 3.0f : 5.0f;
    }

    // The rules report what happened (hits, deaths, chests, floors...) as Events; here each one becomes its
    // sound, particles, screen shake, message or menu. The rules never touch any of these
    void HollowDescentApp::onEvent(const hd::Event& e) {
        const glm::vec3 chest = e.position + glm::vec3(0.0f, 1.2f, 0.0f);
        switch (e.kind) {
        case EventKind::Attack: play(m_sndSwing, 0.35f); break;
        case EventKind::Rolled:
            play(m_sndRoll, 0.3f);
            m_dust.burst(10, e.position + glm::vec3(0.0f, 0.2f, 0.0f));
            break;
        case EventKind::EnemyHit:
        case EventKind::EnemyStaggered:
            m_sparks.burst(e.kind == EventKind::EnemyStaggered ? 36 : 22, e.position);
            m_shake = std::max(m_shake, 0.25f);
            play(m_sndHit, 0.5f);
            break;
        case EventKind::Critical:
            m_sparks.burst(80, e.position);
            m_glint.burst(20, e.position);
            m_shake = std::max(m_shake, 0.55f);
            play(m_sndCrit, 0.7f);
            showMessage(e.value == 1 ? "RIPOSTE" : "BACKSTAB", 1.0f);
            break;
        case EventKind::Parried:
            slowMotion(0.3f, 0.35f);
            m_glint.burst(30, e.position);
            m_sparks.burst(40, e.position);
            m_shake = std::max(m_shake, 0.4f);
            play(m_sndParry, 0.8f);
            break;
        case EventKind::Blocked:
            m_sparks.burst(14, chest + glm::vec3(0.0f, 0.2f, 0.0f));
            play(m_sndBlock, 0.5f);
            m_shake = std::max(m_shake, 0.2f);
            break;
        case EventKind::GuardBroken:
            showMessage("Guard broken", 1.5f);
            m_shake = 0.6f;
            play(m_sndPlayerHit, 0.5f);
            break;
        case EventKind::PlayerHit:
        case EventKind::BoltHit:
        case EventKind::SpikeHit:
            if (e.kind == EventKind::BoltHit && e.value == 1) {
                m_sparks.burst(16, e.position);
                play(m_sndHit, 0.4f);
                break;
            }
            m_sparks.burst(16, chest);
            m_shake = 0.6f;
            play(m_sndPlayerHit, 0.45f);
            break;
        case EventKind::SecondWind:
            showMessage("SECOND WIND", 2.0f);
            m_restFlash = 1.0f;
            play(m_sndRest, 0.6f);
            break;
        case EventKind::EnemyKilled: play(m_sndSouls, 0.45f); break;
        case EventKind::EnemyCast: play(m_sndCast, e.value == 1 ? 0.25f : 0.35f); break;
        case EventKind::BoltFizzled: m_sparks.burst(10, e.position); break;
        case EventKind::EnemySlam:
        case EventKind::Shockwave:
        case EventKind::Nova:
        case EventKind::Explosion:
            m_ring.burst(e.kind == EventKind::Nova ? 120 : 80, e.position + glm::vec3(0.0f, 0.3f, 0.0f));
            m_dust.burst(20, e.position);
            m_shake = std::max(m_shake, e.kind == EventKind::Shockwave ? 0.3f : 0.6f);
            play(m_sndBoom, 0.5f);
            break;
        case EventKind::EnemyDash: m_dust.burst(16, e.position + glm::vec3(0, 0.2f, 0)); break;
        case EventKind::EnemySummoned:
            m_ring.burst(40, e.position);
            play(m_sndCast, 0.5f);
            break;
        case EventKind::BossAwake: {
            const auto kind = EnemyKind(e.value);
            showBanner(std::string(m_game->rules.stats(kind).name), "");
            break;
        }
        case EventKind::BossPhase:
            showMessage(std::string(m_game->rules.stats(EnemyKind(e.value)).name) + " rages", 2.5f);
            break;
        case EventKind::GatesClosed:
        case EventKind::GatesOpened:
            play(m_sndGate, 0.6f);
            m_shake = std::max(m_shake, 0.35f);
            break;
        case EventKind::BossDefeated: {
            slowMotion(0.2f, 1.4f);
            m_restFlash = 1.0f;
            showBanner(e.value >= hd::kFinalDepth ? "THE HOLLOW HEART IS STILL" : "BOSS FELLED",
                       e.value >= hd::kFinalDepth ? "" : "The way down is open");
            const std::uint32_t unlocked = m_progress.onBossDefeated(e.value);
            for (int c = 0; c < hd::kClassCount; ++c)
                if (unlocked & (1u << unsigned(c)))
                    showMessage("New class unlocked: " + std::string(hd::classDef(hd::PlayerClass(c)).name),
                                5.0f);
            saveProgress();
            break;
        }
        case EventKind::PropBroken:
            if (std::size_t(e.value) < m_props.size()) {
                for (const mge::Entity p : m_props[std::size_t(e.value)])
                    if (m_registry.valid(p)) m_registry.destroy(p);
                m_props[std::size_t(e.value)].clear();
            }
            m_dust.burst(18, e.position + glm::vec3(0.0f, 0.6f, 0.0f));
            m_sparks.burst(12, e.position + glm::vec3(0.0f, 0.8f, 0.0f));
            play(m_sndBlock, 0.4f);
            break;
        case EventKind::PickedUp: play(e.value > 0 ? m_sndSouls : m_sndDrink, 0.5f); break;
        case EventKind::Rested:
            play(m_sndRest, 0.5f);
            m_restFlash = 1.0f;
            m_screen = Screen::Bonfire;
            m_platform->setCursorLocked(false);
            if (m_demo) m_screen = Screen::Game;
            break;
        case EventKind::FlaskUsed: play(m_sndDrink, 0.5f); break;
        case EventKind::ConsumableTaken: {
            const auto c = hd::Consumable(e.value);
            showMessage(std::string(hd::consumableInfo(c).name) + " (" +
                            std::to_string(m_game->player().consumables(c)) + ")  [C] to use",
                        1.8f);
            play(m_sndRest, 0.3f);
            break;
        }
        case EventKind::ConsumableUsed:
            if (hd::consumableInfo(hd::Consumable(e.value)).thrown)
                play(m_sndSwing, 0.4f);
            else
                play(m_sndDrink, 0.5f);
            break;
        case EventKind::NoConsumable: showMessage("No consumable at hand", 1.2f); break;
        case EventKind::FlaskEmpty:
            showMessage(m_game->player().maxFlasks() == 0 ? "The Pact forbids flasks" : "No flasks left",
                        1.5f);
            break;
        case EventKind::ChestOpened: play(m_sndChest, 0.6f); break;
        case EventKind::RelicChosen: {
            const auto relic = hd::Relic(e.value);
            showMessage(relic == hd::Relic::Count ? "A pile of souls"
                                                  : std::string(hd::relicInfo(relic).name) + ": " +
                                                        std::string(hd::relicInfo(relic).description));
            play(m_sndRest, 0.4f);
            break;
        }
        case EventKind::WeaponTaken:
        case EventKind::WeaponSwapped: {
            const auto w = hd::WeaponId(e.value);
            const bool inHand = m_game->player().weapon() == w || m_game->player().otherWeapon() == w;
            showMessage(std::string(hd::weaponDef(w).name) + (inHand ? "" : "  -  to the bag [I]"), 1.8f);
            play(m_sndClick, 0.5f);
            break;
        }
        case EventKind::ArmorTaken:
            showMessage(std::string(hd::armorDef(hd::ArmorId(e.value)).name) + "  -  to the bag [I]", 2.0f);
            play(m_sndClick, 0.5f);
            break;
        case EventKind::GearChanged: play(m_sndClick, 0.4f); break;
        case EventKind::PoiseHeld: m_sparks.burst(6, e.position + glm::vec3(0.0f, 1.3f, 0.0f)); break;
        case EventKind::NeedBoss: showMessage("Sealed while the boss lives", 2.0f); break;
        case EventKind::ShopOpened:
            play(m_sndClick, 0.5f);
            openShop(hd::Shop(e.value));
            if (!m_demo) {
                m_screen = Screen::Shop;
                m_platform->setCursorLocked(false);
            }
            break;
        case EventKind::Bought:
            play(m_sndRest, 0.4f);
            if (m_shop == hd::Shop::Merchant) {
                m_shopLine = std::string(hd::lore::kPeddlerThanks);
                m_merchantNod = 1.0f;
            }
            break;
        case EventKind::ForgeOpened:
            play(m_sndClick, 0.5f);
            if (!m_demo) {
                m_screen = Screen::Forge;
                m_platform->setCursorLocked(false);
            }
            break;
        case EventKind::WeaponUpgraded:
            play(m_sndBoom, 0.4f);
            m_sparks.burst(40, e.position + glm::vec3(0.0f, 1.0f, 0.0f)); // The anvil, or the hero (a chest)
            showMessage(std::string(m_game->player().weaponDef().name) + " +" + std::to_string(e.value),
                        1.5f);
            break;
        case EventKind::ItemTaken: {
            static const char* texts[] = {"Map: the floor is revealed",
                                          "Compass: special rooms and chests revealed",
                                          "Lantern: a brighter light, and traps on the map"};
            showMessage(texts[std::clamp(e.value, 0, 2)], 3.0f);
            play(m_sndChest, 0.5f);
            break;
        }
        case EventKind::PlayerDied:
            slowMotion(0.25f, 1.2f);
            m_camera.clearLockOn();
            m_lockedEnemy = -1;
            m_progress.totalKills += m_game->kills();
            saveProgress();
            break;
        case EventKind::Victory:
            ++m_progress.victories;
            m_progress.totalKills += m_game->kills();
            saveProgress();
            break;
        default: break;
        }
    }

    // Plays a sound once
    void HollowDescentApp::play(mge::SampleId id, float gain) {
        if (m_audio) m_audio->play(id, gain);
    }

    // Plays one of several takes at random, so repeated sounds don't sound identical
    void HollowDescentApp::play(const std::vector<mge::SampleId>& takes, float gain) {
        if (takes.empty()) return;
        std::size_t pick = std::size_t(m_clock * 977.0f) % takes.size();
        if (takes.size() > 1 && takes[pick] == m_lastTake) pick = (pick + 1) % takes.size();
        m_lastTake = takes[pick];
        play(takes[pick], gain);
    }

    auto HollowDescentApp::loadTakes(const std::string& name, const mge::SfxParams& fallback)
        -> std::vector<mge::SampleId> {
        std::vector<mge::SampleId> takes;
        for (int n = 1;; ++n) {
            const std::filesystem::path file =
                mge::assetPath("game/sfx/sfx_" + name + "_" + std::to_string(n) + ".wav");
            std::error_code error;
            if (!std::filesystem::is_regular_file(file, error)) break;
            if (const mge::SampleId id = m_audio->loadWav(file); id != mge::kInvalidSample)
                takes.push_back(id);
        }
        if (takes.empty()) takes.push_back(m_audio->addSfx(fallback));
        return takes;
    }

} // namespace hd::app
