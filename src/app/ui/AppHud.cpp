// The HUD: bars, minimap, messages, boss bar, the performance overlay
#include "app/core/App.h"

namespace hd::app {

    // A thin bar: what is left, the "ghost" of what was just lost (it lingers before it drains, so a blow
    // shows how much it took), a gold edge, and the lozenge at its end
    void HollowDescentApp::thinBar(const mge::ui::Rect& r, float fraction, float ghost,
                                   const glm::vec4& colour, bool ends) {
        const float s = m_uiScale;
        fraction = std::clamp(fraction, 0.0f, 1.0f);
        ghost = std::clamp(ghost, 0.0f, 1.0f);
        const float line = std::max(1.0f, std::round(s));
        m_ui.drawRect({r.pos - glm::vec2(line), r.size + glm::vec2(2.0f * line)}, {0.0f, 0.0f, 0.0f, 0.65f});
        if (ghost > fraction) m_ui.drawRect({r.pos, {r.size.x * ghost, r.size.y}}, kGhostColour);
        const glm::vec4 low(glm::vec3(colour) * 0.68f, colour.a); // Two tones, as the models are shaded
        m_ui.drawRect({r.pos, {r.size.x * fraction, r.size.y}}, low);
        m_ui.drawRect({r.pos, {r.size.x * fraction, r.size.y * 0.5f}}, colour);
        if (!ends) return;
        m_ui.drawOutline({r.pos - glm::vec2(line), r.size + glm::vec2(2.0f * line)}, ink::kLine, line);
        lozenge({r.max().x + line, r.center().y}, 12.0f * s);
    }

    // A line of text over a dark band that fades out at both ends (prompts, messages): no panel while playing
    void HollowDescentApp::hudLine(float y, const std::string& text, const char* action) {
        const float s = m_uiScale;
        const float width =
            mge::ui::lineWidth(m_skin.body.font, text, readable(20.0f) * s / m_skin.body.font.size());
        const float height = readable(34.0f) * s;
        const mge::InputGlyph glyph =
            action ? mge::inputGlyph(m_platform->actions(), m_platform->input(), action) : mge::InputGlyph{};
        const float key = action ? m_ui.glyphSize(glyph, 28.0f * s).x + 12.0f * s : 0.0f;
        const float total = std::min(width + key, m_uiScreen.x * 0.94f);
        const float x = (m_uiScreen.x - total) * 0.5f;
        m_ui.drawImage({{x - 70.0f * s, y}, {total + 140.0f * s, height}}, &m_skin.line, {0, 0}, {1, 1},
                       {0.0f, 0.0f, 0.0f, 0.7f});
        if (action) keyGlyph({x + (key - 12.0f * s) * 0.5f, y + height * 0.5f}, 28.0f * s, action);
        textIn({{x + key, y}, {total - key + 1.0f, height}}, text, ink::kText, 20.0f);
    }

    // All the 2D on top of the scene: the HUD while playing, or the menu of the current screen, banners,
    // the prologue, fades and the performance overlay
    void HollowDescentApp::drawUi(mge::CommandBuffer& cmd, SDL_GPUTexture* target, std::uint32_t width,
                                  std::uint32_t height, const glm::mat4& viewProj) {
        static const bool hidden = std::getenv("HD_NOUI") != nullptr; // Debug: the scene alone
        if (hidden) return;
        const glm::vec2 screen{float(width), float(height)};
        // The UI follows the window: 1 at 1280 x 720, times the player's "UI size"
        m_uiScreen = screen;
        m_uiScale = std::clamp(std::min(screen.x / 1280.0f, screen.y / 720.0f), 0.5f, 3.0f) *
                    kUiSizes[std::size_t(m_settings.uiSize)].scale;
        m_ui.setScale(m_uiScale);
        applySkin();
        m_help.clear();
        const bool menu = m_screen != Screen::Game;
        const bool choosingKey = captureControl();
        mge::ui::UiInput input =
            menu && !choosingKey ? mge::ui::uiInputFrom(m_platform->input()) : mge::ui::UiInput{};
        // A menu that opens in the middle of a fight ignores the buttons being mashed for a moment
        if (m_screen != m_shownScreen) {
            if (m_shownScreen == Screen::Game) m_menuGuard = 0.3f;
            m_shownScreen = m_screen;
        }
        if (m_menuGuard > 0.0f) {
            m_menuGuard -= time().unscaledDelta();
            input.confirm = input.mousePressed = false;
        }
        m_mouseMoved = menu && input.mouse != m_lastMouse;
        m_lastMouse = input.mouse;
        m_ui.begin(screen, input);
        const bool inRun = m_game && !m_backdrop && m_screen != Screen::Title &&
                           m_screen != Screen::ClassSelect && m_screen != Screen::Inventory &&
                           m_screen != Screen::Prologue && m_screen != Screen::Codex;
        // Behind a menu only the scene is seen, but for what the end of a run says
        if (inRun && (!menu || m_screen == Screen::Dead)) hud(viewProj, screen);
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
        // One soft tick as the choice moves
        if (menu && m_ui.focused() != m_shownFocus && m_ui.focused() != 0 && m_shownFocus != 0)
            play(m_sndClick, 0.12f);
        m_shownFocus = menu ? m_ui.focused() : 0;

        m_ui2d->begin(width, height, 1);
        if (!m_game) m_ui2d->rect({0, 0}, screen, {0.02f, 0.02f, 0.03f, 1.0f});
        backgroundShade(screen);
        if (inRun && m_screen == Screen::Game) minimap(screen);
        if (m_fade > 0.0f) m_ui2d->rect({0, 0}, screen, {0, 0, 0, std::min(1.0f, m_fade)});
        if (m_game && m_bannerTimer > 0.0f && m_screen == Screen::Game) banner(screen);
        if (m_screen == Screen::Prologue) {
            m_ui2d->rect({0, 0}, screen, {0.01f, 0.01f, 0.015f, 1.0f});
            const float a = std::clamp((m_clock - m_prologueStart) / 0.5f, 0.0f, 1.0f);
            const std::string shown = m_speech.active()
                                          ? std::string(m_speech.visible())
                                          : std::string(hd::lore::kPrologue[std::size_t(m_prologueBlock)]);
            centredLines(screen, shown, screen.y * 0.40f, 27.0f, std::min(screen.x * 0.8f, px(900.0f)),
                         glm::vec4(glm::vec3(ink::kText), a), true);
        }
        if (m_game && m_bossLineTimer > 0.0f && m_screen == Screen::Game && m_bossSpeech.active())
            centredLines(screen, std::string(m_bossSpeech.visible()), screen.y - px(210.0f), 22.0f,
                         screen.x * 0.7f, {0.95f, 0.78f, 0.52f, std::min(1.0f, m_bossLineTimer)}, true);
        if (!m_backdrop && m_game && m_screen != Screen::ClassSelect) {
            if (m_game->player().dead())
                bigText(screen, "You died", {0.75f, 0.13f, 0.1f}, m_deathTimer / 1.5f);
            if (m_game->outcome() == hd::RunOutcome::Victory)
                bigText(screen, "Light returns", glm::vec3(ink::kGold), m_victoryTimer / 1.5f);
        }
        mge::drawUi(*m_ui2d, m_ui.drawList(),
                    {{&m_skin.body.font, &m_skin.body}, {&m_skin.title.font, &m_skin.title}});
        m_ui2d->flush(cmd, target);
    }

    // The scene darkened behind the menus: from the left on the title, all of it behind a slab
    void HollowDescentApp::backgroundShade(const glm::vec2& screen) {
        switch (m_screen) {
        case Screen::Title:
            m_ui2d->rect({0, 0}, screen, {0.0f, 0.0f, 0.0f, 0.15f});
            m_ui2d->image(&m_skin.fade, {0, 0}, {screen.x * 0.8f, screen.y}, {0, 0}, {1, 1},
                          {0.0f, 0.0f, 0.0f, 0.9f});
            break;
        case Screen::Pause:
        case Screen::Settings:
        case Screen::Codex:
        case Screen::Relic: m_ui2d->rect({0, 0}, screen, {0.0f, 0.0f, 0.0f, 0.6f}); break;
        case Screen::Bonfire:
        case Screen::Forge:
        case Screen::Shop: m_ui2d->rect({0, 0}, screen, {0.0f, 0.0f, 0.0f, 0.4f}); break;
        default: break;
        }
    }

    // A dark band across the screen, solid in the middle
    void HollowDescentApp::band(const glm::vec2& screen, float y, float height, float alpha) {
        m_ui2d->image(&m_skin.line, {0, y}, {screen.x, height}, {0, 0}, {1, 1}, {0.0f, 0.0f, 0.0f, alpha});
    }

    // The name of a floor or a boss, with the floor's epitaph fading in after it
    void HollowDescentApp::banner(const glm::vec2& screen) {
        const float a = std::min(1.0f, m_bannerTimer);
        const float top = screen.y * 0.2f;
        band(screen, top - px(14.0f), px(m_bannerEpitaph.empty() ? 104.0f : 150.0f), 0.75f * a);
        centeredText(screen, m_bannerTitle, top, 46.0f, glm::vec4(glm::vec3(ink::kGold), a), true);
        if (!m_bannerSubtitle.empty())
            centeredText(screen, m_bannerSubtitle, top + px(56.0f), 23.0f,
                         glm::vec4(glm::vec3(ink::kText), a));
        if (m_bannerEpitaph.empty()) return;
        const float e = std::clamp((5.0f - m_bannerTimer) / 0.8f, 0.0f, 1.0f) * a;
        centredLines(screen, m_bannerEpitaph, top + px(90.0f), 20.0f, screen.x * 0.7f,
                     glm::vec4(glm::vec3(ink::kMuted), e), false);
    }

    // One centred line; `size` in pixels at 1280 x 720, capped to the screen's width
    void HollowDescentApp::centeredText(const glm::vec2& screen, const std::string& text, float y, float size,
                                        const glm::vec4& color, bool title) {
        const mge::GpuFont& font = title ? m_skin.title : m_skin.body;
        float scale = px(size) / font.font.size();
        const float width = std::max(1.0f, mge::ui::lineWidth(font.font, text, scale));
        const float fit = std::min(1.0f, screen.x * 0.95f / width);
        scale *= fit;
        mge::TextEffects shadow;
        shadow.shadow = {0.0f, px(2.0f)};
        shadow.shadowSoftness = px(3.0f);
        shadow.shadowColor = {0.0f, 0.0f, 0.0f, 0.8f * color.a};
        m_ui2d->text(font, {(screen.x - width * fit) * 0.5f, y}, text, color, scale, shadow);
    }

    // Centred lines that fit `width`, from `y` down, over a band of shade if asked
    void HollowDescentApp::centredLines(const glm::vec2& screen, const std::string& text, float y, float size,
                                        float width, const glm::vec4& color, bool shade) {
        const std::vector<std::string> lines =
            mge::ui::wrapText(m_skin.body.font, text, width, px(size) / m_skin.body.font.size());
        const float step = px(size * 1.25f);
        if (shade) band(screen, y - px(12.0f), float(lines.size()) * step + px(24.0f), 0.6f * color.a);
        for (const std::string& line : lines) {
            centeredText(screen, line, y, size, color);
            y += step;
        }
    }

    void HollowDescentApp::bigText(const glm::vec2& screen, const std::string& text, const glm::vec3& color,
                                   float alpha) {
        const float a = std::clamp(alpha, 0.0f, 1.0f);
        band(screen, screen.y * 0.36f, screen.y * 0.2f, 0.85f * a);
        centeredText(screen, text, screen.y * 0.46f - px(46.0f), 76.0f, glm::vec4(color, a), true);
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
            m_bigMap ? (screen - size) * 0.5f : glm::vec2(screen.x - size.x - px(24.0f), px(24.0f));
        if (m_bigMap) m_ui2d->rect({0, 0}, screen, {0.0f, 0.0f, 0.0f, 0.75f});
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
                    case hd::RoomType::Challenge: color = {0.9f, 0.3f, 0.15f, 0.9f}; break;
                    case hd::RoomType::Boss:
                        color = {0.7f, 0.12f, 0.1f, m_game->seen(c) ? 0.95f : 0.5f};
                        break;
                    }
                }
                if (!m_game->seen(c)) color.a *= 0.55f; // Known from the map, not yet visited
                const glm::vec2 at = origin + glm::vec2(float(x), float(z)) * cell;
                if (!m_bigMap) // A dark edge instead of a panel, so it reads over a bright floor
                    m_ui2d->rect(at - glm::vec2(1.0f), glm::vec2(cell + 1.0f), {0.0f, 0.0f, 0.0f, 0.5f});
                m_ui2d->rect(at, glm::vec2(cell - 1.0f), color);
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
        for (std::size_t i = 0; i < d.events().size(); ++i)
            if (m_game->roomEventUses(i) < hd::roomEventInfo(d.events()[i].kind).uses &&
                m_game->seen(hd::Dungeon::cellAt(d.events()[i].position)))
                marker(d.events()[i].position, {0.95f, 0.55f, 0.95f, 1.0f}, cell * 0.4f);
        for (const hd::TabletSpawn& tab : d.tablets())
            if (m_game->seen(hd::Dungeon::cellAt(tab.position)) || m_game->wayfinderBell())
                marker(tab.position, {0.5f, 0.85f, 1.0f, 1.0f}, cell * 0.4f);
        // The hero is the lozenge of the interface, in white
        const glm::vec3 me = m_game->player().position();
        const float mark = std::max(cell * 0.9f, px(9.0f));
        m_ui2d->image(&m_skin.lozenge,
                      origin + glm::vec2(me.x, me.z) / hd::kCell * cell - glm::vec2(mark * 0.5f),
                      glm::vec2(mark), {0, 0}, {1, 1}, glm::vec4(3.0f, 3.0f, 3.0f, 1.0f));
        const std::string depth = "Depth " + std::to_string(m_game->depth());
        if (m_bigMap) {
            centeredText(screen, depth + "  ·  " + actName(m_game->depth()), px(16.0f), 26.0f, ink::kGold,
                         true);
            centeredText(screen, "Orange bonfire   Gold treasure   Purple shrine   Red boss   Blue way down",
                         screen.y - px(40.0f), 18.0f, ink::kMuted);
        } else {
            const float scale = px(17.0f) / m_skin.body.font.size();
            const float width = mge::ui::lineWidth(m_skin.body.font, depth, scale);
            mge::TextEffects shadow;
            shadow.shadow = {0.0f, px(1.0f)};
            shadow.shadowSoftness = px(2.0f);
            m_ui2d->text(m_skin.body, {screen.x - px(24.0f) - width, origin.y + size.y + px(8.0f)}, depth,
                         ink::kText, scale, shadow);
        }
    }

    // What a creature suffers, over its bar: an icon each, fading in the last second. Wounds count themselves
    void HollowDescentApp::statusMarks(const hd::Enemy& e, const glm::vec2& at) {
        static constexpr const char* kIcons[] = {"status_burning", "status_poison", "status_frost",
                                                 "status_bleed"};
        int count = 0;
        for (int s = 0; s < hd::kStatusCount; ++s) count += e.suffers(hd::Status(s)) ? 1 : 0;
        const float side = px(20.0f), gap = px(3.0f);
        glm::vec2 corner{at.x - (float(count) * (side + gap) - gap) * 0.5f, at.y - side - px(6.0f)};
        for (int s = 0; s < hd::kStatusCount; ++s) {
            if (!e.suffers(hd::Status(s))) continue;
            const hd::Enemy::Affliction& a = e.afflictions[std::size_t(s)];
            drawIcon({corner, glm::vec2(side)}, kIcons[s],
                     {1.0f, 1.0f, 1.0f, std::clamp(a.time, 0.3f, 1.0f)});
            if (hd::Status(s) == hd::Status::Bleed)
                textIn({{corner.x, corner.y - px(15.0f)}, {side, px(15.0f)}}, std::to_string(int(a.power)),
                       ink::kText, 13.0f, mge::ui::Align::Center);
            corner.x += side + gap;
        }
    }

    void HollowDescentApp::damageNumbers(const glm::mat4& viewProj, const glm::vec2& screen) {
        for (const DamageNumber& n : m_damageNumbers) {
            const glm::vec3 at = n.position + glm::vec3(0.0f, 0.9f * (1.0f - std::exp(-3.0f * n.age)), 0.0f);
            const auto p = mge::ui::worldToScreen(viewProj, at, screen);
            if (!p) continue;
            glm::vec4 colour = n.weight >= 1.7f ? ink::kGold : ink::kText;
            colour.a *= std::clamp((0.9f - n.age) * 3.0f, 0.0f, 1.0f);
            const float size = 15.0f + 5.0f * n.weight;
            textIn({{p->x - px(50.0f), p->y - px(size)}, {px(100.0f), px(size)}}, std::to_string(n.value),
                   colour, size, mge::ui::Align::Center);
        }
    }

    // The play HUD: creatures' health bars (only those in sight), the lock-on mark, the hero's bars and
    // status, the consumable, souls, the boss bar and the interaction prompt
    void HollowDescentApp::hud(const glm::mat4& viewProj, const glm::vec2& screen) {
        const hd::Game& g = *m_game;
        for (std::size_t i = 0; i < g.enemies().size(); ++i) {
            const hd::Enemy& e = g.enemies()[i];
            if (!e.alive() || hd::isBoss(e.kind)) continue;
            if (!g.dungeon().lineOfSight(g.player().position(), e.position)) continue; // Not through walls
            const float scale = g.rules.stats(e.kind).scale * e.size;
            const bool locked = int(i) == m_lockedEnemy;
            if (e.health < e.maxHealth || locked || e.elite != hd::Elite::None)
                if (auto p = mge::ui::worldToScreen(viewProj, e.position + glm::vec3(0, 2.6f * scale, 0),
                                                    screen)) {
                    const glm::vec2 size{px(64.0f), px(5.0f)};
                    thinBar({*p - size * 0.5f, size}, e.health / e.maxHealth,
                            i < m_enemyGhosts.size() ? m_enemyGhosts[i].ghost : 0.0f,
                            e.elite != hd::Elite::None ? glm::vec4(0.95f, 0.65f, 0.1f, 1.0f) : kHealth,
                            false);
                }
            if (auto p = mge::ui::worldToScreen(viewProj, e.position + glm::vec3(0, 2.6f * scale, 0), screen))
                statusMarks(e, *p);
            if (e.state == EnemyState::Parried)
                if (auto p =
                        mge::ui::worldToScreen(viewProj, e.position + glm::vec3(0, 2.9f * scale, 0), screen))
                    lozenge(*p, px(24.0f));
        }
        if (m_lockedEnemy >= 0 && std::size_t(m_lockedEnemy) < g.enemies().size()) {
            const hd::Enemy& e = g.enemies()[std::size_t(m_lockedEnemy)];
            const float scale = g.rules.stats(e.kind).scale * e.size;
            if (auto p = mge::ui::worldToScreen(viewProj, e.position + glm::vec3(0, 1.3f * scale, 0), screen))
                lozenge(*p, px(13.0f), glm::vec4(2.0f, 2.0f, 2.0f, 0.9f));
        }
        damageNumbers(viewProj, screen);
        heroBars();
        heldItems(screen);

        // The souls carried, at the bottom right
        const std::string souls = amount(g.player().souls());
        const float width = mge::ui::lineWidth(m_skin.body.font, souls, px(26.0f) / m_skin.body.font.size());
        const glm::vec2 corner{screen.x - px(26.0f), screen.y - px(26.0f)};
        textIn({{corner.x - width - 2.0f, corner.y - px(32.0f)}, {width + 2.0f, px(32.0f)}}, souls,
               ink::kText, 26.0f);
        drawIcon({{corner.x - width - px(40.0f), corner.y - px(33.0f)}, glm::vec2(px(32.0f))}, "prop_souls");

        if (g.bossIndex() >= 0 && g.bossFight()) {
            const hd::Enemy& boss = g.enemies()[std::size_t(g.bossIndex())];
            const float w = std::min(px(640.0f), screen.x * 0.5f);
            const glm::vec2 at{(screen.x - w) * 0.5f, screen.y - px(46.0f)};
            textIn({{at.x, at.y - px(32.0f)}, {w, px(28.0f)}}, g.rules.stats(boss.kind).name, ink::kText,
                   21.0f, mge::ui::Align::Center, true);
            thinBar({at, {w, px(9.0f)}}, boss.health / boss.maxHealth, m_bossGhost.ghost, kHealth, true);
            statusMarks(boss, {screen.x * 0.5f, at.y - px(30.0f)});
        }

        // The champion's, smaller, while it fights
        if (const int c = g.championIndex();
            c >= 0 && !g.bossFight() && g.enemies()[std::size_t(c)].aggressive()) {
            const hd::Enemy& champion = g.enemies()[std::size_t(c)];
            const float w = std::min(px(420.0f), screen.x * 0.4f);
            const glm::vec2 at{(screen.x - w) * 0.5f, screen.y - px(46.0f)};
            textIn({{at.x, at.y - px(28.0f)}, {w, px(24.0f)}}, hd::championName(g.depth()), ink::kText, 18.0f,
                   mge::ui::Align::Center, true);
            thinBar({at, {w, px(7.0f)}}, champion.health / champion.maxHealth,
                    std::size_t(c) < m_enemyGhosts.size() ? m_enemyGhosts[std::size_t(c)].ghost : 0.0f,
                    glm::vec4(0.95f, 0.65f, 0.1f, 1.0f), true);
        }

        if (m_screen == Screen::Game && !g.player().dead()) {
            std::string prompt;
            switch (g.interaction()) {
            case hd::Game::Interaction::Chest: {
                prompt = "Open";
                float nearest = 1e9f;
                for (const hd::Chest& c : g.chests()) {
                    const float away = glm::distance(c.position, g.player().position());
                    if (c.opened || away >= nearest) continue;
                    nearest = away;
                    prompt = c.kind == hd::ChestKind::Challenge
                                 ? "Take the challenge: no way out until it ends"
                             : c.kind == hd::ChestKind::Cursed ? "Open the cursed chest: two gifts, one curse"
                             : c.kind == hd::ChestKind::Shrine ? "Kneel at the shrine"
                                                               : "Open";
                }
                break;
            }
            case hd::Game::Interaction::Weapon:
                for (const hd::WeaponPickup& w : g.weaponPickups())
                    if (!w.taken && glm::distance(w.position, g.player().position()) < 2.0f)
                        prompt = "Take the " + std::string(hd::weaponDef(w.weapon).name);
                break;
            case hd::Game::Interaction::Armor:
                for (const hd::ArmorPickup& a : g.armorPickups())
                    if (!a.taken && glm::distance(a.position, g.player().position()) < 2.0f)
                        prompt = "Take the " + std::string(hd::armorDef(a.armor).name);
                break;
            case hd::Game::Interaction::Forge: prompt = "The forge"; break;
            case hd::Game::Interaction::Altar: prompt = "The soul altar"; break;
            case hd::Game::Interaction::Merchant: prompt = "Talk to the Peddler"; break;
            case hd::Game::Interaction::Lyra: prompt = "Talk to Archivist Lyra"; break;
            case hd::Game::Interaction::Krag: prompt = "Talk to Forgemaster Krag"; break;
            case hd::Game::Interaction::RoomEvent:
                prompt = hd::roomEventInfo(g.dungeon().events()[std::size_t(g.nearRoomEvent())].kind).prompt;
                break;
            case hd::Game::Interaction::Tablet: prompt = "Read carved tablet"; break;
            case hd::Game::Interaction::Bonfire:
                prompt = g.restedHere() ? "The bonfire (level up)" : "Rest at the bonfire";
                break;
            case hd::Game::Interaction::Descend:
                prompt = "Descend to depth " + std::to_string(g.depth() + 1);
                break;
            case hd::Game::Interaction::None: break;
            }
            if (!prompt.empty())
                hudLine(screen.y - px(150.0f), prompt, "Interact");
            else
                for (const hd::Chest& c : g.chests())
                    if (!c.opened && glm::distance(c.position, g.player().position()) < 2.2f && g.guarded(c))
                        hudLine(screen.y - px(150.0f), "It won't open while its guardian lives", nullptr);
        }
        if (m_messageTimer > 0.0f) hudLine(px(130.0f), m_message, nullptr);
        if (g.lesson() != hd::Lesson::Count && m_screen == Screen::Game && !g.player().dead())
            hudLine(px(88.0f), withKeys(hd::lessonInfo(g.lesson()).goal), nullptr);
    }

    // Top left: health, stamina, what is running, and the relics with their copies
    void HollowDescentApp::heroBars() {
        const hd::Player& p = m_game->player();
        const glm::vec2 at{px(28.0f), px(28.0f)};
        // The bars grow with what they hold, as far as a third of the screen
        const float health = std::min(px(150.0f + p.maxHealth() * 1.4f), m_uiScreen.x * 0.34f);
        const float stamina = std::min(px(120.0f + p.maxStamina() * 1.1f), m_uiScreen.x * 0.3f);
        thinBar({at, {health, px(11.0f)}}, p.health() / p.maxHealth(), m_playerGhost.ghost, kHealth, true);
        thinBar({at + glm::vec2(0.0f, px(20.0f)), {stamina, px(6.0f)}}, p.stamina() / p.maxStamina(), 0.0f,
                kStamina, true);
        std::string effects;
        auto effect = [&](const char* name, float left) {
            if (left > 0.0f)
                effects += std::string(effects.empty() ? "" : "   ") + name + " " +
                           std::to_string(int(std::ceil(left))) + "s";
        };
        effect("Oil", p.oilLeft());
        effect("Ward", p.wardLeft());
        effect("Draught", p.draughtLeft());
        effect("Iron", p.ironLeft());
        effect("Arcane", p.arcaneLeft());
        effect("Shadow", p.shadowBonusLeft());
        if (p.soulLure()) effects += std::string(effects.empty() ? "" : "   ") + "Lure";
        if (p.curse() != hd::Curse::None)
            effects += std::string(effects.empty() ? "" : "   ") +
                       "Cursed: " + std::string(hd::curseInfo(p.curse()).name);
        float y = at.y + px(36.0f);
        if (!effects.empty()) {
            textIn({{at.x, y}, {px(420.0f), px(22.0f)}}, effects, ink::kGold, 17.0f);
            y += px(26.0f);
        }
        constexpr int kPerRow = 10, kShown = 30;
        const std::vector<hd::Relic> relics = p.relics();
        const float side = px(30.0f);
        for (int k = 0; k < std::min(int(relics.size()), kShown); ++k) {
            const mge::ui::Rect cell{{at.x + float(k % kPerRow) * side, y + float(k / kPerRow) * side},
                                     glm::vec2(side - px(2.0f))};
            m_ui.drawRect(cell, {0.0f, 0.0f, 0.0f, 0.4f});
            drawIcon(cell, relicModel(relics[std::size_t(k)]), {1.0f, 1.0f, 1.0f, 0.9f});
            if (const int copies = p.relicCopies(relics[std::size_t(k)]); copies > 1)
                textIn({cell.pos + glm::vec2(0.0f, side * 0.42f), {cell.size.x, side * 0.6f}},
                       std::to_string(copies), ink::kBright, 15.0f, mge::ui::Align::Right);
        }
    }

    // Bottom left: the flask, the consumable on the button and the weapons, each under its key
    void HollowDescentApp::heldItems(const glm::vec2& screen) {
        const hd::Player& p = m_game->player();
        const float side = px(52.0f);
        glm::vec2 at{px(26.0f), screen.y - px(26.0f) - side};
        auto slot = [&](const std::string& icon, const std::string& count, const char* action, bool faded) {
            const mge::ui::Rect r{at, glm::vec2(side)};
            m_ui.drawRect(r, {0.05f, 0.05f, 0.06f, 0.6f});
            m_ui.drawOutline(r, ink::kLine, std::max(1.0f, std::round(m_uiScale)));
            drawIcon(r.shrink(px(4.0f)), icon, {1.0f, 1.0f, 1.0f, faded ? 0.35f : 1.0f});
            if (!count.empty())
                textIn({{r.pos.x, r.max().y - px(22.0f)}, {side - px(4.0f), px(22.0f)}}, count, ink::kBright,
                       19.0f, mge::ui::Align::Right);
            if (action) keyGlyph({r.center().x, r.pos.y - px(15.0f)}, px(23.0f), action, 0.85f);
            at.x += side + px(8.0f);
        };
        auto level = [](int l) { return l > 0 ? "+" + std::to_string(l) : std::string(); };
        slot("prop_hand_flask", std::to_string(p.flasks()), "Flask", p.flasks() == 0);
        if (const hd::Consumable c = p.selectedConsumable(); c != hd::Consumable::Count)
            slot(consumableModel(c), std::to_string(p.consumables(c)), "Item", false);
        // The weapon under its skill's key, dim while there is no stamina for it
        slot(ownWeapon(p.weapon()), level(p.weaponLevel()), "Skill", p.stamina() < p.skillCost());
        if (p.otherWeapon() != hd::WeaponId::Count)
            slot(ownWeapon(p.otherWeapon()), level(p.otherWeaponLevel()), "Swap", true);
    }

    // The FPS / timing overlay (toggled in the settings)
    void HollowDescentApp::perfOverlay() {
        const float fps = 1000.0f / std::max(m_perf.frameMs, 0.01f);
        beginMenu("perf", mge::ui::Anchor::Top, {m_settings.performance > 1 ? 440.0f : 160.0f, 0},
                  mge::ui::Axis::Column, {0, 8}, Panel::Bare);
        mge::ui::TextOptions center;
        center.align = mge::ui::Align::Center;
        if (m_settings.performance == 1) {
            m_ui.label(std::to_string(int(fps + 0.5f)) + " FPS", center);
#ifndef NDEBUG
            m_ui.label("DEBUG BUILD", center);
#endif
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
        m_ui.label("DEBUG BUILD", center);
#endif
        endMenu();
    }

} // namespace hd::app
