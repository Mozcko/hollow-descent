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
        case EventKind::Attack: play(e.value == 1 ? m_sndSwingHeavy : m_sndSwing, 0.4f); break;
        case EventKind::Rolled:
            play(m_sndRoll, 0.4f);
            m_dust.burst(10, e.position + glm::vec3(0.0f, 0.2f, 0.0f));
            break;
        case EventKind::EnemyHit: blowLands(e); break;
        case EventKind::EnemyStaggered:
            m_sparks.burst(e.value == 1 ? 60 : 24, chest);
            if (e.value == 1) { // Its poise broke: no words, it has to be felt
                m_ring.burst(40, e.position + glm::vec3(0.0f, 0.3f, 0.0f));
                m_dust.burst(12, e.position + glm::vec3(0.0f, 0.2f, 0.0f));
                m_shake = std::max(m_shake, 0.4f);
                m_punch = std::max(m_punch, 0.6f);
                play(m_sndGuardBreak, 0.6f, e.position, 0.8f);
            }
            break;
        case EventKind::Afflicted: {
            const auto status = hd::Status(e.value);
            if (status == hd::Status::Burning) m_embers.burst(10, chest);
            if (status == hd::Status::Frost) {
                m_wisps.burst(14, chest);
                play(m_sndShatter, 0.2f, e.position, 1.3f);
            }
            if (status == hd::Status::Bleed) m_blood.burst(10, chest);
            break;
        }
        case EventKind::BloodBurst:
            m_blood.burst(90, chest);
            m_shake = std::max(m_shake, 0.4f);
            play(m_sndBloodBurst, 0.7f, e.position);
            break;
        case EventKind::Reacted: {
            const bool blast = hd::Reaction(e.value) == hd::Reaction::Blast;
            switch (hd::Reaction(e.value)) {
            case hd::Reaction::Blast:
            case hd::Reaction::Steam:
                (blast ? m_embers : m_wisps).burst(blast ? 60 : 90, chest);
                m_ring.burst(blast ? 90 : 20, e.position + glm::vec3(0.0f, 0.4f, 0.0f));
                if (!blast) m_dust.burst(14, chest);
                m_shake = std::max(m_shake, blast ? 0.6f : 0.35f);
                play(blast ? m_sndBoom : m_sndSteam, 0.6f, e.position, blast ? 1.15f : 1.0f);
                break;
            case hd::Reaction::Shatter:
                m_wisps.burst(60, chest);
                m_glint.burst(12, chest);
                m_shake = std::max(m_shake, 0.45f);
                play(m_sndShatter, 0.7f, e.position);
                break;
            case hd::Reaction::BloodBurst:
                m_blood.burst(110, chest);
                m_shake = std::max(m_shake, 0.5f);
                play(m_sndBloodBurst, 0.8f, e.position);
                break;
            }
            break;
        }
        case EventKind::RelicsFused: {
            const auto made = hd::Relic(e.value);
            for (std::size_t i = 0; i < hd::kFusions.size(); ++i)
                if (hd::kFusions[i].result == made && !m_progress.knowsFusion(int(i))) {
                    m_progress.fusionMask |= 1u << unsigned(i);
                    saveProgress();
                }
            showBanner(std::string(hd::relicInfo(made).name), "Two relics become a third",
                       std::string(hd::relicInfo(made).description));
            m_glint.burst(30, chest);
            m_ring.burst(60, chest);
            play(m_sndForge, 0.5f);
            break;
        }
        case EventKind::Charged:
            m_glint.burst(14, chest);
            play(m_sndCharged, 0.5f);
            break;
        case EventKind::Critical:
            m_sparks.burst(80, e.position);
            m_glint.burst(20, e.position);
            m_shake = std::max(m_shake, 0.55f);
            play(m_sndCrit, 0.7f, e.position);
            // No words: the view closes in, time drags and it bleeds. A riposte rings, a backstab is a dull
            // thud
            slowMotion(0.3f, 0.28f);
            m_punch = 1.0f;
            if (e.value == 1)
                m_ring.burst(30, e.position);
            else
                play(m_sndBloodBurst, 0.45f, e.position, 0.85f);
            break;
        case EventKind::Parried:
            slowMotion(0.3f, 0.35f);
            m_glint.burst(45, e.position);
            m_sparks.burst(70, e.position);
            m_ring.burst(36, e.position);
            m_shake = std::max(m_shake, 0.6f);
            m_punch = 1.0f;
            play(m_sndParry, 1.0f);
            play(m_sndBoom, 0.3f, e.position, 1.6f); // The weight under the ring of the steel
            break;
        case EventKind::Blocked:
            m_sparks.burst(14, chest + glm::vec3(0.0f, 0.2f, 0.0f));
            play(m_sndBlock, 0.55f);
            m_shake = std::max(m_shake, 0.2f);
            break;
        case EventKind::GuardBroken:
            m_sparks.burst(60, chest + glm::vec3(0.0f, 0.2f, 0.0f));
            m_dust.burst(12, e.position + glm::vec3(0.0f, 0.2f, 0.0f));
            slowMotion(0.4f, 0.25f);
            m_punch = std::max(m_punch, 0.7f);
            m_shake = 0.6f;
            play(m_sndGuardBreak, 0.6f);
            break;
        case EventKind::PlayerHit:
        case EventKind::BoltHit:
        case EventKind::SpikeHit:
            if (e.kind == EventKind::BoltHit && e.value == 1) {
                m_sparks.burst(16, e.position);
                play(m_sndHit, 0.4f, e.position); // A bolt shot down
                break;
            }
            m_sparks.burst(16, chest);
            m_shake = 0.6f;
            play(m_sndPlayerHit, 0.55f);
            break;
        case EventKind::SecondWind:
            showMessage("SECOND WIND", 2.0f);
            m_restFlash = 1.0f;
            play(m_sndSecondWind, 0.7f);
            break;
        case EventKind::EnemyKilled: {
            play(m_sndKill, 0.5f, e.position);
            // It comes apart into what it was made of
            if (e.subject >= 0 && std::size_t(e.subject) < m_game->enemies().size()) {
                const Hide hide = hideOf(m_game->enemies()[std::size_t(e.subject)].kind);
                (hide == Hide::Flesh   ? m_blood
                 : hide == Hide::Shell ? m_chips
                 : hide == Hide::Metal ? m_sparks
                                       : m_wisps)
                    .burst(50, chest);
            }
            // The last of a fight falls slowly
            bool alone = true;
            for (const hd::Enemy& other : m_game->enemies())
                if (other.alive() && other.aggressive() && glm::distance(other.position, e.position) < 16.0f)
                    alone = false;
            if (alone) slowMotion(0.35f, 0.3f);
            break;
        }
        case EventKind::EnemyCast: play(m_sndCast, e.value == 1 ? 0.3f : 0.4f, e.position); break;
        case EventKind::BoltFizzled: m_sparks.burst(10, e.position); break;
        case EventKind::EnemySlam:
            if (e.value < 20) { // A leap coming down: dust, not a quake
                m_dust.burst(12, e.position + glm::vec3(0.0f, 0.15f, 0.0f));
                m_shake = std::max(m_shake, 0.15f);
                play(m_sndBoom, 0.22f, e.position, 1.4f);
                break;
            }
            [[fallthrough]];
        case EventKind::Shockwave:
        case EventKind::Nova:
        case EventKind::Explosion:
            m_ring.burst(e.kind == EventKind::Nova ? 120 : 80, e.position + glm::vec3(0.0f, 0.3f, 0.0f));
            m_dust.burst(20, e.position);
            m_shake = std::max(m_shake, e.kind == EventKind::Shockwave ? 0.3f : 0.6f);
            play(m_sndBoom, e.kind == EventKind::Shockwave ? 0.4f : 0.6f, e.position);
            break;
        case EventKind::EnemyLeapt:
            m_dust.burst(16, e.position + glm::vec3(0, 0.2f, 0));
            play(m_sndRoll, 0.5f, e.position, 0.8f);
            break;
        case EventKind::EnemyBlinked:
            m_wisps.burst(40, chest);
            play(m_sndCast, 0.5f, e.position, 0.7f);
            break;
        case EventKind::SkillStruck: {
            // Skills are felt whether they hit or not: a push of the camera, and a ring for the wide ones
            const hd::Player& p = m_game->player();
            m_shake = std::max(m_shake, 0.2f);
            play(m_sndCharged, 0.35f);
            if (p.skill().stuns || (p.weaponDef().grip == hd::Grip::Magic && p.skill().cone >= 360.0f)) {
                const float reach = float(e.value) * 0.1f;
                for (int k = 0; k < 170; ++k) { // Embers on the ground, out to where it reached
                    const float angle = float(k) * 2.39996f;
                    const glm::vec3 out(std::sin(angle), 0.05f, std::cos(angle));
                    m_warn.burst(1, e.position + out * reach * std::sqrt(float(k + 10) / 180.0f));
                    if (k % 6 == 0) m_dust.burst(1, e.position + out * reach * 0.8f);
                }
                play(m_sndBoom, 0.45f, e.position);
                m_shake = std::max(m_shake, 0.45f);
            }
            break;
        }
        case EventKind::EnemyDash: m_dust.burst(16, e.position + glm::vec3(0, 0.2f, 0)); break;
        case EventKind::EnemySummoned:
            m_ring.burst(40, e.position);
            play(m_sndCast, 0.5f, e.position);
            break;
        case EventKind::BossAwake: {
            const auto kind = EnemyKind(e.value);
            showBanner(std::string(m_game->rules.stats(kind).name), "");
            m_bossSpeech.start(std::string(hd::lore::custodianLine(kind, m_game->depth())),
                               VoiceProfile::Custodian);
            m_bossLineTimer = 5.5f;
            break;
        }
        case EventKind::BossPhase:
            showMessage(std::string(m_game->rules.stats(EnemyKind(e.value)).name) + " rages", 2.5f);
            break;
        case EventKind::GatesClosed:
        case EventKind::GatesOpened:
            play(m_sndGate, 0.6f, e.position);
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
            play(m_sndPropBreak, 0.5f, e.position);
            break;
        case EventKind::PickedUp: play(e.value > 0 ? m_sndSouls : m_sndPickup, 0.45f); break;
        case EventKind::Rested:
            play(m_sndRest, 0.55f);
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
            play(m_sndPickup, 0.45f);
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
        case EventKind::ChallengeWave:
            if (e.value == 0) {
                showMessage("The gates shut. Something answers", 2.5f);
            } else {
                showMessage("Wave " + std::to_string(e.value) + " of " +
                                std::to_string(m_game->rules.risk.challengeWaves),
                            2.0f);
                m_shake = std::max(m_shake, 0.2f);
            }
            break;
        case EventKind::ChallengeWon:
            showMessage("The challenge is met", 2.5f);
            play(m_sndRest, 0.5f);
            break;
        case EventKind::Cursed: {
            const hd::RiskInfo info = hd::curseInfo(hd::Curse(e.value));
            showMessage("Cursed: " + std::string(info.name) + ". " + std::string(info.description), 5.0f);
            m_wisps.burst(60, chest);
            play(m_sndSecondWind, 0.5f, e.position, 0.6f);
            break;
        }
        case EventKind::PactSworn: {
            const hd::RiskInfo info = hd::pactInfo(hd::Pact(e.value));
            showMessage(std::string(info.name) + ": " + std::string(info.description), 5.0f);
            m_blood.burst(50, chest);
            play(m_sndBloodBurst, 0.5f);
            break;
        }
        case EventKind::ChestOpened: play(m_sndChest, 0.6f); break;
        case EventKind::RelicChosen: {
            const auto relic = hd::Relic(e.value);
            showMessage(relic == hd::Relic::Count ? "A pile of souls"
                                                  : std::string(hd::relicInfo(relic).name) + ": " +
                                                        std::string(hd::relicInfo(relic).description));
            play(m_sndRelic, 0.6f);
            break;
        }
        case EventKind::WeaponTaken:
        case EventKind::WeaponSwapped: {
            const auto w = hd::WeaponId(e.value);
            const bool inHand = m_game->player().weapon() == w || m_game->player().otherWeapon() == w;
            showMessage(std::string(hd::weaponDef(w).name) + (inHand ? "" : "  -  to the bag [I]"), 1.8f);
            play(m_sndEquip, 0.5f);
            break;
        }
        case EventKind::ArmorTaken:
            showMessage(std::string(hd::armorDef(hd::ArmorId(e.value)).name) + "  -  to the bag [I]", 2.0f);
            play(m_sndEquip, 0.5f);
            break;
        case EventKind::GearChanged: play(m_sndEquip, 0.4f); break;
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
            play(m_sndBuy, 0.5f);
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
            play(m_sndForge, 0.6f);
            m_sparks.burst(40, e.position + glm::vec3(0.0f, 1.0f, 0.0f)); // The anvil, or the hero (a chest)
            showMessage(std::string(m_game->player().weaponDef().name) + " +" + std::to_string(e.value),
                        1.5f);
            break;
        case EventKind::ItemTaken: {
            static const char* texts[] = {"Map: the floor is revealed",
                                          "Compass: special rooms and chests revealed",
                                          "Lantern: a brighter light, and traps on the map",
                                          "Wayfinder Bell: shrines, tablets and boss room revealed",
                                          "Pact Signet: 20% off all shops for this run"};
            showMessage(texts[std::clamp(e.value, 0, 4)], 3.0f);
            play(m_sndChest, 0.5f);
            break;
        }
        case EventKind::NpcTalked: {
            const auto npc = hd::lore::NpcKind(e.value);
            const hd::Race race = m_game->player().race();
            if (npc == hd::lore::NpcKind::Lyra)
                startDialogue(hd::lore::lyraDialogue(m_game->depth(), race), VoiceProfile::Lyra,
                              Screen::Game);
            else if (npc == hd::lore::NpcKind::Krag)
                startDialogue(hd::lore::kragDialogue(m_game->depth(), race), VoiceProfile::Krag,
                              Screen::Game);
            else if (npc == hd::lore::NpcKind::Peddler)
                startDialogue(hd::lore::peddlerDialogue(m_game->depth(), race), VoiceProfile::Peddler,
                              Screen::Shop);
            break;
        }
        case EventKind::TabletRead: {
            const int id = std::clamp(e.value, 0, hd::lore::kCodexCount - 1);
            const hd::lore::CodexEntry& entry = hd::lore::kCodex[std::size_t(id)];
            hd::lore::Dialogue d;
            d.codexUnlock = id;
            d.pages.push_back({entry.title, entry.text});
            startDialogue(std::move(d), VoiceProfile::Tablet, Screen::Game);
            break;
        }
        case EventKind::RoomEventUsed: {
            const auto kind = hd::RoomEvent(e.value);
            const auto outcome = hd::EventOutcome(e.subject);
            const glm::vec3 at = e.position + glm::vec3(0.0f, 0.9f, 0.0f);
            // A curse says its own name; the rest is told here
            if (outcome != hd::EventOutcome::Cursed)
                showMessage(std::string(hd::roomEventSays(kind, outcome)), 3.5f);
            if (outcome == hd::EventOutcome::Refused) {
                play(m_sndClick, 0.4f);
                break;
            }
            if (outcome == hd::EventOutcome::Ambush) m_shake = std::max(m_shake, 0.3f);
            switch (kind) {
            case hd::RoomEvent::Spring:
                m_wisps.burst(50, at);
                play(m_sndDrink, 0.6f, e.position);
                break;
            case hd::RoomEvent::BloodBasin:
                m_blood.burst(60, at);
                play(m_sndSouls, 0.6f, e.position);
                break;
            case hd::RoomEvent::CrackedAnvil:
                m_sparks.burst(60, at);
                play(m_sndForge, 0.7f, e.position);
                break;
            case hd::RoomEvent::Nest:
                m_embers.burst(90, at);
                play(m_sndBoom, 0.5f, e.position);
                break;
            case hd::RoomEvent::CagedEcho:
                m_wisps.burst(90, at);
                play(m_sndSecondWind, 0.6f, e.position, 1.3f);
                break;
            default:
                m_chips.burst(24, at);
                play(m_sndPickup, 0.6f, e.position);
                break;
            }
            break;
        }
        case EventKind::ChampionSlain:
            showMessage(std::string(hd::championName(e.value)) + " falls", 3.5f);
            slowMotion(0.35f, 0.7f);
            break;
        case EventKind::LessonRead: {
            const hd::LessonInfo info = hd::lessonInfo(hd::Lesson(e.value));
            m_lessonText = withKeys(info.text); // The page only points to it
            hd::lore::Dialogue d;
            d.codexUnlock = -1;
            d.pages.push_back({info.title, m_lessonText});
            startDialogue(std::move(d), VoiceProfile::Tablet, Screen::Game);
            break;
        }
        case EventKind::LessonLearned:
            showMessage("Learnt: " + std::string(hd::lessonInfo(hd::Lesson(e.value)).title) + ". " +
                            std::to_string(hd::kLessonSouls) + " souls",
                        3.5f);
            play(m_sndRelic, 0.5f);
            break;
        case EventKind::PlayerDied:
            slowMotion(0.25f, 1.2f);
            m_camera.clearLockOn();
            m_lockedEnemy = -1;
            m_progress.totalKills += m_game->kills();
            saveProgress();
            break;
        case EventKind::Victory:
            if (m_progress.onVictory(m_game->descent()))
                showMessage("A harder descent opens: " +
                                std::string(hd::descentInfo(m_progress.descentUnlocked).name),
                            6.0f);
            m_progress.totalKills += m_game->kills();
            saveProgress();
            break;
        default: break;
        }
    }

    void HollowDescentApp::blowLands(const hd::Event& e) {
        const auto& enemies = m_game->enemies();
        const bool known = e.subject >= 0 && std::size_t(e.subject) < enemies.size();
        const Hide hide = known ? hideOf(enemies[std::size_t(e.subject)].kind) : Hide::Flesh;
        const float weight = std::clamp(e.weight, 0.5f, 2.2f);
        const int count = int(14.0f * weight);
        const float pitch = 1.18f - 0.18f * weight; // Heavier blows sound lower
        const float gain = 0.42f + 0.14f * weight;
        switch (hide) {
        case Hide::Flesh:
            m_blood.burst(count * 2, e.position);
            m_sparks.burst(count / 2, e.position);
            play(m_sndHit, gain, e.position, pitch);
            break;
        case Hide::Shell:
            m_chips.burst(count * 2, e.position);
            m_sparks.burst(count, e.position);
            play(m_sndHitShell, gain, e.position, pitch);
            break;
        case Hide::Metal:
            m_sparks.burst(count * 2, e.position);
            m_glint.burst(3, e.position);
            play(m_sndHitMetal, gain, e.position, pitch);
            break;
        case Hide::Spirit:
            m_wisps.burst(count * 2, e.position);
            play(m_sndHitSpirit, gain, e.position, pitch);
            break;
        }
        // The view goes with the blow; the shake is for the heavy ones
        m_kick = e.direction * (0.045f * weight);
        m_shake = std::max(m_shake, 0.12f + 0.2f * weight);
        if (m_settings.damageNumbers && e.value > 0)
            m_damageNumbers.push_back({e.position + glm::vec3(0.0f, 0.5f, 0.0f), e.value, weight, 0.0f});
    }

    // Plays one of a sound's takes at random (never the last one again), its pitch varied by up to +-4 %
    // (+-1.5 % for the interface) and its level by +-1 dB, so a sound heard many times never repeats exactly
    void HollowDescentApp::play(const Sound& sound, float gain) {
        playVoice(sound, gain, 0.0f);
    }

    void HollowDescentApp::playVoice(const Sound& sound, float gain, float pan, float lowpassHz,
                                     float pitch) {
        if (!m_audio || sound.takes.empty()) return;
        auto random = [this] { // xorshift32, 0..1
            m_sfxRandom ^= m_sfxRandom << 13;
            m_sfxRandom ^= m_sfxRandom >> 17;
            m_sfxRandom ^= m_sfxRandom << 5;
            return float(m_sfxRandom & 0xFFFFFFu) / float(0xFFFFFF);
        };
        std::size_t pick = std::size_t(random() * float(sound.takes.size())) % sound.takes.size();
        if (sound.takes.size() > 1 && sound.takes[pick] == m_lastTake) pick = (pick + 1) % sound.takes.size();
        m_lastTake = sound.takes[pick];
        const float spread = sound.bus == mge::AudioBus::Ui ? 0.015f : 0.04f;
        mge::SampleVoiceDesc voice;
        voice.gain = gain * (0.89f + 0.22f * random());
        voice.pitch = pitch * (1.0f + spread * (2.0f * random() - 1.0f));
        voice.bus = sound.bus;
        voice.pan = pan;
        voice.lowpassHz = lowpassHz;
        m_audio->mixer().playSampleVoice(m_lastTake, voice);
    }

    // Stone halls: a reverb on the effects bus, the room a little larger and darker in each stratum down. The
    // sounds are written dry (sfx_kit.py) so that they all share this one room
    void HollowDescentApp::setRoomReverb(int act) {
        if (!m_audio || act == m_reverbAct) return;
        m_reverbAct = act;
        mge::BusEffect room;
        room.type = mge::BusEffectType::Reverb;
        room.reverb.roomSize = 0.55f + 0.08f * float(act);
        room.reverb.damping = 0.45f + 0.05f * float(act);
        room.reverb.wet = 0.22f + 0.02f * float(act);
        room.reverb.dry = 1.0f;
        room.reverb.width = 0.8f;
        m_audio->mixer().setBusEffect(mge::AudioBus::Effects, room);
    }

    // A sound heard from a place: panned toward its side of the camera (never fully, it would sound like
    // headphones), full level within 6 m, down to a third by 30 m
    void HollowDescentApp::play(const Sound& sound, float gain, const glm::vec3& where, float pitch) {
        if (!m_audio || sound.takes.empty()) return;
        const glm::vec3 offset = where - m_listener;
        const float distance = glm::length(offset);
        const float side = distance > 0.1f ? glm::dot(offset / distance, m_listenerRight) : 0.0f;
        const float fall = std::clamp(1.0f - (distance - 6.0f) / 36.0f, 0.33f, 1.0f);
        playVoice(sound, gain * fall, 0.6f * std::clamp(side, -1.0f, 1.0f), 0.0f, pitch);
    }

    auto HollowDescentApp::loadTakes(const std::string& name, const mge::SfxParams& fallback,
                                     mge::AudioBus bus) -> Sound {
        Sound sound;
        sound.bus = bus;
        std::vector<mge::SampleId>& takes = sound.takes;
        for (int n = 1;; ++n) {
            const std::filesystem::path file =
                mge::assetPath("game/sfx/sfx_" + name + "_" + std::to_string(n) + ".wav");
            std::error_code error;
            if (!std::filesystem::is_regular_file(file, error)) break;
            if (const mge::SampleId id = m_audio->loadWav(file); id != mge::kInvalidSample)
                takes.push_back(id);
        }
        if (takes.empty()) takes.push_back(m_audio->addSfx(fallback));
        return sound;
    }

} // namespace hd::app
