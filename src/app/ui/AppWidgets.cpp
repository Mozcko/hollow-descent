// The menus' building blocks: stone slabs, rows that glow like embers when chosen, sliders, tabs, text.
// The look is described in docs/ART_DIRECTION.md, "Interface"
#include "app/core/App.h"

namespace hd::app {

    using mge::ui::Align;
    using mge::ui::Rect;
    using mge::ui::Size;

    // A text's size under the player's "Text size"
    auto HollowDescentApp::readable(float size) const -> float {
        static constexpr float kSizes[] = {1.0f, 1.15f, 1.3f};
        return size * kSizes[std::clamp(m_settings.textSize, 0, 2)];
    }

    // Pixels scaled by the UI size setting (every UI measure goes through this)
    auto HollowDescentApp::px(float v) const -> float {
        return v * m_uiScale;
    }

    // The interface's colours and fonts, set once a frame. The engine's own frames are invisible: rows draw
    // themselves (see hit)
    void HollowDescentApp::applySkin() {
        mge::ui::Style& s = m_ui.style();
        s.text = ink::kText;
        s.textMuted = ink::kMuted;
        s.accent = ink::kAccent;
        s.frame = s.frameHovered = s.frameActive = s.focus = s.frameBorder = glm::vec4(0.0f);
        s.spacing = 5.0f;
        s.textEffects.shadow = {0.0f, 1.0f};
        s.textEffects.shadowSoftness = 1.5f;
        s.textEffects.shadowColor = {0.0f, 0.0f, 0.0f, 0.85f};
        m_ui.setFont(&m_skin.body.font, kBodySize);
    }

    // Opens a menu panel at the UI scale, shrunk if it did not fit last time (see endMenu)
    void HollowDescentApp::beginMenu(std::string_view id, mge::ui::Anchor anchor, glm::vec2 size,
                                     mge::ui::Axis axis, glm::vec2 offset, Panel panel) {
        mge::ui::Style& style = m_ui.style();
        style.panelImage = panel == Panel::Slab ? m_skin.slabSlice(false) : mge::ui::NineSlice{};
        style.panel = style.panelBorder = glm::vec4(0.0f);
        style.padding = panel == Panel::Slab ? 26.0f : 0.0f;
        m_menuId = std::string(id);
        const auto it = m_panelFit.find(m_menuId);
        m_menuFit = it == m_panelFit.end() ? 1.0f : it->second;
        const float scale = m_uiScale * m_menuFit;
        m_menuOffset = 2.0f * std::abs(offset.y) * scale; // A centred panel moved down needs it twice
        m_ui.setScale(scale);
        size *= scale;
        size.x = std::min(size.x, m_uiScreen.x - 2.0f * kUiMargin);
        m_menuWidth = size.x - 2.0f * style.padding * scale;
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

    // --- Text ---

    // One line inside a rect, centred vertically; it shrinks rather than leave the rect
    void HollowDescentApp::textIn(const Rect& r, std::string_view text, const glm::vec4& colour, float size,
                                  Align align, bool title) {
        if (text.empty() || r.size.x <= 0.0f) return;
        const mge::Font& font = title ? m_skin.title.font : m_skin.body.font;
        float scale = readable(size) * m_ui.scale() / font.size();
        float width = mge::ui::lineWidth(font, text, scale);
        if (width > r.size.x) {
            scale *= r.size.x / width;
            width = r.size.x;
        }
        const float room = r.size.x - width;
        const float x = align == Align::Center ? room * 0.5f : align == Align::Right ? room : 0.0f;
        const float y = (r.size.y - font.lineHeight() * scale) * 0.5f;
        m_ui.setFont(&font, 0.0f);
        m_ui.drawText(glm::round(r.pos + glm::vec2(x, y)), text, colour, scale);
        m_ui.setFont(&m_skin.body.font, kBodySize);
    }

    // Wrapped text from the top of a rect; returns its height
    auto HollowDescentApp::paragraph(const Rect& r, std::string_view text, const glm::vec4& colour,
                                     float size, Align align) -> float {
        const float line = readable(size) * 1.22f * m_ui.scale();
        const float scale = readable(size) * m_ui.scale() / m_skin.body.font.size();
        float y = 0.0f;
        for (const std::string& l : mge::ui::wrapText(m_skin.body.font, text, r.size.x, scale)) {
            textIn({r.pos + glm::vec2(0.0f, y), {r.size.x, line}}, l, colour, size, align);
            y += line;
        }
        return y;
    }

    // Wrapped, muted, smaller text in the menu's flow
    void HollowDescentApp::note(const std::string& text, bool centered) {
        mge::ui::TextOptions o;
        o.wrap = true;
        o.muted = true;
        if (centered) o.align = Align::Center;
        m_ui.setFont(&m_skin.body.font, readable(kNoteSize));
        m_ui.label(text, o);
        m_ui.setFont(&m_skin.body.font, kBodySize);
    }

    // A paragraph in the menu's flow
    void HollowDescentApp::wrapped(const std::string& text, const glm::vec4& colour) {
        mge::ui::TextOptions o;
        o.wrap = true;
        o.align = Align::Center;
        o.color = colour;
        m_ui.setFont(&m_skin.body.font, readable(kBodySize));
        m_ui.label(text, o);
        m_ui.setFont(&m_skin.body.font, kBodySize);
    }

    // A menu's name, over a thin gold line with the lozenge in its middle
    void HollowDescentApp::menuTitle(const std::string& text) {
        textIn(m_ui.allocate({0.0f, 34.0f * m_ui.scale()}), text, ink::kGold, 28.0f, Align::Center, true);
        divider();
    }

    void HollowDescentApp::divider() {
        const float s = m_ui.scale();
        const Rect r = m_ui.allocate({0.0f, 12.0f * s});
        m_ui.drawImage({{r.pos.x, r.center().y - 0.75f * s}, {r.size.x, 1.5f * s}}, &m_skin.line, {0, 0},
                       {1, 1}, ink::kLine);
        lozenge(r.center(), 9.0f * s);
    }

    // A small heading inside a menu
    void HollowDescentApp::heading(const std::string& text) {
        textIn(m_ui.allocate({0.0f, 24.0f * m_ui.scale()}), text, ink::kGold, 15.0f, Align::Left, true);
    }

    // What the chosen setting does, at the foot of the menu
    void HollowDescentApp::helpLine() {
        textIn(m_ui.allocate({0.0f, 24.0f * m_ui.scale()}), m_help, ink::kMuted, kNoteSize, Align::Center);
    }

    // --- Pictures ---

    void HollowDescentApp::lozenge(const glm::vec2& centre, float size, const glm::vec4& tint) {
        m_ui.drawImage({centre - glm::vec2(size * 0.5f), glm::vec2(size)}, &m_skin.lozenge, {0, 0}, {1, 1},
                       tint);
    }

    void HollowDescentApp::drawIcon(const Rect& r, const std::string& model, const glm::vec4& tint) {
        if (const UiSkin::Icon* icon = m_skin.icon(model))
            m_ui.drawImage(r, &m_skin.icons, icon->uvMin, icon->uvMax, tint);
    }

    // The key or button of an action, on the device used last
    void HollowDescentApp::keyGlyph(const glm::vec2& centre, float height, const char* action, float alpha) {
        const glm::vec4 panel = m_ui.style().panel;
        m_ui.style().panel = {0.10f, 0.10f, 0.12f, 1.0f}; // The face of the key
        mge::InputGlyph glyph = mge::inputGlyph(m_platform->actions(), m_platform->input(), action);
        // The triggers are axes, which no binding names
        if (const std::string_view name(action);
            name == "Skill" && glyph.shape == mge::InputGlyph::Shape::None &&
            m_platform->input().lastUsedDevice() == mge::InputDevice::Gamepad)
            glyph = {mge::InputGlyph::Shape::Shoulder, mge::InputGlyph::Symbol::None, "LT"};
        m_ui.drawGlyph(centre, height, glyph, alpha);
        m_ui.style().panel = panel;
    }

    // The icon of anything that is offered, sold or owned
    auto HollowDescentApp::consumableModel(hd::Consumable c) -> std::string {
        std::string name = "prop_item_";
        for (const char ch : hd::consumableInfo(c).name)
            if (ch == ' ')
                name += '_';
            else if (std::isalnum(static_cast<unsigned char>(ch)))
                name += char(std::tolower(static_cast<unsigned char>(ch)));
        return name;
    }

    auto HollowDescentApp::offerModel(const hd::Offer& offer) const -> std::string {
        switch (offer.kind) {
        case hd::OfferKind::Relic: return relicModel(offer.relic);
        case hd::OfferKind::Consumable: return consumableModel(offer.item);
        case hd::OfferKind::Armor: return pieceModel(offer.armor);
        case hd::OfferKind::Weapon: return ownWeapon(offer.weapon);
        case hd::OfferKind::WeaponUpgrade: return ownWeapon(m_game->player().weapon());
        case hd::OfferKind::Pact:
            switch (hd::Pact(offer.pact)) {
            case hd::Pact::Blood: return relicModel(hd::Relic::BloodOath);
            case hd::Pact::Ash: return "prop_hand_flask";
            case hd::Pact::Thirst: return relicModel(hd::Relic::QuickHand);
            default: return "prop_souls";
            }
        case hd::OfferKind::Souls: break;
        }
        return "prop_souls";
    }

    // --- Widgets ---

    // Something to choose: an invisible button that takes the space, the clicks and the focus; the caller
    // draws it. The mouse moves the focus, so there is a single chosen thing whatever the device
    auto HollowDescentApp::hit(const std::string& id, float height, Size width, bool horizontal, bool first)
        -> Hit {
        const std::string key = "##" + id;
        m_ui.nextSize(width, Size::fixed(height));
        Hit h;
        if (horizontal) { // Left and right change its value instead of moving the focus
            const mge::ui::Style keep = m_ui.style();
            m_ui.style().accent = m_ui.style().text = m_ui.style().textMuted = glm::vec4(0.0f);
            float unused = 0.0f;
            m_ui.slider(key, unused, 0.0f, 1.0f);
            m_ui.style() = keep;
        } else {
            h.pressed = m_ui.button(key);
        }
        h.rect = m_ui.lastRect();
        h.hovered = m_ui.lastHovered();
        h.id = m_ui.idOf(key);
        if ((h.hovered && m_mouseMoved) || (m_ui.focused() == 0 && first)) m_ui.setFocus(h.id);
        h.chosen = m_ui.focused() == h.id;
        return h;
    }

    // A row's stone (or ember) and its lozenge; returns the space left for its content
    auto HollowDescentApp::rowBack(const Hit& h, bool marked) -> Rect {
        const float s = m_ui.scale();
        m_ui.drawNineSlice(h.rect, m_skin.rowSlice(h.chosen), glm::vec4(1.0f));
        if (h.chosen || marked)
            lozenge({h.rect.pos.x + 17.0f * s, h.rect.center().y}, 10.0f * s,
                    h.chosen ? glm::vec4(1.0f) : glm::vec4(1.0f, 1.0f, 1.0f, 0.5f));
        return {h.rect.pos + glm::vec2(32.0f * s, 0.0f), h.rect.size - glm::vec2(46.0f * s, 0.0f)};
    }

    // An option of a menu: its icon, its name over a note, and a value at the right
    auto HollowDescentApp::row(const std::string& label, const RowLook& look) -> Hit {
        float height = look.height > 0.0f ? look.height : look.note.empty() ? 36.0f : 48.0f;
        if (!look.note.empty()) height = readable(height); // Two lines need the room
        const Hit h = hit(look.id.empty() ? label : look.id, height, look.width);
        const float s = m_ui.scale();
        Rect r = rowBack(h, look.marked);
        const float faded = look.enabled ? 1.0f : 0.45f;
        if (!look.icon.empty()) {
            const float side = h.rect.size.y - 8.0f * s;
            drawIcon({{r.pos.x, h.rect.pos.y + 4.0f * s}, glm::vec2(side)}, look.icon,
                     {1.0f, 1.0f, 1.0f, faded});
            r.pos.x += side + 10.0f * s;
            r.size.x -= side + 10.0f * s;
        }
        if (!look.value.empty()) {
            const float w = r.size.x * 0.4f;
            const float needs = mge::ui::lineWidth(m_skin.body.font, look.value,
                                                   readable(kBodySize) * s / m_skin.body.font.size());
            const float took = std::min(w, needs + 2.0f * s);
            textIn({{r.max().x - took, r.pos.y}, {took, r.size.y}}, look.value, look.valueColour, kBodySize,
                   Align::Right);
            r.size.x -= took + 10.0f * s;
        }
        glm::vec4 colour = h.chosen ? ink::kBright : look.colour;
        colour.a *= faded;
        if (look.note.empty()) {
            textIn(r, label, colour, kBodySize, look.centred ? Align::Center : Align::Left);
        } else {
            glm::vec4 muted = h.chosen ? ink::kText : ink::kMuted;
            muted.a *= faded;
            const float half = r.size.y * 0.5f;
            textIn({r.pos + glm::vec2(0.0f, 3.0f * s), {r.size.x, half}}, label, colour, kBodySize);
            textIn({r.pos + glm::vec2(0.0f, half - 1.0f * s), {r.size.x, half - 3.0f * s}}, look.note, muted,
                   kNoteSize);
        }
        return h;
    }

    // A plain option; true when it is picked
    auto HollowDescentApp::option(const std::string& label) -> bool {
        return row(label).pressed;
    }

    // Side by side options, at the foot of a menu; returns the picked one or -1
    auto HollowDescentApp::optionsRow(const std::vector<std::string>& labels) -> int {
        int picked = -1;
        m_ui.beginRow();
        for (std::size_t i = 0; i < labels.size(); ++i) {
            RowLook look;
            look.centred = true;
            look.width =
                i + 1 < labels.size() ? Size::percent(1.0f / float(labels.size()) - 0.004f) : Size::fill();
            if (row(labels[i], look).pressed) picked = int(i);
        }
        m_ui.endLayout();
        return picked;
    }

    // Back with the gamepad's button. Escape is the "Pause" action, which onUpdate has already answered:
    // answering it again would close two menus at once
    auto HollowDescentApp::backPressed() const -> bool {
        return m_ui.backPressed() && !m_platform->wasActionPressed("Pause");
    }

    // The value's part of a setting's row
    auto HollowDescentApp::settingRow(const char* label, const char* help, Hit& h) -> Rect {
        h = hit(label, 36.0f, Size::fill(), true);
        if (h.chosen) m_help = help;
        const Rect r = rowBack(h, false);
        const glm::vec2 left{r.size.x * 0.52f, r.size.y};
        textIn({r.pos, left}, label, h.chosen ? ink::kBright : ink::kText, kBodySize);
        return {r.pos + glm::vec2(left.x, 0.0f), {r.size.x - left.x, r.size.y}};
    }

    // A setting picked from a list, between two arrows: left / right, confirm or a click change it
    auto HollowDescentApp::stepper(const char* label, int& index, const std::vector<std::string>& names,
                                   const char* help) -> bool {
        Hit h;
        const Rect r = settingRow(label, help, h);
        const int count = int(names.size());
        if (count == 0) return false;
        index = std::clamp(index, 0, count - 1);
        const float s = m_ui.scale();
        const float scale = readable(kBodySize) * s / m_skin.body.font.size();
        const float width =
            std::min(mge::ui::lineWidth(m_skin.body.font, names[std::size_t(index)], scale), r.size.x * 0.8f);
        const float arrow = 7.0f * s, gap = 12.0f * s;
        const float left = r.max().x - 2.0f * (arrow + gap) - width;
        const mge::ui::UiInput& in = m_ui.input();
        int step = 0;
        if (count > 1) {
            if (h.chosen) step = in.navLeft ? -1 : in.navRight || in.confirm ? 1 : 0;
            if (h.hovered && in.mousePressed)
                step = in.mouse.x > r.pos.x && in.mouse.x < left + arrow + gap ? -1 : 1;
            const glm::vec4 gold = h.chosen ? ink::kBright : ink::kAccent;
            const float y = r.center().y - arrow * 0.5f;
            m_ui.drawTriangle({{left, y}, glm::vec2(arrow)}, {-1.0f, 0.0f}, gold);
            m_ui.drawTriangle({{r.max().x - arrow, y}, glm::vec2(arrow)}, {1.0f, 0.0f}, gold);
        }
        textIn({{left + arrow + gap, r.pos.y}, {width + 1.0f, r.size.y}}, names[std::size_t(index)],
               h.chosen ? ink::kBright : ink::kText, kBodySize, Align::Center);
        index = (index + step + count) % count;
        return step != 0;
    }

    auto HollowDescentApp::toggle(const char* label, bool& value, const char* help) -> bool {
        static const std::vector<std::string> kNames{"Off", "On"};
        int index = value ? 1 : 0;
        const bool changed = stepper(label, index, kNames, help);
        value = index == 1;
        return changed;
    }

    // A setting on a track with the lozenge as its thumb, and the value at the right ("100%")
    auto HollowDescentApp::valueSlider(const char* label, float& value, float min, float max, float step,
                                       const std::string& shown, const char* help) -> bool {
        Hit h;
        const Rect r = settingRow(label, help, h);
        const float s = m_ui.scale();
        const float number = 58.0f * s;
        const Rect track{{r.pos.x, r.center().y - 2.0f * s}, {r.size.x - number - 8.0f * s, 4.0f * s}};
        const mge::ui::UiInput& in = m_ui.input();
        const float before = value;
        if (h.chosen && (in.navLeft || in.navRight)) value += in.navRight ? step : -step;
        if (h.hovered && in.mousePressed && in.mouse.x > track.pos.x - 10.0f * s) m_dragged = h.id;
        if (!in.mouseDown && m_dragged == h.id) m_dragged = 0;
        if (m_dragged == h.id) {
            const float t = std::clamp((in.mouse.x - track.pos.x) / std::max(track.size.x, 1.0f), 0.0f, 1.0f);
            value = min + std::round(t * (max - min) / step) * step;
        }
        value = std::clamp(value, min, max);
        const float t = (value - min) / (max - min);
        m_ui.drawRect(track, {0.03f, 0.03f, 0.04f, 1.0f});
        m_ui.drawRect({track.pos, {track.size.x * t, track.size.y}}, ink::kAccent);
        lozenge({track.pos.x + track.size.x * t, r.center().y}, (h.chosen ? 16.0f : 13.0f) * s);
        textIn({{r.max().x - number, r.pos.y}, {number, r.size.y}}, shown,
               h.chosen ? ink::kBright : ink::kMuted, kNoteSize, Align::Right);
        return value != before;
    }

    // The tabs of a menu, the open one underlined in gold (Q / E and the shoulder buttons change it, too)
    void HollowDescentApp::tabs(int& open, const std::vector<std::string>& names) {
        const float s = m_ui.scale();
        const int count = int(names.size());
        const mge::InputState& in = m_platform->input();
        if (in.wasPressed(mge::Key::Q) || in.wasPressed(mge::GamepadButton::LeftShoulder))
            open = (open + count - 1) % count;
        if (in.wasPressed(mge::Key::E) || in.wasPressed(mge::GamepadButton::RightShoulder))
            open = (open + 1) % count;
        m_ui.beginRow();
        for (int i = 0; i < count; ++i) {
            const Hit h =
                hit("tab" + names[std::size_t(i)], 32.0f,
                    i + 1 < count ? Size::percent(1.0f / float(count) - 0.01f) : Size::fill(), false, false);
            if (h.pressed) open = i;
            textIn(h.rect, names[std::size_t(i)],
                   h.chosen    ? ink::kBright
                   : i == open ? ink::kGold
                               : ink::kMuted,
                   kBodySize, Align::Center);
            m_ui.drawRect({{h.rect.pos.x - 3.0f * s, h.rect.max().y - s}, {h.rect.size.x + 6.0f * s, s}},
                          ink::kLine * glm::vec4(1.0f, 1.0f, 1.0f, 0.5f));
            if (i == open)
                m_ui.drawRect({{h.rect.pos.x + h.rect.size.x * 0.2f, h.rect.max().y - 3.0f * s},
                               {h.rect.size.x * 0.6f, 3.0f * s}},
                              ink::kAccent);
        }
        m_ui.endLayout();
        m_ui.spacer(3.0f);
    }

    // --- Numbers ---

    auto HollowDescentApp::percent(float v) -> std::string {
        return std::to_string(int(std::lround(v * 100.0f))) + "%";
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

} // namespace hd::app
