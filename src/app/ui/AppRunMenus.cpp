// Menus during a run: the bonfire, the inventory, the forge and the shops
#include "app/core/App.h"

namespace hd::app {

    using mge::ui::Align;
    using mge::ui::Anchor;
    using mge::ui::Axis;
    using mge::ui::Rect;
    using mge::ui::Size;

    // The souls carried, with their icon, in the middle of a menu; `cost` (0: none) is the price of what is
    // offered, red when it is too much
    void HollowDescentApp::soulsLine(const std::string& costName, int cost) {
        const float s = m_ui.scale();
        const Rect r = m_ui.allocate({0.0f, 30.0f * s});
        const int souls = m_game->player().souls();
        const float half = cost > 0 ? r.size.x * 0.5f : r.size.x;
        const std::string text = amount(souls);
        const float w = mge::ui::lineWidth(m_skin.body.font, text, 21.0f * s / m_skin.body.font.size());
        const float x = r.pos.x + (half - w - 30.0f * s) * 0.5f;
        drawIcon({{x, r.pos.y}, glm::vec2(28.0f * s)}, "prop_souls");
        textIn({{x + 32.0f * s, r.pos.y}, {w + 2.0f * s, r.size.y}}, text, ink::kText, 21.0f);
        if (cost > 0)
            textIn({{r.pos.x + half, r.pos.y}, {half, r.size.y}}, costName + "  " + amount(cost),
                   cost > souls ? ink::kWarning : ink::kGold, 19.0f, Align::Center);
    }

    // The rules' events of a menu's action (a purchase, a level), handled at once
    void HollowDescentApp::flushEvents() {
        const std::vector<hd::Event> events = m_game->events();
        m_game->events().clear();
        for (const hd::Event& e : events) onEvent(e);
    }

    // At a bonfire: rest, buy levels, inventory (gear changes happen only here)
    void HollowDescentApp::bonfireMenu() {
        hd::Game& g = *m_game;
        beginMenu("bonfire", Anchor::Center, {480, 0});
        menuTitle("Bonfire");
        soulsLine("Next level", g.player().nextLevelCost());
        const struct {
            hd::Stat stat;
            const char* name;
            const char* effect;
        } stats[] = {{hd::Stat::Vigor, "Vigor", "More health"},
                     {hd::Stat::Endurance, "Endurance", "More stamina, heavier loads"},
                     {hd::Stat::Strength, "Strength", "Heavy weapons hit harder"},
                     {hd::Stat::Dexterity, "Dexterity", "Light weapons hit harder"},
                     {hd::Stat::Intelligence, "Intelligence", "Magic hits harder"}};
        for (const auto& s : stats) {
            RowLook look;
            look.note = s.effect;
            look.height = 44.0f;
            look.value = std::to_string(g.player().level(s.stat));
            look.valueColour = ink::kGold;
            if (row(s.name, look).pressed) play(g.levelUp(s.stat) ? m_sndRest : m_sndClick, 0.4f);
        }
        m_ui.spacer(4.0f);
        RowLook gear;
        gear.icon = ownWeapon(g.player().weapon());
        gear.note = std::string(g.player().weaponDef().name) + "   " + weaponNeeds(g, g.player().weapon());
        if (row("Equipment", gear).pressed) openInventory(Screen::Bonfire);
        if (option("Leave") || backPressed()) resume();
        endMenu();
        flushEvents();
    }

    // Opens the inventory; `from` is the screen to return to
    void HollowDescentApp::openInventory(Screen from) {
        m_inventoryFrom = from;
        m_screen = Screen::Inventory;
        m_platform->setCursorLocked(false);
    }

    // The attributes a weapon is missing, as text for the inventory
    auto HollowDescentApp::weaponNeeds(const hd::Game& g, hd::WeaponId w) -> std::string {
        static const char* kNames[3] = {"Str", "Dex", "Int"};
        static const hd::Stat kStats[3] = {hd::Stat::Strength, hd::Stat::Dexterity, hd::Stat::Intelligence};
        const hd::WeaponScaling& ws = hd::weaponScaling(w);
        std::string out;
        for (int i = 0; i < 3; ++i) {
            if (ws.requirement[std::size_t(i)] == 0) continue;
            out += std::string(kNames[i]) + " " + std::to_string(ws.requirement[std::size_t(i)]) +
                   (g.player().level(kStats[i]) < ws.requirement[std::size_t(i)] ? "!" : "") + "  ";
        }
        char factor[16];
        std::snprintf(factor, sizeof factor, "x%.2f", double(g.player().attributeFactor(w)));
        return out + factor;
    }

    // What an armour piece gives, in one line; `slot`: its slot first
    auto HollowDescentApp::pieceNote(hd::ArmorId a, bool slot) -> std::string {
        const hd::ArmorDef& d = hd::armorDef(a);
        std::string out = slot ? std::string(hd::armorSlotName(d.slot)) + "  ·  " : std::string();
        if (d.slot == hd::ArmorSlot::Shield) // What gets through a block, and what it costs
            out += "Chip " + percent(hd::shieldDef(a).chip) + "  Guard " +
                   percent(1.0f / hd::shieldDef(a).stamina);
        else
            out += "Defence " + percent(d.defence) + "  Poise " + std::to_string(int(d.poise));
        if (d.magicBonus > 0.0f) out += "  Magic +" + percent(d.magicBonus);
        if (d.staminaRegen > 0.0f) out += "  Stamina +" + percent(d.staminaRegen);
        if (d.backstabBonus > 0.0f) out += "  Critical +" + percent(d.backstabBonus);
        return out + "  Weight " + std::to_string(int(std::lround(d.weight)));
    }

    // Inventory: what is worn at the left, consumables and the bag at the right, the hero beside the slab;
    // equipping only works at a bonfire (Game::canChangeGear)
    void HollowDescentApp::inventoryMenu() {
        hd::Game& g = *m_game;
        const bool edit = g.canChangeGear();
        auto weaponName = [](hd::WeaponId w, int level) {
            return std::string(hd::weaponDef(w).name) + (level > 0 ? " +" + std::to_string(level) : "");
        };
        auto slot = [&](const std::string& id, const std::string& name, const std::string& icon,
                        const std::string& text) {
            RowLook look;
            look.id = id;
            look.icon = icon;
            look.note = text;
            look.height = 46.0f;
            look.enabled = !icon.empty();
            return row(name, look);
        };
        beginMenu("inventory", Anchor::Left, {830, 0}, Axis::Column, {30, 0});
        menuTitle("Equipment");
        // The totals, in four columns
        const float s = m_ui.scale();
        const float load = g.player().loadFactor();
        const std::pair<const char*, std::string> totals[] = {
            {"Defence", percent(g.player().defence())},
            {"Poise", std::to_string(int(g.player().poise()))},
            {"Load", std::to_string(int(std::lround(g.player().equipLoad()))) + (load < 0.34f   ? " light"
                                                                                 : load < 0.75f ? " medium"
                                                                                                : " heavy")},
            {"Speed", percent(g.player().moveSpeed() / g.rules.player.runSpeed)}};
        const Rect strip = m_ui.allocate({0.0f, 44.0f * s});
        for (int i = 0; i < 4; ++i) {
            const glm::vec2 cell{strip.size.x * 0.25f, strip.size.y * 0.5f};
            const glm::vec2 at = strip.pos + glm::vec2(cell.x * float(i), 0.0f);
            textIn({at, cell}, totals[i].first, ink::kMuted, 15.0f, Align::Center);
            textIn({at + glm::vec2(0.0f, cell.y - 2.0f * s), cell}, totals[i].second, ink::kGold, 20.0f,
                   Align::Center);
        }
        m_ui.beginRow();
        m_ui.beginColumn(Size::percent(0.495f));
        heading("Hands");
        for (int hand = 0; hand < 2; ++hand) {
            const hd::WeaponId w = g.player().weaponIn(hand);
            const bool none = w == hd::WeaponId::Count;
            const bool active = hand == g.player().activeHand();
            const std::string text = none ? std::string(active ? "In hand" : "The second weapon")
                                          : (active ? "In hand  ·  " : "") + weaponNeeds(g, w);
            const std::string name =
                none ? std::string("Empty") : weaponName(w, g.player().weaponLevelIn(hand));
            const bool pressed =
                slot("hand" + std::to_string(hand), name, none ? "" : ownWeapon(w), text).pressed;
            if (pressed && edit && !g.storeWeapon(hand)) play(m_sndClick, 0.3f);
        }
        heading("Armour");
        for (int i = 0; i < hd::kArmorSlotCount; ++i) {
            const hd::ArmorId a = g.player().armor(hd::ArmorSlot(i));
            const bool none = a == hd::ArmorId::Count;
            const std::string name =
                none ? std::string(hd::armorSlotName(hd::ArmorSlot(i))) : std::string(hd::armorDef(a).name);
            const bool pressed = slot("slot" + std::to_string(i), name, none ? "" : pieceModel(a),
                                      none ? "Nothing worn" : pieceNote(a, false))
                                     .pressed;
            if (pressed && edit && !none) g.unequipArmor(hd::ArmorSlot(i));
        }
        m_ui.endLayout();
        m_ui.beginColumn(Size::fill());
        m_ui.beginScroll("bag", 400.0f);
        heading("Consumables");
        bool any = false;
        for (int i = 0; i < hd::kConsumableCount; ++i) {
            const auto c = hd::Consumable(i);
            if (g.player().consumables(c) == 0) continue;
            any = true;
            const hd::ConsumableInfo info = hd::consumableInfo(c);
            RowLook look;
            look.icon = consumableModel(c);
            look.note = info.description;
            look.height = 46.0f;
            look.value = "x" + std::to_string(g.player().consumables(c));
            look.marked = c == g.player().selectedConsumable();
            if (row(std::string(info.name), look).pressed)
                g.selectConsumable(c); // Anywhere, not only at a bonfire
        }
        if (!any) note("None");
        heading("Bag");
        if (g.player().storedWeapons().empty() && g.player().storedArmor().empty()) note("Empty");
        for (std::size_t i = 0; i < g.player().storedWeapons().size(); ++i) {
            const hd::StoredWeapon w = g.player().storedWeapons()[i];
            if (!slot("weapon" + std::to_string(i), weaponName(w.weapon, w.level), ownWeapon(w.weapon),
                      weaponNeeds(g, w.weapon))
                     .pressed ||
                !edit)
                continue;
            // Into an empty hand, else the one not in use
            const int active = g.player().activeHand();
            const bool useActive = g.player().weaponIn(1 - active) != hd::WeaponId::Count &&
                                   g.player().weaponIn(active) == hd::WeaponId::Count;
            g.equipWeapon(i, useActive ? active : 1 - active);
            break; // The bag changed
        }
        for (std::size_t i = 0; i < g.player().storedArmor().size(); ++i) {
            const hd::ArmorId a = g.player().storedArmor()[i];
            if (slot("armor" + std::to_string(i), std::string(hd::armorDef(a).name), pieceModel(a),
                     pieceNote(a, true))
                    .pressed &&
                edit) {
                g.equipArmor(i);
                break;
            }
        }
        m_ui.endScroll();
        m_ui.endLayout();
        m_ui.endLayout();
        const hd::SkillDef& skill = g.player().skill();
        note("Skill: " + std::string(skill.name) + ". " + std::string(skill.description), true);
        note(edit ? "Choose a piece to put it on or take it off" : "Gear can only be changed at a bonfire",
             true);
        if (option("Back") || backPressed()) {
            m_screen = m_inventoryFrom;
            if (m_screen == Screen::Game) resume();
        }
        endMenu();
        flushEvents();
    }

    // The forge: temper the weapon in hand for souls
    void HollowDescentApp::forgeMenu() {
        hd::Game& g = *m_game;
        const int level = g.player().weaponLevel();
        const bool done = level >= hd::kMaxWeaponLevel;
        beginMenu("forge", Anchor::Center, {460, 0});
        menuTitle("Forge");
        soulsLine("", 0);
        const float s = m_ui.scale();
        const Rect r = m_ui.allocate({0.0f, 176.0f * s});
        const float side = 120.0f * s;
        drawIcon({{r.center().x - side * 0.5f, r.pos.y}, glm::vec2(side)}, ownWeapon(g.player().weapon()));
        textIn({{r.pos.x, r.pos.y + side}, {r.size.x, 28.0f * s}}, g.player().weaponDef().name, ink::kGold,
               21.0f, Align::Center, true);
        for (int i = 0; i < hd::kMaxWeaponLevel; ++i) // One lozenge per tempering
            lozenge({r.center().x + (float(i) - float(hd::kMaxWeaponLevel - 1) * 0.5f) * 22.0f * s,
                     r.pos.y + side + 42.0f * s},
                    14.0f * s, i < level ? glm::vec4(1.0f) : glm::vec4(0.42f, 0.42f, 0.48f, 1.0f));
        if (done) {
            note("Fully reinforced", true);
        } else {
            RowLook look;
            look.note = "+12% damage";
            look.value = amount(g.upgradeCost());
            look.valueColour = g.upgradeCost() > g.player().souls() ? ink::kWarning : ink::kGold;
            if (row("Reinforce to +" + std::to_string(level + 1), look).pressed && !g.upgradeWeapon())
                play(m_sndClick, 0.3f);
        }
        if (option("Leave") || backPressed()) resume();
        endMenu();
        flushEvents();
    }

    // Name and description of an offer (relic, consumable, tempering) for menus
    auto HollowDescentApp::offerText(const hd::Offer& offer) const -> std::pair<std::string, std::string> {
        switch (offer.kind) {
        case hd::OfferKind::Relic: {
            const hd::RelicInfo& info = hd::relicInfo(offer.relic);
            std::string text(info.description);
            if (const int have = m_game->player().relicCopies(offer.relic); have > 0)
                text += " (have " + std::to_string(have) + ")";
            return {std::string(info.name), text};
        }
        case hd::OfferKind::Consumable: {
            const hd::ConsumableInfo info = hd::consumableInfo(offer.item);
            return {std::string(info.name) + " x" + std::to_string(offer.count),
                    std::string(info.description)};
        }
        case hd::OfferKind::Armor:
            return {std::string(hd::armorDef(offer.armor).name), pieceNote(offer.armor, true)};
        case hd::OfferKind::Weapon: {
            const hd::WeaponDef& w = hd::weaponDef(offer.weapon);
            return {std::string(w.name), std::string(hd::movesetDef(w.family).style) + "  ·  " +
                                             std::string(hd::skillDef(offer.weapon, w.family).name) +
                                             "  ·  " + weaponNeeds(*m_game, offer.weapon)};
        }
        case hd::OfferKind::WeaponUpgrade: {
            const std::string w(m_game->player().weaponDef().name);
            if (m_game->player().weaponLevel() >= hd::kMaxWeaponLevel)
                return {"Temper the " + w, "Fully reinforced"};
            return {"Temper the " + w,
                    "Your " + w + " becomes +" + std::to_string(m_game->player().weaponLevel() + 1)};
        }
        case hd::OfferKind::Pact: {
            const hd::RiskInfo info = hd::pactInfo(hd::Pact(offer.pact));
            return {std::string(info.name), std::string(info.description)};
        }
        case hd::OfferKind::Souls: break;
        }
        return {"", ""};
    }

    // Opens the soul altar's or the Peddler's menu
    void HollowDescentApp::openShop(hd::Shop shop) {
        m_shop = shop;
        m_shopLine = shop == hd::Shop::Merchant ? std::string(hd::lore::peddlerGreeting(m_game->depth()))
                                                : "Leave a part of yourself here. Take a part of another.";
        if (shop == hd::Shop::Merchant) m_speech.start(m_shopLine, VoiceProfile::Peddler);
    }

    // A shop's wares with their prices; buying goes through Game::buy
    void HollowDescentApp::shopMenu() {
        hd::Game& g = *m_game;
        const bool altar = m_shop == hd::Shop::Altar;
        beginMenu("shop", Anchor::Center, {620, 0});
        menuTitle(altar ? "Soul altar" : "The Peddler");
        note(m_shopLine, true);
        soulsLine("", 0);
        const std::vector<hd::ShopItem>& stock = g.stock(m_shop);
        m_ui.beginScroll("shop_wares", std::clamp(float(stock.size()) * 57.0f - 5.0f, 52.0f, 337.0f));
        int bought = -1;
        for (std::size_t i = 0; i < stock.size(); ++i) {
            const auto [name, text] = offerText(stock[i].offer);
            const bool maxed = stock[i].offer.kind == hd::OfferKind::WeaponUpgrade &&
                               g.player().weaponLevel() >= hd::kMaxWeaponLevel;
            const int price = g.price(m_shop, i);
            RowLook look;
            look.id = "ware" + std::to_string(i);
            look.icon = offerModel(stock[i].offer);
            look.note = text;
            look.height = 52.0f;
            look.enabled = !stock[i].sold && !maxed;
            look.value = stock[i].sold ? "Sold" : maxed ? "" : amount(price);
            look.valueColour = stock[i].sold                ? ink::kMuted
                               : price > g.player().souls() ? ink::kWarning
                                                            : ink::kGold;
            if (row(name, look).pressed && look.enabled) bought = int(i);
        }
        if (stock.empty()) note("Nothing left", true);
        m_ui.endScroll();
        if (bought >= 0 && !g.buy(m_shop, std::size_t(bought))) {
            play(m_sndClick, 0.3f);
            if (!altar) m_shopLine = std::string(hd::lore::kPeddlerTooPoor);
        }
        const bool talk = !altar && option("Talk");
        const bool leave = option("Leave") || backPressed();
        endMenu();
        if (talk)
            startDialogue(hd::lore::peddlerDialogue(g.depth(), g.player().race()), VoiceProfile::Peddler,
                          Screen::Shop);
        else if (leave)
            resume();
        flushEvents();
    }

} // namespace hd::app
