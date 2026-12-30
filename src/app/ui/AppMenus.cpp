// The menus outside the fight: title, prologue, class choice, the choice of three, pause, dialogue, codex,
// death and victory. Their widgets are in AppWidgets.cpp, the settings in AppSettingsMenu.cpp
#include "app/core/App.h"

namespace hd::app {

    using mge::ui::Align;
    using mge::ui::Anchor;
    using mge::ui::Axis;
    using mge::ui::Rect;
    using mge::ui::Size;

    // Title screen, at the left of the world behind it (openTitle): new run, codex, settings, quit
    void HollowDescentApp::titleMenu() {
        const float x = 90.0f;
        beginMenu("title", Anchor::TopLeft, {300, 0}, Axis::Column, {x, 230});
        if (option("Descend")) {
            m_pickAct = false;
            m_screen = Screen::ClassSelect;
        }
        RowLook codex;
        codex.value = std::to_string(m_progress.codexCount()) + "/" + std::to_string(hd::lore::kCodexCount);
        codex.valueColour = ink::kMuted;
        if (row("Codex", codex).pressed) openCodex(Screen::Title);
        if (option("Prologue")) startPrologue(Screen::Title);
        if (option("Settings")) {
            m_settingsFromTitle = true;
            m_screen = Screen::Settings;
        }
        if (option("Quit")) requestStop();
        endMenu();
        textIn({{px(x), px(118.0f)}, {m_uiScreen.x - px(2.0f * x), px(80.0f)}}, "Hollow Descent", ink::kGold,
               66.0f, Align::Left, true);
        if (!m_crashNotice.empty())
            textIn({{px(x + 4.0f), m_uiScreen.y - px(88.0f)}, {m_uiScreen.x - px(2.0f * x), px(24.0f)}},
                   m_crashNotice, ink::kWarning, kNoteSize);
        if (m_progress.runs > 0)
            textIn({{px(x + 4.0f), m_uiScreen.y - px(60.0f)}, {px(600.0f), px(24.0f)}},
                   "Runs " + std::to_string(m_progress.runs) + "  ·  Deepest " +
                       std::to_string(m_progress.bestDepth) + "  ·  Victories " +
                       std::to_string(m_progress.victories) +
                       (m_progress.bestDescent > 0
                            ? "  ·  Highest descent " + std::to_string(m_progress.bestDescent)
                            : ""),
                   ink::kMuted, kNoteSize);
    }

    // The prologue's buttons (its text is drawn by drawUi): next block, or skip it all
    void HollowDescentApp::prologueMenu() {
        beginMenu("prologue", Anchor::Bottom, {420, 0}, Axis::Column, {0, -60}, Panel::Bare);
        const bool last = m_prologueBlock + 1 >= int(hd::lore::kPrologue.size());
        const int picked = optionsRow(last ? std::vector<std::string>{"Descend"}
                                           : std::vector<std::string>{"Continue", "Skip"});
        endMenu();
        if (picked == 1) {
            endPrologue();
        } else if (picked == 0) {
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
    }

    // Choosing class, race, sex and starting act, with the hero previewed beside the menu
    void HollowDescentApp::classMenu() {
        if (m_pickAct) {
            beginMenu("acts", Anchor::Center, {520, 0});
            menuTitle("Where do you begin?");
            for (int a = 0; a < actsUnlocked(); ++a) {
                RowLook look;
                look.note = a > 0 ? "Starts with " + std::to_string(2 * a) + " relic picks" : "From the top";
                if (row(std::string("Act ") + romanAct(a) + "  ·  " + actName(hd::firstDepthOfAct(a)), look)
                        .pressed)
                    newRun(m_class, a);
            }
            if (option("Back") || backPressed()) m_pickAct = false;
            endMenu();
            return;
        }
        beginMenu("classes", Anchor::Left, {500, 0}, Axis::Column, {70, 0});
        menuTitle("Who descends?");
        std::string title, text, more;
        for (int c = 0; c < hd::kClassCount; ++c) {
            const auto pc = hd::PlayerClass(c);
            const hd::ClassDef& def = hd::classDef(pc);
            const bool unlocked = m_unlockAll || m_progress.classUnlocked(pc);
            RowLook look;
            look.id = "class" + std::to_string(c);
            look.enabled = unlocked;
            look.icon = ownWeapon(def.weapon);
            look.height = 42.0f;
            look.marked = unlocked && pc == m_previewClass;
            const Hit h = row(unlocked ? std::string(def.name) : std::string("Locked"), look);
            if (h.chosen && unlocked) m_previewClass = pc;
            if (h.chosen && !unlocked) {
                title = "Locked";
                text = hd::Progress::unlockHint(pc);
            }
            if (!h.pressed) continue;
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
        m_ui.spacer(4.0f);
        std::vector<std::string> races;
        for (int r = 0; r < hd::kRaceCount; ++r) races.emplace_back(hd::raceDef(Race(r)).name);
        int race = int(m_look.race), body = m_look.female ? 1 : 0;
        m_help.clear();
        stepper("Race", race, races, "race");
        const bool aboutRace = !m_help.empty();
        stepper("Body", body, {"Male", "Female"});
        const int open = m_unlockAll ? hd::kDescentLevels : m_progress.descentUnlocked;
        bool aboutDescent = false;
        if (open > 0) { // The levels opened by winning
            std::vector<std::string> levels;
            for (int d = 0; d <= open; ++d)
                levels.push_back(d == 0 ? "The first"
                                        : std::to_string(d) + "  " + std::string(hd::descentInfo(d).name));
            m_help.clear();
            stepper("Descent", m_descent, levels, "descent");
            aboutDescent = !m_help.empty();
        }
        // The seed: random, or the one copied from the end of someone's run
        RowLook seed;
        seed.id = "seed";
        seed.height = 36.0f;
        seed.value = m_chosenSeed ? std::to_string(*m_chosenSeed) : "Random";
        const Hit onSeed = row("Seed", seed);
        if (onSeed.pressed) m_chosenSeed = m_chosenSeed ? std::nullopt : copiedSeed();
        m_look.race = Race(race);
        m_look.female = body == 1;
        if (onSeed.chosen) {
            title = "Seed";
            text = m_chosenSeed ? "The same abyss as whoever gave you this number"
                                : "Copy a run's seed, then choose this to play the same abyss";
        } else if (aboutDescent) {
            title = hd::descentInfo(m_descent).name;
            text = hd::descentInfo(m_descent).description;
            more = m_descent > 1    ? "And every rule of the levels before it"
                   : m_descent == 0 ? "Each victory opens a harder one"
                                    : "";
        } else if (aboutRace) {
            const hd::lore::People& people = hd::lore::people(m_look.race);
            title = people.title;
            text = people.motive;
            more = hd::raceDef(m_look.race).description;
        } else if (title.empty()) {
            const hd::ClassDef& def = hd::classDef(m_previewClass);
            title = def.name;
            text = def.description;
            more = def.trait;
        }
        // What is chosen, in a space of its own so the rows never move
        const float s = m_ui.scale();
        const Rect about = m_ui.allocate({0.0f, 128.0f * s});
        textIn({about.pos + glm::vec2(0.0f, 4.0f * s), {about.size.x, 26.0f * s}}, title, ink::kGold, 19.0f,
               Align::Center, true);
        const float used = paragraph({about.pos + glm::vec2(0.0f, 32.0f * s), about.size}, text, ink::kText,
                                     17.0f, Align::Center);
        paragraph({about.pos + glm::vec2(0.0f, 36.0f * s + used), about.size}, more, ink::kMuted, 17.0f,
                  Align::Center);
        if (option("Back") || backPressed()) openTitle();
        endMenu();
    }

    // One of the cards of a choice: the model, its name, its rarity and what it does
    auto HollowDescentApp::card(const std::string& id, const std::string& icon, const std::string& name,
                                const std::string& kind, const glm::vec4& kindColour, const std::string& text)
        -> Hit {
        const float s = m_ui.scale();
        const Hit h = hit(id, 330.0f, Size::fixed(248.0f));
        m_ui.drawNineSlice(h.rect, m_skin.slabSlice(h.chosen), glm::vec4(1.0f));
        const float side = (h.chosen ? 132.0f : 120.0f) * s;
        drawIcon({{h.rect.center().x - side * 0.5f, h.rect.pos.y + 86.0f * s - side * 0.5f}, glm::vec2(side)},
                 icon);
        const Rect inner{h.rect.pos + glm::vec2(20.0f * s, 0.0f), h.rect.size - glm::vec2(40.0f * s, 0.0f)};
        textIn({{inner.pos.x, inner.pos.y + 160.0f * s}, {inner.size.x, 28.0f * s}}, name,
               h.chosen ? ink::kBright : ink::kGold, 20.0f, Align::Center, true);
        textIn({{inner.pos.x, inner.pos.y + 187.0f * s}, {inner.size.x, 20.0f * s}}, kind, kindColour,
               kNoteSize, Align::Center);
        paragraph({{inner.pos.x, inner.pos.y + 216.0f * s}, inner.size}, text, ink::kText, 18.0f,
                  Align::Center);
        return h;
    }

    // The choice of three (relics, a tempering, consumables) after a chest or a boss
    void HollowDescentApp::relicMenu() {
        hd::Game& g = *m_game;
        if (!g.choosingRelic()) {
            resume();
            return;
        }
        constexpr float kWidth = 3.0f * 248.0f + 2.0f * 20.0f;
        beginMenu("relic", Anchor::Center, {kWidth, 0}, Axis::Column, {0, 0}, Panel::Bare);
        textIn(m_ui.allocate({0.0f, 60.0f * m_ui.scale()}), "Choose one", ink::kGold, 34.0f, Align::Center,
               true);
        const std::array<hd::Offer, 3> choice = g.relicChoice();
        int picked = -2;
        m_ui.style().spacing = 20.0f;
        m_ui.beginRow();
        for (int i = 0; i < 3; ++i) {
            const hd::Offer offer = choice[std::size_t(i)];
            auto [name, text] = offerText(offer);
            std::string kind;
            glm::vec4 colour = ink::kMuted;
            if (offer.kind == hd::OfferKind::Relic) {
                const hd::Rarity rarity = hd::relicInfo(offer.relic).rarity;
                kind = rarityName(rarity);
                if (rarity == hd::Rarity::Rare) colour = ink::kRare;
                if (rarity == hd::Rarity::Cursed) colour = ink::kCursed;
                if (const hd::Relic made = g.player().completes(offer.relic); made != hd::Relic::Count) {
                    kind = "Makes " + std::string(hd::relicInfo(made).name);
                    colour = ink::kGold;
                }
            } else if (offer.kind == hd::OfferKind::Pact) {
                kind = "Pact, for the whole run";
                colour = ink::kCursed;
            } else if (offer.kind == hd::OfferKind::Consumable) {
                kind = "Consumable";
            } else if (offer.kind == hd::OfferKind::WeaponUpgrade) {
                kind = "Tempering";
            } else if (offer.kind == hd::OfferKind::Souls) {
                name = "A pile of souls";
                text = amount(80 * g.depth()) + " souls";
                kind = "Souls";
            }
            if (card("card" + std::to_string(i), offerModel(offer), name, kind, colour, text).pressed)
                picked = i;
        }
        m_ui.endLayout();
        m_ui.style().spacing = 5.0f;
        m_ui.spacer(10.0f);
        m_ui.beginRow();
        m_ui.spacer((kWidth - 230.0f) * 0.5f);
        RowLook leave;
        leave.centred = true;
        leave.width = Size::fixed(220.0f);
        if (row("Leave it", leave).pressed) picked = -1;
        m_ui.endLayout();
        endMenu();
        if (picked > -2) {
            g.chooseRelic(picked);
            for (const hd::Event& e : g.events()) onEvent(e);
            g.events().clear();
        }
        if (!g.choosingRelic()) resume();
    }

    // Pause: resume, codex, settings, abandon the run
    void HollowDescentApp::pauseMenu() {
        beginMenu("pause", Anchor::Center, {340, 0});
        menuTitle("Paused");
        if (option("Resume") || backPressed()) resume();
        if (option("Codex")) openCodex(Screen::Pause);
        if (option("Settings")) {
            m_settingsFromTitle = false;
            m_screen = Screen::Settings;
        }
        const bool abandon = option("Abandon run");
        if (option("Quit")) requestStop();
        endMenu();
        if (abandon) {
            m_progress.totalKills += m_game->kills();
            saveProgress();
            openTitle();
        }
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

    // Someone speaks (or a tablet does): the slab at the bottom, its text typed out
    void HollowDescentApp::dialogueMenu() {
        auto leave = [&] {
            m_speech.clear();
            m_screen = m_dialogueReturn;
            if (m_screen == Screen::Game) resume();
        };
        if (m_dialogue.pages.empty()) {
            leave();
            return;
        }
        const int idx = std::clamp(m_dialoguePage, 0, int(m_dialogue.pages.size()) - 1);
        const hd::lore::DialoguePage& page = m_dialogue.pages[std::size_t(idx)];
        const bool last = idx + 1 >= int(m_dialogue.pages.size());
        beginMenu("dialogue", Anchor::Bottom, {860, 0}, Axis::Column, {0, -40});
        const float s = m_ui.scale();
        textIn(m_ui.allocate({0.0f, 30.0f * s}), page.speaker, ink::kGold, 22.0f, Align::Left, true);
        // As tall as the whole page from the start, so the slab doesn't grow while it is typed
        const auto lines = mge::ui::wrapText(m_skin.body.font, page.text, m_menuWidth,
                                             readable(kBodySize) * s / m_skin.body.font.size());
        const Rect r = m_ui.allocate({0.0f, (float(lines.size()) * readable(kBodySize) * 1.22f + 10.0f) * s});
        paragraph(r, m_speech.visible(), ink::kText, kBodySize);
        const std::string next = m_speech.finished() ? (last ? "Close" : "Continue") : "Reveal";
        const int picked =
            optionsRow(last ? std::vector<std::string>{next} : std::vector<std::string>{next, "Leave"});
        endMenu();
        if (picked == 1 || backPressed()) {
            leave();
        } else if (picked == 0) {
            if (!m_speech.finished()) {
                m_speech.revealAll();
            } else if (last) {
                leave();
            } else {
                ++m_dialoguePage;
                m_speech.start(std::string(m_dialogue.pages[std::size_t(m_dialoguePage)].text),
                               m_dialogueVoice);
            }
        }
    }

    void HollowDescentApp::openCodex(Screen from) {
        m_codexFrom = from;
        m_screen = Screen::Codex;
        m_platform->setCursorLocked(false);
    }

    // The codex: the entries at the left, the one chosen at the right
    void HollowDescentApp::codexMenu() {
        beginMenu("codex", Anchor::Center, {980, 0});
        menuTitle("Codex");
        const float s = m_ui.scale();
        m_ui.beginRow();
        m_ui.beginColumn(Size::fixed(330.0f));
        m_ui.beginScroll("codex_entries", 420.0f);
        for (int i = 0; i < hd::lore::kCodexCount; ++i) {
            const bool known = m_unlockAll || m_progress.hasCodex(i);
            RowLook look;
            look.id = "entry" + std::to_string(i);
            look.enabled = known;
            look.marked = i == m_codexEntry;
            const std::string title(hd::lore::kCodex[std::size_t(i)].title);
            if (row(known ? title : std::string("Unknown"), look).chosen) m_codexEntry = i;
        }
        // The fusions found, after the lore
        for (int i = 0; i < int(hd::kFusions.size()); ++i) {
            const int entry = hd::lore::kCodexCount + i;
            const bool known = m_unlockAll || m_progress.knowsFusion(i);
            RowLook look;
            look.id = "entry" + std::to_string(entry);
            look.enabled = known;
            look.marked = entry == m_codexEntry;
            const std::string title(hd::relicInfo(hd::kFusions[std::size_t(i)].result).name);
            if (row(known ? title : std::string("Unknown fusion"), look).chosen) m_codexEntry = entry;
        }
        m_ui.endScroll();
        m_ui.endLayout();
        const Rect page = m_ui.allocate({m_menuWidth - 335.0f * s, 420.0f * s});
        hd::lore::CodexEntry entry{};
        bool known = false;
        std::string recipe;
        if (m_codexEntry >= hd::lore::kCodexCount) {
            const int index = m_codexEntry - hd::lore::kCodexCount;
            const hd::RelicFusion& f = hd::kFusions[std::size_t(index)];
            known = m_unlockAll || m_progress.knowsFusion(index);
            recipe = std::string(hd::relicInfo(f.a).name) + " and " + std::string(hd::relicInfo(f.b).name) +
                     ", held together. " + std::string(hd::relicInfo(f.result).description) + ".";
            entry.title = hd::relicInfo(f.result).name;
            entry.category = "Relic fusion";
            entry.text = recipe;
        } else {
            entry = hd::lore::kCodex[std::size_t(m_codexEntry)];
            known = m_unlockAll || m_progress.hasCodex(m_codexEntry);
        }
        const Rect inner{page.pos + glm::vec2(24.0f * s, 0.0f), page.size - glm::vec2(30.0f * s, 0.0f)};
        textIn({inner.pos, {inner.size.x, 34.0f * s}}, known ? entry.title : "Unknown", ink::kGold, 23.0f,
               Align::Left, true);
        textIn({inner.pos + glm::vec2(0.0f, 32.0f * s), {inner.size.x, 22.0f * s}},
               known ? entry.category : "", ink::kAccent, kNoteSize);
        paragraph({inner.pos + glm::vec2(0.0f, 64.0f * s), inner.size},
                  known ? entry.text : "Read the tablets and speak with the travellers of the abyss.",
                  known ? ink::kText : ink::kMuted, kBodySize);
        m_ui.endLayout();
        int fusions = 0;
        for (int i = 0; i < int(hd::kFusions.size()); ++i) fusions += m_progress.knowsFusion(i) ? 1 : 0;
        note(std::to_string(m_progress.codexCount()) + " of " + std::to_string(hd::lore::kCodexCount) +
                 " found  ·  " + std::to_string(fusions) + " of " + std::to_string(hd::kFusions.size()) +
                 " fusions made",
             true);
        if (option("Back") || backPressed()) m_screen = m_codexFrom;
        endMenu();
    }

    // The end of a run, either way: its summary, another one or the title
    void HollowDescentApp::endMenuFor(const char* id, const std::string& summary, const char* again) {
        const hd::Game& g = *m_game;
        const hd::Player& p = g.player();
        beginMenu(id, Anchor::Center, {620, 0}, Axis::Column, {0, 95});
        const float s = m_ui.scale();
        wrapped(summary);
        divider();
        const int seconds = int(g.time());
        const std::string clock = std::to_string(seconds / 60) + ":" + (seconds % 60 < 10 ? "0" : "") +
                                  std::to_string(seconds % 60);
        auto line = [&](const char* name, const std::string& value) {
            const Rect r = m_ui.allocate({0.0f, readable(25.0f) * s});
            textIn({r.pos, {r.size.x * 0.3f, r.size.y}}, name, ink::kMuted, 18.0f);
            textIn({r.pos + glm::vec2(r.size.x * 0.3f, 0.0f), {r.size.x * 0.7f, r.size.y}}, value, ink::kText,
                   18.0f, Align::Right);
        };
        line("Who", std::string(hd::raceDef(p.race()).name) + " " + std::string(p.classDef().name) +
                        (g.descent() > 0 ? "  ·  descent " + std::to_string(g.descent()) : ""));
        line("Weapon", std::string(p.weaponDef().name) +
                           (p.weaponLevel() > 0 ? " +" + std::to_string(p.weaponLevel()) : ""));
        line("Kills", std::to_string(g.kills()));
        line("Time", clock);
        std::string fusions, pacts;
        int made = 0;
        for (const hd::Relic r : p.relics())
            if (hd::relicInfo(r).rarity == hd::Rarity::Fusion && ++made)
                fusions += (fusions.empty() ? "" : ", ") + std::string(hd::relicInfo(r).name);
        for (int i = 0; i < hd::kPactCount; ++i)
            if (p.sworn(hd::Pact(i)))
                pacts += (pacts.empty() ? "" : ", ") + std::string(hd::pactInfo(hd::Pact(i)).name);
        if (made > 0) line("Fusions", made > 3 ? std::to_string(made) + " made" : fusions);
        if (!pacts.empty()) line("Pacts", pacts);
        // The relics, two rows of them at most
        const std::vector<hd::Relic> relics = p.relics();
        const float side = 34.0f * s;
        const int perRow = std::max(1, int(m_menuWidth / side));
        const int shown = std::min(int(relics.size()), perRow * 2);
        if (shown > 0) {
            const int rows = (shown + perRow - 1) / perRow;
            const Rect r = m_ui.allocate({0.0f, float(rows) * side + 6.0f * s});
            for (int k = 0; k < shown; ++k) {
                const int inRow = std::min(perRow, shown - k / perRow * perRow);
                const float left = r.pos.x + (r.size.x - float(inRow) * side) * 0.5f;
                drawIcon({{left + float(k % perRow) * side, r.pos.y + 3.0f * s + float(k / perRow) * side},
                          glm::vec2(side - 3.0f * s)},
                         relicModel(relics[std::size_t(k)]));
            }
        }
        divider();
        RowLook seed;
        seed.id = "copy";
        seed.value = m_seedCopied ? "Copied" : std::to_string(g.seed());
        if (row("Copy the seed", seed).pressed) {
            SDL_SetClipboardText(std::to_string(g.seed()).c_str());
            m_seedCopied = true;
        }
        const int picked = optionsRow({again, "Title"});
        endMenu();
        if (picked == 0) {
            m_pickAct = false;
            m_screen = Screen::ClassSelect;
        }
        if (picked == 1) openTitle();
    }

    // A number in the clipboard, if that is all there is in it
    auto HollowDescentApp::copiedSeed() const -> std::optional<std::uint32_t> {
        char* text = SDL_GetClipboardText();
        std::string digits(text ? text : "");
        SDL_free(text);
        while (!digits.empty() && std::isspace(static_cast<unsigned char>(digits.back()))) digits.pop_back();
        if (digits.empty() || digits.size() > 10 ||
            !std::all_of(digits.begin(), digits.end(), [](unsigned char c) { return std::isdigit(c) != 0; }))
            return std::nullopt;
        const unsigned long long value = std::strtoull(digits.c_str(), nullptr, 10);
        if (value > 0xffffffffull) return std::nullopt;
        return std::uint32_t(value);
    }

    void HollowDescentApp::deathMenu() {
        const std::string& cause = m_game->deathCause();
        endMenuFor("dead",
                   (cause.empty() ? "Fell" : "Slain by " + cause) + "  ·  depth " +
                       std::to_string(m_game->depth()),
                   "Descend again");
    }

    void HollowDescentApp::victoryMenu() {
        endMenuFor("victory", "The Hollow Heart is still", "A new descent");
    }

} // namespace hd::app
