// The HUD: bars, minimap, messages, boss bar, the performance overlay
#include "app/core/App.h"

namespace hd::app {

    // A bar with a "ghost": the lost part lingers in a pale colour before it drains (shows how much a hit
    // took)
    void HollowDescentApp::ghostBar(float fraction, float ghost, const std::string& overlay,
                                    const glm::vec4& colour) {
        m_ui.progressBar(ghost, {}, kGhostColour);
        const mge::ui::Rect r = m_ui.lastRect();
        m_ui.drawRect({r.pos, {r.size.x * std::clamp(fraction, 0.0f, 1.0f), r.size.y}}, colour);
        if (overlay.empty()) return;
        const glm::vec2 size{mge::ui::lineWidth(m_ui.font(), overlay, m_ui.textScale()), m_ui.lineHeight()};
        m_ui.drawText(glm::round(r.center() - size * 0.5f), overlay, glm::vec4(1.0f));
    }

    // The same, as a small bar over a creature's head
    void HollowDescentApp::ghostHealthBar(const glm::vec2& centre, float fraction, float ghost,
                                          const glm::vec2& size, const glm::vec4& colour) {
        m_ui.healthBar(centre, ghost, size, kGhostColour);
        m_ui.healthBar(centre, fraction, size, colour);
    }

    // All the 2D on top of the scene: the HUD while playing, or the menu of the current screen, banners,
    // the prologue, fades and the performance overlay
    void HollowDescentApp::drawUi(mge::CommandBuffer& cmd, SDL_GPUTexture* target, std::uint32_t width,
                                  std::uint32_t height, const glm::mat4& viewProj, bool titleOnly) {
        const glm::vec2 screen{float(width), float(height)};
        // The UI follows the window: 1 at 1280 x 720, times the player's "UI size"
        m_uiScreen = screen;
        m_uiScale = std::clamp(std::min(screen.x / 1280.0f, screen.y / 720.0f), 0.5f, 3.0f) *
                    kUiSizes[std::size_t(m_settings.uiSize)].scale;
        m_ui.setScale(m_uiScale);
        const bool menu = m_screen != Screen::Game;
        m_ui.begin(screen, menu ? mge::ui::uiInputFrom(m_platform->input()) : mge::ui::UiInput{});
        const bool inRun = m_game && !titleOnly && m_screen != Screen::ClassSelect &&
                           m_screen != Screen::Inventory && m_screen != Screen::Prologue &&
                           m_screen != Screen::Codex;
        if (inRun) hud(viewProj, screen);
        switch (m_screen) {
        case Screen::Title: titleMenu(); break;
        case Screen::ClassSelect: classMenu(); break;
        case Screen::Pause: pauseMenu(); break;
        case Screen::Settings: settingsMenu(); break;
        case Screen::Bonfire: bonfireMenu(); break;
        case Screen::Relic: relicMenu(); break;
        case Screen::Forge: forgeMenu(); break;
        case Screen::Shop: shopMenu(); break;
        case Screen::Inventory:
            if (!std::getenv("HD_POSE")) inventoryMenu(); // Debug poses show the hero alone
            break;
        case Screen::Dialogue: dialogueMenu(); break;
        case Screen::Codex: codexMenu(); break;
        case Screen::Dead: deathMenu(); break;
        case Screen::Victory: victoryMenu(); break;
        case Screen::Prologue: prologueMenu(); break;
        case Screen::Game: break;
        }
        if (m_settings.performance > 0) perfOverlay();
        m_ui.end();
        m_ui2d->begin(width, height, 1);
        if (titleOnly) m_ui2d->rect({0, 0}, screen, {0.02f, 0.02f, 0.03f, 1.0f});
        if (inRun) minimap(screen);
        if (m_fade > 0.0f) m_ui2d->rect({0, 0}, screen, {0, 0, 0, std::min(1.0f, m_fade)});
        if (m_game && m_bannerTimer > 0.0f && m_screen == Screen::Game) {
            const float a = std::min(1.0f, m_bannerTimer);
            const float band = px(m_bannerEpitaph.empty() ? 80.0f : 130.0f);
            m_ui2d->rect({0, screen.y * 0.22f - px(16.0f)}, {screen.x, band}, {0, 0, 0, 0.55f * a});
            centeredText(screen, m_bannerTitle, screen.y * 0.22f, 4.0f, {0.9f, 0.8f, 0.6f, a});
            if (!m_bannerSubtitle.empty())
                centeredText(screen, m_bannerSubtitle, screen.y * 0.22f + px(44.0f), 2.0f,
                             {0.8f, 0.75f, 0.7f, a});
            // The floor's epitaph fades in after the name
            const float e = std::clamp((5.0f - m_bannerTimer) / 0.8f, 0.0f, 1.0f) * a;
            float y = screen.y * 0.22f + px(76.0f);
            for (const std::string& line : wrapLines(m_bannerEpitaph, screen.x * 0.8f, px(2.0f))) {
                centeredText(screen, line, y, 2.0f, {0.65f, 0.62f, 0.6f, e});
                y += px(22.0f);
            }
        }
        if (m_screen == Screen::Prologue) {
            m_ui2d->rect({0, 0}, screen, {0.01f, 0.01f, 0.015f, 1.0f});
            const float a = std::clamp((m_clock - m_prologueStart) / 0.5f, 0.0f, 1.0f);
            const std::string shown = m_speech.active()
                                          ? std::string(m_speech.visible())
                                          : std::string(hd::lore::kPrologue[std::size_t(m_prologueBlock)]);
            const std::vector<std::string> lines =
                wrapLines(shown, std::min(screen.x * 0.8f, px(1100.0f)), px(2.5f));
            float y = screen.y * 0.42f - float(lines.size()) * px(15.0f);
            for (const std::string& line : lines) {
                centeredText(screen, line, y, 2.5f, {0.85f, 0.8f, 0.7f, a});
                y += px(30.0f);
            }
        }
        if (m_game && m_bossLineTimer > 0.0f && m_screen == Screen::Game && m_bossSpeech.active()) {
            const float a = std::min(1.0f, m_bossLineTimer);
            const std::vector<std::string> lines =
                wrapLines(std::string(m_bossSpeech.visible()), screen.x * 0.75f, px(2.0f));
            float y = screen.y - px(150.0f) - float(lines.size()) * px(22.0f);
            m_ui2d->rect({0, y - px(10.0f)}, {screen.x, float(lines.size()) * px(24.0f) + px(20.0f)},
                         {0, 0, 0, 0.5f * a});
            for (const std::string& line : lines) {
                centeredText(screen, line, y, 2.0f, {0.95f, 0.78f, 0.52f, a});
                y += px(24.0f);
            }
        }
        if (m_game && m_game->player().dead())
            bigText(screen, "YOU DIED", {0.75f, 0.1f, 0.08f}, m_deathTimer / 1.5f);
        if (m_game && m_game->outcome() == hd::RunOutcome::Victory)
            bigText(screen, "LIGHT RETURNS", {0.95f, 0.8f, 0.4f}, m_victoryTimer / 1.5f);
        if (titleOnly || m_screen == Screen::Title || (m_screen == Screen::ClassSelect && m_pickAct))
            centeredText(screen, "HOLLOW DESCENT", screen.y * 0.12f, 7.0f, {0.85f, 0.75f, 0.55f, 1.0f});
        mge::drawUi(*m_ui2d, m_ui.drawList());
        m_ui2d->flush(cmd, target);
    }

    // Text helpers: centred, wrapped to a width, big titles
    void HollowDescentApp::centeredText(const glm::vec2& screen, const std::string& text, float y,
                                        float scale, const glm::vec4& color) {
        scale = std::min(scale * m_uiScale, screen.x * 0.95f / std::max(1.0f, float(text.size()) * 8.0f));
        m_ui2d->text({screen.x * 0.5f - float(text.size()) * 4.0f * scale, y}, text, color, scale);
    }

    auto HollowDescentApp::wrapLines(const std::string& text, float width, float scale)
        -> std::vector<std::string> {
        const std::size_t perLine = std::max<std::size_t>(8, std::size_t(width / (8.0f * scale)));
        std::vector<std::string> lines;
        std::string line, word;
        std::istringstream words(text);
        while (words >> word) {
            if (!line.empty() && line.size() + 1 + word.size() > perLine) {
                lines.push_back(line);
                line.clear();
            }
            line += (line.empty() ? "" : " ") + word;
        }
        if (!line.empty()) lines.push_back(line);
        return lines;
    }

    void HollowDescentApp::bigText(const glm::vec2& screen, const std::string& text, const glm::vec3& color,
                                   float alpha) {
        const float a = std::clamp(alpha, 0.0f, 1.0f);
        m_ui2d->rect({0, screen.y * 0.4f}, {screen.x, screen.y * 0.2f}, {0, 0, 0, 0.7f * a});
        centeredText(screen, text, screen.y * 0.5f - px(24.0f), 6.0f, glm::vec4(color, a));
    }

    // The minimap (or the big map with M): the cells seen so far, rooms by role, the hero and known targets
    void HollowDescentApp::minimap(const glm::vec2& screen) {
        const hd::Dungeon& d = m_game->dungeon();
        // The big map fills most of the screen; the corner one scales with the UI and stays within 150 px
        // (unscaled) however big the floor
        const float fitCell =
            std::min((screen.x * 0.9f) / float(d.width()), (screen.y * 0.8f) / float(d.height()));
        const float cell = m_bigMap ? std::min(px(30.0f), fitCell)
                                    : px(std::min(9.0f, 150.0f / float(std::max(d.width(), d.height()))));
        const glm::vec2 size(float(d.width()) * cell, float(d.height()) * cell);
        const glm::vec2 origin =
            m_bigMap ? (screen - size) * 0.5f : glm::vec2(screen.x - size.x - px(16.0f), px(16.0f));
        m_ui2d->rect(origin - glm::vec2(6.0f), size + glm::vec2(12.0f),
                     {0.0f, 0.0f, 0.0f, m_bigMap ? 0.8f : 0.45f});
        const hd::Room& boss = d.rooms()[std::size_t(d.bossRoom())];
        for (int z = 0; z < d.height(); ++z)
            for (int x = 0; x < d.width(); ++x) {
                const glm::ivec2 c{x, z};
                const bool inBoss = boss.contains(c);
                const int room = d.roomAt(c);
                const bool special = room >= 0 && d.rooms()[std::size_t(room)].type != hd::RoomType::Normal;
                const bool bellReveal =
                    m_game->wayfinderBell() &&
                    (inBoss || (room >= 0 && d.rooms()[std::size_t(room)].type == hd::RoomType::Shrine));
                const bool known =
                    m_game->seen(c) || m_game->mapRevealed() || (m_game->compass() && special) || bellReveal;
                if (!d.floor(c) || (!known && !inBoss)) continue;
                glm::vec4 color{0.38f, 0.38f, 0.4f, 0.9f};
                if (const int r = d.roomAt(c); r >= 0) {
                    switch (d.rooms()[std::size_t(r)].type) {
                    case hd::RoomType::Start: color = {0.85f, 0.5f, 0.2f, 0.9f}; break;
                    case hd::RoomType::Normal: color = {0.55f, 0.55f, 0.58f, 0.9f}; break;
                    case hd::RoomType::Treasure: color = {0.9f, 0.75f, 0.2f, 0.9f}; break;
                    case hd::RoomType::Shrine: color = {0.6f, 0.3f, 0.8f, 0.9f}; break;
                    case hd::RoomType::Forge: color = {0.35f, 0.55f, 0.8f, 0.9f}; break;
                    case hd::RoomType::Altar: color = {0.4f, 0.75f, 0.95f, 0.9f}; break;
                    case hd::RoomType::Merchant: color = {0.85f, 0.65f, 0.3f, 0.9f}; break;
                    case hd::RoomType::Boss:
                        color = {0.7f, 0.12f, 0.1f, m_game->seen(c) ? 0.95f : 0.5f};
                        break;
                    }
                }
                if (!m_game->seen(c)) color.a *= 0.55f; // Known from the map, not yet visited
                m_ui2d->rect(origin + glm::vec2(float(x), float(z)) * cell, glm::vec2(cell - 1.0f), color);
            }
        auto marker = [&](const glm::vec3& p, const glm::vec4& color, float s) {
            const glm::vec2 m = origin + glm::vec2(p.x, p.z) / hd::kCell * cell;
            m_ui2d->rect(m - glm::vec2(s * 0.5f), glm::vec2(s), color);
        };
        if (!m_game->bossAlive()) marker(d.trapdoor(), {0.4f, 0.9f, 1.0f, 1.0f}, cell * 0.7f);
        if (m_game->hasLantern())
            for (const hd::SpikeTrap& t : d.traps()) marker(t.center, {0.9f, 0.3f, 0.2f, 0.9f}, cell * 0.5f);
        for (const hd::FloorItem& it : m_game->items())
            if (!it.taken && (m_game->seen(hd::Dungeon::cellAt(it.position)) || m_game->compass()))
                marker(it.position, {0.5f, 1.0f, 0.5f, 1.0f}, cell * 0.4f);
        for (const hd::Chest& ch : m_game->chests())
            if (!ch.opened && (m_game->seen(hd::Dungeon::cellAt(ch.position)) || m_game->compass()))
                marker(ch.position, {1.0f, 0.9f, 0.4f, 1.0f}, cell * 0.4f);
        for (const hd::TabletSpawn& tab : d.tablets())
            if (m_game->seen(hd::Dungeon::cellAt(tab.position)) || m_game->wayfinderBell())
                marker(tab.position, {0.5f, 0.85f, 1.0f, 1.0f}, cell * 0.4f);
        marker(m_game->player().position(), {1.0f, 1.0f, 1.0f, 1.0f}, cell * 0.55f);
        if (m_bigMap)
            centeredText(screen, "Orange bonfire  Gold treasure  Purple shrine  Red boss  Blue way down",
                         origin.y + size.y + px(12.0f), 1.5f, {0.8f, 0.8f, 0.8f, 1.0f});
    }

    // The play HUD: creatures' health bars (only those in sight), the lock-on mark, the hero's bars and
    // status, the consumable, souls, the boss bar and the interaction prompt
    void HollowDescentApp::hud(const glm::mat4& viewProj, const glm::vec2& screen) {
        const hd::Game& g = *m_game;
        for (std::size_t i = 0; i < g.enemies().size(); ++i) {
            const hd::Enemy& e = g.enemies()[i];
            if (!e.alive() || hd::isBoss(e.kind)) continue;
            if (!g.dungeon().lineOfSight(g.player().position(), e.position)) continue; // Not through walls
            const float scale = g.rules.stats(e.kind).scale;
            const bool locked = int(i) == m_lockedEnemy;
            if (e.health < e.maxHealth || locked || e.elite != hd::Elite::None)
                if (auto p =
                        mge::ui::worldToScreen(viewProj, e.position + glm::vec3(0, 2.6f * scale, 0), screen))
                    ghostHealthBar(*p, e.health / e.maxHealth,
                                   i < m_enemyGhosts.size() ? m_enemyGhosts[i].ghost : 0.0f, {px(64), px(6)},
                                   e.elite != hd::Elite::None ? glm::vec4(0.95f, 0.65f, 0.1f, 1.0f)
                                                              : glm::vec4(0.85f, 0.2f, 0.2f, 1.0f));
            if (e.state == EnemyState::Parried)
                if (auto p =
                        mge::ui::worldToScreen(viewProj, e.position + glm::vec3(0, 2.9f * scale, 0), screen))
                    m_ui.healthBar(*p, 1.0f, {px(16), px(16)}, {1.0f, 0.9f, 0.3f, 0.9f});
        }
        if (m_lockedEnemy >= 0 && std::size_t(m_lockedEnemy) < g.enemies().size()) {
            const hd::Enemy& e = g.enemies()[std::size_t(m_lockedEnemy)];
            const float scale = g.rules.stats(e.kind).scale;
            if (auto p = mge::ui::worldToScreen(viewProj, e.position + glm::vec3(0, 1.3f * scale, 0), screen))
                m_ui.healthBar(*p, 1.0f, {px(8), px(8)}, {1.0f, 1.0f, 1.0f, 0.9f});
        }

        beginMenu("bars", mge::ui::Anchor::TopLeft, {380, 0}, mge::ui::Axis::Column, {16, 16});
        ghostBar(g.player().health() / g.player().maxHealth(), m_playerGhost.ghost,
                 "HP " + std::to_string(int(std::ceil(g.player().health()))), {0.75f, 0.15f, 0.12f, 1.0f});
        m_ui.progressBar(g.player().stamina() / g.player().maxStamina(), "STAMINA",
                         {0.25f, 0.7f, 0.3f, 1.0f});
        // Short lines that wrap: the panel is narrow and class names, depths and flasks vary in length
        mge::ui::TextOptions wrap;
        wrap.wrap = true;
        m_ui.label(std::string(g.player().classDef().name) + "   Depth " + std::to_string(g.depth()), wrap);
        m_ui.label("Flasks " + std::to_string(g.player().flasks()) + "/" +
                       std::to_string(g.player().maxFlasks()),
                   wrap);
        auto level = [](int l) { return l > 0 ? " +" + std::to_string(l) : std::string(); };
        std::string weapons = std::string(g.player().weaponDef().name) + level(g.player().weaponLevel());
        if (g.player().otherWeapon() != hd::WeaponId::Count)
            weapons += "   [F] " + std::string(hd::weaponDef(g.player().otherWeapon()).name) +
                       level(g.player().otherWeaponLevel());
        m_ui.label(weapons, wrap);
        // The consumable on the button, and what is running
        if (const hd::Consumable c = g.player().selectedConsumable(); c != hd::Consumable::Count)
            m_ui.label("[C] " + std::string(hd::consumableInfo(c).name) + " x" +
                           std::to_string(g.player().consumables(c)),
                       wrap);
        std::string effects;
        auto effect = [&](const char* name, float left) {
            if (left > 0.0f)
                effects += std::string(effects.empty() ? "" : "  ") + name + " " +
                           std::to_string(int(std::ceil(left))) + "s";
        };
        effect("Oil", g.player().oilLeft());
        effect("Ward", g.player().wardLeft());
        effect("Draught", g.player().draughtLeft());
        effect("Iron", g.player().ironLeft());
        effect("Arcane", g.player().arcaneLeft());
        effect("Shadow", g.player().shadowBonusLeft());
        if (g.player().soulLure()) effects += std::string(effects.empty() ? "" : "  ") + "Lure";
        if (!effects.empty()) m_ui.label(effects, wrap);
        // The relics, count first (a long name is cut at its end); a long list ends in "+N more"
        const std::vector<hd::Relic> relics = g.player().relics();
        constexpr std::size_t kHudRelics = 10;
        for (std::size_t k = 0; k < relics.size() && k < kHudRelics; ++k) {
            const hd::RelicInfo info = hd::relicInfo(relics[k]);
            const int copies = g.player().relicCopies(relics[k]);
            m_ui.label(std::string(info.rarity == hd::Rarity::Cursed ? "! " : "* ") +
                           (copies > 1 ? std::to_string(copies) + "x " : std::string()) +
                           std::string(info.name),
                       wrap);
        }
        if (relics.size() > kHudRelics)
            m_ui.label("  +" + std::to_string(relics.size() - kHudRelics) + " more", wrap);
        endMenu();

        beginMenu("souls", mge::ui::Anchor::BottomRight, {200, 0});
        mge::ui::TextOptions right;
        right.align = mge::ui::Align::Right;
        m_ui.label("Souls " + amount(g.player().souls()), right);
        endMenu();

        if (g.bossIndex() >= 0 && g.bossFight()) {
            const hd::Enemy& boss = g.enemies()[std::size_t(g.bossIndex())];
            beginMenu("boss", mge::ui::Anchor::Bottom, {640, 0}, mge::ui::Axis::Column, {0, -48});
            m_ui.label(std::string(g.rules.stats(boss.kind).name));
            ghostBar(boss.health / boss.maxHealth, m_bossGhost.ghost, {}, {0.7f, 0.12f, 0.1f, 1.0f});
            endMenu();
        }

        mge::ui::TextOptions center;
        center.align = mge::ui::Align::Center;
        center.wrap = true;
        if (m_screen == Screen::Game && !g.player().dead()) {
            std::string prompt;
            switch (g.interaction()) {
            case hd::Game::Interaction::Chest: prompt = "E / A: open"; break;
            case hd::Game::Interaction::Weapon:
                for (const hd::WeaponPickup& w : g.weaponPickups())
                    if (!w.taken && glm::distance(w.position, g.player().position()) < 2.0f)
                        prompt = "E / A: take the " + std::string(hd::weaponDef(w.weapon).name);
                break;
            case hd::Game::Interaction::Armor:
                for (const hd::ArmorPickup& a : g.armorPickups())
                    if (!a.taken && glm::distance(a.position, g.player().position()) < 2.0f)
                        prompt = "E / A: take the " + std::string(hd::armorDef(a.armor).name);
                break;
            case hd::Game::Interaction::Forge: prompt = "E / A: the forge"; break;
            case hd::Game::Interaction::Altar: prompt = "E / A: the soul altar"; break;
            case hd::Game::Interaction::Merchant: prompt = "E / A: talk to the Peddler"; break;
            case hd::Game::Interaction::Lyra: prompt = "E / A: talk to Archivist Lyra"; break;
            case hd::Game::Interaction::Krag: prompt = "E / A: talk to Forgemaster Krag"; break;
            case hd::Game::Interaction::Tablet: prompt = "E / A: read carved tablet"; break;
            case hd::Game::Interaction::Bonfire:
                prompt = g.restedHere() ? "E / A: the bonfire (level up)" : "E / A: rest at the bonfire";
                break;
            case hd::Game::Interaction::Descend:
                prompt = "E / A: descend to depth " + std::to_string(g.depth() + 1);
                break;
            case hd::Game::Interaction::None: break;
            }
            if (!prompt.empty()) {
                beginMenu("prompt", mge::ui::Anchor::Bottom, {560, 0}, mge::ui::Axis::Column, {0, -130});
                m_ui.label(prompt, center);
                endMenu();
            }
        }
        if (m_messageTimer > 0.0f) {
            beginMenu("message", mge::ui::Anchor::Top, {760, 0}, mge::ui::Axis::Column, {0, 150});
            m_ui.label(m_message, center);
            endMenu();
        }
    }

    // The FPS / timing overlay (toggled in the settings)
    void HollowDescentApp::perfOverlay() {
        const float fps = 1000.0f / std::max(m_perf.frameMs, 0.01f);
        beginMenu("perf", mge::ui::Anchor::Top, {m_settings.performance > 1 ? 440.0f : 160.0f, 0},
                  mge::ui::Axis::Column, {0, 8});
        mge::ui::TextOptions center;
        center.align = mge::ui::Align::Center;
        if (m_settings.performance == 1) {
            m_ui.label(std::to_string(int(fps + 0.5f)) + " FPS", center);
            endMenu();
            return;
        }
        const auto row = [&](const char* format, auto... values) {
            char line[96];
            std::snprintf(line, sizeof(line), format, values...);
            m_ui.label(line, center);
        };
        row("%d FPS  %.1f ms", int(fps + 0.5f), double(m_perf.frameMs));
        row("worst frame %.1f ms", double(m_perf.worstMs));
        row("update %.1f  animation %.1f", double(m_perf.updateMs + m_perf.logicMs),
            double(m_perf.animateMs));
        row("rules %.1f  render %.1f ms", double(m_perf.logicMs), double(m_perf.cpuMs));
        row("draws %u + %u shadow", m_perf.draws, m_perf.shadowDraws);
        row("%s tris  culled %zu/%zu", amount((long long)m_perf.triangles).c_str(), m_perf.culled,
            m_perf.queued);
#ifndef NDEBUG
        m_ui.label("DEBUG BUILD (slow)", center);
#endif
        endMenu();
    }

} // namespace hd::app
