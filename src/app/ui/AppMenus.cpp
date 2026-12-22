// Menus and their widgets: title, prologue, class choice, relic choice, pause, settings, death, victory
#include "app/core/App.h"

namespace hd::app {

    // Pixels scaled by the UI size setting (every UI measure goes through this)
    auto HollowDescentApp::px(float v) const -> float {
        return v * m_uiScale;
    }

    // Opens a menu panel at the UI scale, shrunk if it did not fit last time (see endMenu)
    void HollowDescentApp::beginMenu(std::string_view id, mge::ui::Anchor anchor, glm::vec2 size,
                                     mge::ui::Axis axis, glm::vec2 offset) {
        m_menuId = std::string(id);
        const auto it = m_panelFit.find(m_menuId);
        m_menuFit = it == m_panelFit.end() ? 1.0f : it->second;
        const float scale = m_uiScale * m_menuFit;
        m_menuOffset = 2.0f * std::abs(offset.y) * scale; // A centred panel moved down needs it twice
        m_ui.setScale(scale);
        size *= scale;
        size.x = std::min(size.x, m_uiScreen.x - 2.0f * kUiMargin);
        m_ui.beginPanel(id, anchor, size, axis, offset * scale);
        m_ui.spacer(0.0f);
        m_menuTop = m_ui.lastRect().pos.y;
    }

    // Closes the panel; if its content did not fit the screen, the menu is drawn smaller from the next frame
    void HollowDescentApp::endMenu() {
        m_ui.spacer(0.0f);
        const float content = m_ui.lastRect().pos.y - m_menuTop;
        m_ui.endPanel();
        const float scale = m_uiScale * m_menuFit;
        const float needed = content + 2.0f * m_ui.style().padding * scale + m_menuOffset;
        const float natural = needed / std::max(m_menuFit, 0.01f); // Its height at full size
        const float available = m_uiScreen.y - 2.0f * kUiMargin;
        m_panelFit[m_menuId] = std::clamp(available / std::max(natural, 1.0f), 0.35f, 1.0f);
        m_ui.setScale(m_uiScale);
    }

    auto HollowDescentApp::stepper(const char* label, int& index, const std::vector<std::string>& names)
        -> bool {
        const int count = int(names.size());
        const int before = index;
        m_ui.pushId(label);
        m_ui.beginRow();
        m_ui.nextSize(mge::ui::Size::percent(0.38f), mge::ui::Size::autoSize());
        m_ui.label(label);
        m_ui.nextSize(mge::ui::Size::percent(0.12f), mge::ui::Size::autoSize());
        if (m_ui.button("<") && count > 0) index = (index + count - 1) % count;
        m_ui.nextSize(mge::ui::Size::percent(0.38f), mge::ui::Size::autoSize());
        mge::ui::TextOptions center;
        center.align = mge::ui::Align::Center;
        m_ui.label(count > 0 ? names[std::size_t(std::clamp(index, 0, count - 1))] : std::string(), center);
        if (m_ui.button(">") && count > 0) index = (index + 1) % count;
        m_ui.endLayout();
        m_ui.popId();
        return index != before;
    }

    // Window sizes offered in the settings (those that fit the display)
    auto HollowDescentApp::resolutions() const -> std::vector<glm::ivec2> {
        glm::ivec2 usable{1920, 1040};
        if (m_platform) {
            SDL_Rect bounds{};
            if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(m_platform->getWindow().getSDLWindow()),
                                           &bounds))
                usable = {bounds.w, bounds.h};
        }
        constexpr int kTitleBar = 48;
        std::vector<glm::ivec2> sizes;
        for (const glm::ivec2 size :
             {glm::ivec2{960, 540}, glm::ivec2{1280, 720}, glm::ivec2{1366, 768}, glm::ivec2{1600, 900},
              glm::ivec2{1920, 1080}, glm::ivec2{2560, 1440}, glm::ivec2{3200, 1800}, glm::ivec2{3840, 2160}})
            if (size.x <= usable.x && size.y + kTitleBar <= usable.y) sizes.push_back(size);
        if (sizes.empty()) sizes.push_back({960, 540});
        return sizes;
    }

    auto HollowDescentApp::valueSlider(const char* label, float& value, float min, float max, float step,
                                       const std::string& shown) -> bool {
        m_ui.beginRow();
        m_ui.nextSize(mge::ui::Size::percent(0.5f), mge::ui::Size::autoSize());
        m_ui.label(label);
        m_ui.nextSize(mge::ui::Size::percent(0.3f), mge::ui::Size::autoSize());
        const bool changed = m_ui.slider(std::string("##") + label, value, min, max, step);
        mge::ui::TextOptions right;
        right.align = mge::ui::Align::Right;
        right.muted = true;
        m_ui.label(shown, right);
        m_ui.endLayout();
        return changed;
    }

    // Small text helpers for menus: a heading, a percentage, a note, a wrapped paragraph
    void HollowDescentApp::heading(const char* text) {
        mge::ui::TextOptions o;
        o.align = mge::ui::Align::Center;
        o.muted = true;
        m_ui.spacer(px(4.0f));
        m_ui.label(text, o);
    }

    auto HollowDescentApp::percent(float v) -> std::string {
        return std::to_string(int(std::lround(v * 100.0f))) + "%";
    }

    void HollowDescentApp::note(const std::string& text, bool centered) {
        mge::ui::TextOptions o;
        o.wrap = true;
        o.muted = true;
        if (centered) o.align = mge::ui::Align::Center;
        m_ui.label(text, o);
    }

    void HollowDescentApp::wrapped(const std::string& text) {
        mge::ui::TextOptions o;
        o.wrap = true;
        o.align = mge::ui::Align::Center;
        m_ui.label(text, o);
    }

    // Title screen: new run, settings, quit
    void HollowDescentApp::titleMenu() {
        mge::ui::TextOptions center;
        center.align = mge::ui::Align::Center;
        beginMenu("title", mge::ui::Anchor::Center, {420, 0}, mge::ui::Axis::Column, {0, 60});
        center.wrap = true;
        m_ui.label("A soulslike roguelike", center);
        if (m_progress.runs > 0)
            m_ui.label("Runs " + std::to_string(m_progress.runs) + "   Deepest " +
                           std::to_string(m_progress.bestDepth) + "   Victories " +
                           std::to_string(m_progress.victories),
                       center);
        if (m_ui.button("Descend")) {
            m_pickAct = false;
            m_screen = Screen::ClassSelect;
        }
        if (m_ui.button("Codex (" + std::to_string(m_progress.codexCount()) + "/" +
                        std::to_string(hd::lore::kCodexCount) + ")"))
            openCodex(Screen::Title);
        if (m_ui.button("Prologue")) startPrologue(Screen::Title);
        if (m_ui.button("Settings")) {
            m_settingsFromTitle = true;
            m_screen = Screen::Settings;
        }
        if (m_ui.button("Quit")) requestStop();
        endMenu();
    }

    // The prologue's pages of story
    void HollowDescentApp::prologueMenu() {
        beginMenu("prologue", mge::ui::Anchor::Bottom, {420, 0}, mge::ui::Axis::Row, {0, -60});
        const bool last = m_prologueBlock + 1 >= int(hd::lore::kPrologue.size());
        const auto half = mge::ui::Size::percent(last ? 1.0f : 0.5f);
        m_ui.nextSize(half, mge::ui::Size::autoSize());
        if (m_ui.button(last ? "Descend" : "Continue")) {
            if (!m_speech.finished()) {
                m_speech.revealAll();
            } else if (last) {
                endPrologue();
            } else {
                ++m_prologueBlock;
                m_prologueStart = m_clock;
                m_speech.start(std::string(hd::lore::kPrologue[std::size_t(m_prologueBlock)]),
                               VoiceProfile::Narrator);
            }
        }
        m_ui.nextSize(half, mge::ui::Size::autoSize());
        if (!last && m_ui.button("Skip")) endPrologue();
        endMenu();
    }

    // Choosing class, race, sex and starting act, with the hero previewed beside the menu
    void HollowDescentApp::classMenu() {
        mge::ui::TextOptions center;
        center.align = mge::ui::Align::Center;
        beginMenu("classes", mge::ui::Anchor::Center, {620, 0}, mge::ui::Axis::Column,
                  {m_pickAct ? 0.0f : -260.0f, 60});
        if (!m_pickAct) {
            m_ui.label("CHOOSE YOUR CLASS", center);
            m_ui.beginRow();
            m_ui.nextSize(mge::ui::Size::percent(0.5f), mge::ui::Size::autoSize());
            if (m_ui.button(std::string("Race: ") + std::string(hd::raceDef(m_look.race).name)))
                m_look.race = Race((int(m_look.race) + 1) % hd::kRaceCount);
            m_ui.nextSize(mge::ui::Size::percent(0.5f), mge::ui::Size::autoSize());
            if (m_ui.button(m_look.female ? "Body: female" : "Body: male")) m_look.female = !m_look.female;
            m_ui.endLayout();
            const hd::lore::People& people = hd::lore::people(m_look.race);
            m_ui.label(std::string(people.title), center);
            note(std::string(people.motive), true);
            note(std::string(hd::raceDef(m_look.race).description), true);
            for (int c = 0; c < hd::kClassCount; ++c) {
                const auto pc = hd::PlayerClass(c);
                const hd::ClassDef& def = hd::classDef(pc);
                const bool unlocked = m_unlockAll || m_progress.classUnlocked(pc);
                m_ui.pushId(def.name);
                const bool pressed = m_ui.button(unlocked ? std::string(def.name) : std::string("Locked"));
                if (unlocked && (m_ui.lastHovered() || m_ui.lastFocused())) m_previewClass = pc;
                if (pressed) {
                    if (!unlocked) {
                        play(m_sndClick, 0.3f);
                    } else {
                        m_class = pc;
                        if (actsUnlocked() > 1)
                            m_pickAct = true;
                        else
                            newRun(pc, 0);
                    }
                }
                note(unlocked ? std::string(def.description) + " " + std::string(def.trait)
                              : hd::Progress::unlockHint(pc),
                     true);
                m_ui.popId();
            }
        } else {
            m_ui.label("WHERE DO YOU BEGIN?", center);
            for (int a = 0; a < actsUnlocked(); ++a) {
                if (m_ui.button(std::string("Act ") + romanAct(a) + "  -  " +
                                actName(hd::firstDepthOfAct(a))))
                    newRun(m_class, a);
                if (a > 0) note("Starts with " + std::to_string(2 * a) + " relic picks", true);
            }
        }
        if (m_ui.button("Back") || m_ui.backPressed()) {
            if (m_pickAct)
                m_pickAct = false;
            else
                m_screen = Screen::Title;
        }
        endMenu();
    }

    // The choice of three (relics, a tempering, consumables) after a chest or a boss
    void HollowDescentApp::relicMenu() {
        hd::Game& g = *m_game;
        if (!g.choosingRelic()) {
            resume();
            return;
        }
        mge::ui::TextOptions center;
        center.align = mge::ui::Align::Center;
        // Low on the screen: the relics on offer float above it, over the hero
        beginMenu("relic", mge::ui::Anchor::Bottom, {640, 0}, mge::ui::Axis::Column, {0, -40});
        m_ui.label("CHOOSE ONE", center);
        const std::array<hd::Offer, 3> choice = g.relicChoice();
        int hovered = -1;
        for (int i = 0; i < 3; ++i) {
            const hd::Offer offer = choice[std::size_t(i)];
            const hd::Relic r = offer.relic;
            std::string label = "A pile of souls", description = amount(80 * g.depth()) + " souls";
            if (offer.kind == hd::OfferKind::Consumable) {
                const hd::ConsumableInfo info = hd::consumableInfo(offer.item);
                label = std::string(info.name) + " x" + std::to_string(offer.count);
                description = info.description;
                if (const int have = g.player().consumables(offer.item); have > 0)
                    description += " (have " + std::to_string(have) + ")";
            } else if (offer.kind == hd::OfferKind::WeaponUpgrade) {
                const std::string weapon(g.player().weaponDef().name);
                label = "Temper the " + weapon;
                description =
                    "Your " + weapon + " becomes +" + std::to_string(g.player().weaponLevel() + 1) + ", free";
            } else if (offer.kind == hd::OfferKind::Relic) {
                const hd::RelicInfo info = hd::relicInfo(r);
                label = std::string(info.name) + " (" + rarityName(info.rarity) + ")";
                description = info.description;
                if (const int copies = g.player().relicCopies(r); copies > 0)
                    description += " (have " + std::to_string(copies) +
                                   (info.kind == hd::RelicKind::Softcap ? ", each adds less)" : ")");
            }
            m_ui.pushId(std::to_string(i));
            if (m_ui.button(label)) {
                g.chooseRelic(i);
                for (const hd::Event& e : g.events()) onEvent(e);
                g.events().clear();
            }
            if (m_ui.lastHovered() || m_ui.lastFocused()) hovered = i;
            note(description, true);
            m_ui.popId();
        }
        if (m_ui.button("Leave it")) g.chooseRelic(-1);
        endMenu();
        m_relicHover = hovered;
        if (!g.choosingRelic()) resume();
    }

    // Pause: resume, inventory, settings, abandon the run
    void HollowDescentApp::pauseMenu() {
        beginMenu("pause", mge::ui::Anchor::Center, {300, 0});
        mge::ui::TextOptions title;
        title.align = mge::ui::Align::Center;
        m_ui.label("PAUSED", title);
        if (m_ui.button("Resume")) resume();
        if (m_ui.button("Codex (" + std::to_string(m_progress.codexCount()) + "/" +
                        std::to_string(hd::lore::kCodexCount) + ")"))
            openCodex(Screen::Pause);
        if (m_ui.button("Settings")) {
            m_settingsFromTitle = false;
            m_screen = Screen::Settings;
        }
        if (m_ui.button("Abandon run")) {
            m_progress.totalKills += m_game->kills();
            saveProgress();
            clearFloor();
            for (hd::Attachment& a : m_playerGear) hd::Actor::detach(m_registry, a);
            m_playerGear.clear();
            m_player.destroy(m_registry);
            m_game.reset();
            m_screen = Screen::Title;
        }
        if (m_ui.button("Quit")) requestStop();
        endMenu();
    }

    void HollowDescentApp::startDialogue(hd::lore::Dialogue dialogue, VoiceProfile voice, Screen returnTo) {
        m_dialogue = std::move(dialogue);
        m_dialogueVoice = voice;
        m_dialoguePage = 0;
        m_dialogueReturn = returnTo;
        if (m_dialogue.codexUnlock >= 0 && m_progress.unlockCodex(m_dialogue.codexUnlock)) {
            showMessage("Codex updated: " +
                            std::string(hd::lore::kCodex[std::size_t(m_dialogue.codexUnlock)].title),
                        3.5f);
            saveProgress();
        }
        if (!m_dialogue.pages.empty()) m_speech.start(std::string(m_dialogue.pages[0].text), m_dialogueVoice);
        m_screen = Screen::Dialogue;
        m_platform->setCursorLocked(false);
    }

    void HollowDescentApp::dialogueMenu() {
        if (m_dialogue.pages.empty()) {
            m_screen = m_dialogueReturn;
            if (m_screen == Screen::Game) resume();
            return;
        }
        const int idx = std::clamp(m_dialoguePage, 0, int(m_dialogue.pages.size()) - 1);
        const hd::lore::DialoguePage& page = m_dialogue.pages[std::size_t(idx)];
        const bool last = idx + 1 >= int(m_dialogue.pages.size());
        beginMenu("dialogue", mge::ui::Anchor::Bottom, {820, 0}, mge::ui::Axis::Column, {0, -40});
        m_ui.label(std::string(page.speaker));
        mge::ui::TextOptions body;
        body.wrap = true;
        m_ui.label(std::string(m_speech.visible()), body);
        m_ui.beginRow();
        m_ui.nextSize(mge::ui::Size::percent(last ? 1.0f : 0.65f), mge::ui::Size::autoSize());
        if (m_ui.button(m_speech.finished() ? (last ? "Close" : "Continue") : "Reveal")) {
            if (!m_speech.finished()) {
                m_speech.revealAll();
            } else if (last) {
                m_speech.clear();
                m_screen = m_dialogueReturn;
                if (m_screen == Screen::Game) resume();
            } else {
                ++m_dialoguePage;
                m_speech.start(std::string(m_dialogue.pages[std::size_t(m_dialoguePage)].text),
                               m_dialogueVoice);
            }
        }
        if (!last) {
            m_ui.nextSize(mge::ui::Size::percent(0.35f), mge::ui::Size::autoSize());
            if (m_ui.button("Leave")) {
                m_speech.clear();
                m_screen = m_dialogueReturn;
                if (m_screen == Screen::Game) resume();
            }
        }
        m_ui.endLayout();
        endMenu();
    }

    void HollowDescentApp::openCodex(Screen from) {
        m_codexFrom = from;
        m_screen = Screen::Codex;
        m_platform->setCursorLocked(false);
    }

    void HollowDescentApp::codexMenu() {
        beginMenu("codex", mge::ui::Anchor::Center, {820, 0}, mge::ui::Axis::Column, {0, 0});
        mge::ui::TextOptions center;
        center.align = mge::ui::Align::Center;
        m_ui.label("CODEX (" + std::to_string(m_progress.codexCount()) + "/" +
                       std::to_string(hd::lore::kCodexCount) + ")",
                   center);
        m_ui.beginScroll("codex_entries", 460.0f);
        for (int i = 0; i < hd::lore::kCodexCount; ++i) {
            const hd::lore::CodexEntry& entry = hd::lore::kCodex[std::size_t(i)];
            const bool unlocked = m_unlockAll || m_progress.hasCodex(i);
            heading(unlocked ? std::string(entry.title).c_str() : "???");
            if (unlocked) {
                note("[" + std::string(entry.category) + "] " + std::string(entry.text));
            } else {
                note("Explore tablets and speak with travellers in the abyss.");
            }
        }
        m_ui.endScroll();
        if (m_ui.button("Back") || m_ui.backPressed()) m_screen = m_codexFrom;
        endMenu();
    }

    // Settings tabs: graphics, display, audio, controls, interface (saved to settings.cfg)
    void HollowDescentApp::settingsMenu() {
        hd::Settings& st = m_settings;
        beginMenu("settings", mge::ui::Anchor::Center, {900, 0});
        mge::ui::TextOptions title;
        title.align = mge::ui::Align::Center;
        m_ui.label("SETTINGS", title);
        // Tabs: the open one is marked and does nothing
        static constexpr const char* kTabs[] = {"General", "Graphics", "Advanced"};
        m_ui.beginRow();
        for (int t = 0; t < 3; ++t) {
            m_ui.nextSize(mge::ui::Size::percent(0.33f), mge::ui::Size::autoSize());
            const std::string name = t == m_settingsTab ? std::string("- ") + kTabs[t] + " -" : kTabs[t];
            if (m_ui.button(name + "##tab" + std::to_string(t))) m_settingsTab = t;
        }
        m_ui.endLayout();
        bool graphics = false;
        m_ui.beginRow();
        m_ui.beginColumn(mge::ui::Size::percent(0.5f));
        if (m_settingsTab == 0) {
            heading("DISPLAY");
            graphics |= m_ui.toggle("Fullscreen", st.fullscreen);
            graphics |= m_ui.toggle("VSync", st.vsync);
            {
                std::vector<std::string> caps;
                int cap = 0;
                for (std::size_t i = 0; i < hd::kFrameCaps.size(); ++i) {
                    caps.push_back(hd::kFrameCaps[i] > 0 ? std::to_string(hd::kFrameCaps[i]) : "Unlimited");
                    if (hd::kFrameCaps[i] == st.maxFps) cap = int(i);
                }
                if (stepper("Max FPS", cap, caps)) {
                    st.maxFps = hd::kFrameCaps[std::size_t(cap)];
                    graphics = true;
                }
            }
            graphics |= resolutionStepper();
            std::vector<std::string> sizes;
            for (const UiSize& size : kUiSizes) sizes.emplace_back(size.name);
            stepper("UI size", st.uiSize, sizes);
            m_ui.endLayout();
            m_ui.beginColumn(mge::ui::Size::percent(0.5f));
            heading("CONTROLS");
            valueSlider("Sensitivity", st.sensitivity, 0.03f, 0.5f, 0.01f, percent(st.sensitivity / 0.15f));
            m_ui.toggle("Invert Y", st.invertY);
            valueSlider("Camera shake", st.cameraShake, 0.0f, 1.0f, 0.1f, percent(st.cameraShake));
            heading("AUDIO");
            if (valueSlider("Volume", st.volume, 0.0f, 1.0f, 0.05f, percent(st.volume)) && m_audio)
                m_audio->setMasterVolume(st.volume);
        } else if (m_settingsTab == 1) {
            heading("QUALITY");
            // Low..Ultra; Custom shows when the values match none (picking moves to a preset)
            std::vector<std::string> names;
            for (int q = 0; q <= hd::kQualityPresets; ++q)
                names.emplace_back(hd::qualityName(hd::Quality(q)));
            int quality = int(st.quality());
            if (stepper("Preset", quality, names)) {
                if (quality == int(hd::Quality::Custom)) quality = 0; // Wraps past Custom
                st.applyQuality(hd::Quality(quality));
                graphics = true;
            }
            graphics |=
                valueSlider("Render scale", st.renderScale, 0.5f, 1.0f, 0.05f, percent(st.renderScale));
            graphics |= valueSlider("Brightness", st.brightness, 0.5f, 1.8f, 0.05f, percent(st.brightness));
            graphics |= valueSlider("Visibility", st.visibility, 0.0f, 1.0f, 0.05f, percent(st.visibility));
            heading("MONITORING");
            static const std::vector<std::string> kPerf{"Off", "FPS", "Detailed"};
            stepper("Overlay", st.performance, kPerf);
            m_ui.endLayout();
            m_ui.beginColumn(mge::ui::Size::percent(0.5f));
            heading("EFFECTS");
            graphics |= m_ui.toggle("Shadows", st.shadows);
            graphics |= m_ui.toggle("Bloom", st.bloom);
            graphics |= m_ui.toggle("Anti-aliasing", st.antiAliasing);
            graphics |= m_ui.toggle("Vignette", st.vignette);
        } else {
            heading("SHADOWS");
            static const std::vector<std::string> kShadowSizes{"1024", "2048", "4096"};
            int size = st.shadowResolution <= 1024 ? 0 : st.shadowResolution <= 2048 ? 1 : 2;
            if (stepper("Detail", size, kShadowSizes)) {
                st.shadowResolution = 1024 << size;
                graphics = true;
            }
            static const std::vector<std::string> kCascades{"1", "2", "3", "4"};
            int cascades = st.shadowCascades - 1;
            if (stepper("Cascades", cascades, kCascades)) {
                st.shadowCascades = cascades + 1;
                graphics = true;
            }
            graphics |= valueSlider("Distance", st.shadowDistance, 15.0f, 80.0f, 5.0f,
                                    decimal(st.shadowDistance, 0) + " m");
            heading("CAMERA");
            valueSlider("Field of view", st.fieldOfView, 45.0f, 80.0f, 1.0f, decimal(st.fieldOfView, 0));
            m_ui.endLayout();
            m_ui.beginColumn(mge::ui::Size::percent(0.5f));
            heading("POST-PROCESSING");
            graphics |=
                valueSlider("Bloom", st.bloomIntensity, 0.0f, 1.5f, 0.05f, decimal(st.bloomIntensity, 2));
            graphics |= valueSlider("Bloom from", st.bloomThreshold, 0.5f, 2.0f, 0.05f,
                                    decimal(st.bloomThreshold, 2));
            graphics |= valueSlider("Contrast", st.contrast, 0.8f, 1.4f, 0.01f, decimal(st.contrast, 2));
            graphics |= valueSlider("Saturation", st.saturation, 0.0f, 1.5f, 0.05f, percent(st.saturation));
            graphics |= valueSlider("Warmth", st.warmth, -0.5f, 0.5f, 0.01f, decimal(st.warmth, 2));
            graphics |=
                valueSlider("Vignette", st.vignetteStrength, 0.0f, 1.0f, 0.05f, percent(st.vignetteStrength));
        }
        m_ui.endLayout();
        m_ui.endLayout();
        if (m_settingsTab == 2 && m_ui.button("Reset advanced")) {
            st.resetAdvanced();
            graphics = true;
        }
        if (graphics) applyGraphics();
        if (m_ui.button("Back") || m_ui.backPressed()) {
            if (!m_headless) st.save(m_settingsFile);
            m_screen = m_settingsFromTitle ? Screen::Title : Screen::Pause;
        }
        endMenu();
    }

    // The resolution picker; true when it changed
    auto HollowDescentApp::resolutionStepper() -> bool {
        if (m_settings.fullscreen) { // Always the monitor's own size
            int only = 0;
            stepper("Resolution", only, {"Desktop"});
            return false;
        }
        const std::vector<glm::ivec2> sizes = resolutions();
        std::vector<std::string> names;
        int current = -1;
        for (std::size_t i = 0; i < sizes.size(); ++i) {
            names.push_back(std::to_string(sizes[i].x) + "x" + std::to_string(sizes[i].y));
            if (sizes[i] == m_settings.resolution) current = int(i);
        }
        const bool custom = current < 0;
        if (custom) {
            names.insert(names.begin(),
                         std::to_string(int(m_uiScreen.x)) + "x" + std::to_string(int(m_uiScreen.y)));
            current = 0;
        }
        if (!stepper("Resolution", current, names) || (custom && current == 0)) return false;
        m_settings.resolution = sizes[std::size_t(custom ? current - 1 : current)];
        return true;
    }

    // Big numbers kept short for the UI (12.3k, 4.5M)
    auto HollowDescentApp::amount(long long n) -> std::string {
        char text[32];
        const long long a = n < 0 ? -n : n;
        if (a < 10'000) {
            std::snprintf(text, sizeof(text), "%lld", n);
            std::string s = text; // Thousands separator
            const std::size_t digits = s.size() - (n < 0 ? 1 : 0);
            if (digits > 3) s.insert(s.size() - 3, ",");
            return s;
        }
        if (a < 100'000)
            std::snprintf(text, sizeof(text), "%.1fk", double(n) / 1e3);
        else if (a < 1'000'000)
            std::snprintf(text, sizeof(text), "%lldk", n / 1000);
        else if (a < 100'000'000)
            std::snprintf(text, sizeof(text), "%.1fM", double(n) / 1e6);
        else
            std::snprintf(text, sizeof(text), "%lldM", n / 1'000'000);
        return text;
    }

    // A number with a fixed count of decimals
    auto HollowDescentApp::decimal(float v, int places) -> std::string {
        char text[32];
        std::snprintf(text, sizeof(text), "%.*f", places, double(v));
        return text;
    }

    // Applies the graphics settings to the renderers (shadows, post-processing, window, vsync)
    void HollowDescentApp::applyGraphics() {
        const hd::Settings& st = m_settings;
        if (m_post) {
            mge::PostSettings post;
            post.renderScale = st.renderScale;
            post.bloom = st.bloom;
            post.bloomThreshold = st.bloomThreshold;
            post.bloomIntensity = st.bloomIntensity;
            post.tonemap = mge::Tonemap::Aces;
            post.exposure = st.brightness;
            post.colorGrading = true;
            post.grade.contrast = st.contrast;
            post.grade.saturation = st.saturation;
            post.grade.temperature = st.warmth;
            post.vignette = st.vignette ? st.vignetteStrength : 0.0f;
            post.fxaa = st.antiAliasing;
            post.dither = false;
            m_post->setSettings(post);
        }
        if (m_shadows) {
            mge::ShadowSettings shadows = m_shadows->settings();
            shadows.resolution = std::uint32_t(st.shadowResolution);
            shadows.cascadeCount = st.shadowCascades;
            shadows.maxDistance = st.shadowDistance;
            m_shadows->setSettings(shadows);
        }
        const bool vsync = st.vsync && !m_bench; // The benchmark runs as fast as it can
        if (m_gpu && m_gpu->vsync() != vsync) m_gpu->setVsync(vsync);
        setMaxFps(m_bench ? 0.0 : double(st.maxFps)); // The frame rate cap (the engine's loop waits it out)
        if (m_platform && !m_headless) {
            // Fullscreen is borderless at the monitor's own size (changing the monitor's mode shuffles
            // windows between monitors); the resolution sizes the window, centred on its own monitor
            SDL_Window* window = m_platform->getWindow().getSDLWindow();
            const SDL_DisplayID display = SDL_GetDisplayForWindow(window);
            if (st.fullscreen != m_appliedFullscreen) {
                SDL_SetWindowFullscreenMode(window, nullptr);
                SDL_SetWindowFullscreen(window, st.fullscreen);
                m_appliedFullscreen = st.fullscreen;
                m_appliedResolution = {0, 0}; // Back in a window: size it again
            }
            if (!st.fullscreen && st.resolution.x > 0 && st.resolution != m_appliedResolution) {
                // A saved size that doesn't fit this monitor becomes the largest one that does
                const std::vector<glm::ivec2> sizes = resolutions();
                if (std::find(sizes.begin(), sizes.end(), st.resolution) == sizes.end()) {
                    glm::ivec2 fit = sizes.front();
                    for (const glm::ivec2 size : sizes)
                        if (size.x <= st.resolution.x && size.y <= st.resolution.y) fit = size;
                    m_settings.resolution = fit;
                }
                SDL_SetWindowSize(window, st.resolution.x, st.resolution.y);
                // Wayland doesn't let a window place itself: the compositor keeps it where it is
                const char* driver = SDL_GetCurrentVideoDriver();
                if (!driver || std::string_view(driver) != "wayland")
                    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED_DISPLAY(display),
                                          SDL_WINDOWPOS_CENTERED_DISPLAY(display));
                m_appliedResolution = st.resolution;
            }
        }
    }

    // "You died": the run's summary, back to the title
    void HollowDescentApp::deathMenu() {
        beginMenu("dead", mge::ui::Anchor::Center, {420, 0}, mge::ui::Axis::Column, {0, 140});
        mge::ui::TextOptions center;
        center.align = mge::ui::Align::Center;
        wrapped("Fell at depth " + std::to_string(m_game->depth()) + "  -  " +
                std::to_string(m_game->kills()) + " kills");
        if (m_ui.button("Descend again")) {
            m_pickAct = false;
            m_screen = Screen::ClassSelect;
        }
        if (m_ui.button("Title")) m_screen = Screen::Title;
        endMenu();
    }

    // The end of the descent
    void HollowDescentApp::victoryMenu() {
        beginMenu("victory", mge::ui::Anchor::Center, {420, 0}, mge::ui::Axis::Column, {0, 140});
        mge::ui::TextOptions center;
        center.align = mge::ui::Align::Center;
        wrapped("The Hollow Heart is still. " + std::to_string(m_game->kills()) + " kills");
        if (m_ui.button("A new descent")) {
            m_pickAct = false;
            m_screen = Screen::ClassSelect;
        }
        if (m_ui.button("Title")) m_screen = Screen::Title;
        endMenu();
    }

} // namespace hd::app
