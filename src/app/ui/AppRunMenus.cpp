// Menus during a run: the bonfire, the inventory, the forge and the shops
#include "app/core/App.h"

namespace hd::app {

    // At a bonfire: rest, buy levels, inventory (gear changes happen only here)
    void HollowDescentApp::bonfireMenu() {
        hd::Game& g = *m_game;
        beginMenu("bonfire", mge::ui::Anchor::Center, {440, 0});
        mge::ui::TextOptions center;
        center.align = mge::ui::Align::Center;
        m_ui.label("BONFIRE", center);
        // Two halves, so long numbers never push each other out of the panel
        m_ui.beginRow();
        m_ui.nextSize(mge::ui::Size::percent(0.5f), mge::ui::Size::autoSize());
        m_ui.label("Souls " + amount(g.player().souls()), center);
        m_ui.label("Next " + amount(g.player().nextLevelCost()), center);
        m_ui.endLayout();
        const struct {
            hd::Stat stat;
            const char* name;
            const char* effect;
        } stats[] = {{hd::Stat::Vigor, "Vigor", "health"},
                     {hd::Stat::Endurance, "Endurance", "stamina"},
                     {hd::Stat::Strength, "Strength", "heavy"},
                     {hd::Stat::Dexterity, "Dexterity", "light"},
                     {hd::Stat::Intelligence, "Intelligence", "magic"}};
        for (const auto& s : stats) {
            const std::string label =
                std::string(s.name) + " " + std::to_string(g.player().level(s.stat)) + "  (" + s.effect + ")";
            if (m_ui.button(label)) play(g.levelUp(s.stat) ? m_sndRest : m_sndClick, 0.4f);
        }
        note("In hand: " + weaponNeeds(g, g.player().weapon()), true);
        if (m_ui.button("Equipment")) openInventory(Screen::Bonfire);
        if (m_ui.button("Leave") || m_ui.backPressed()) resume();
        endMenu();
        for (const hd::Event& e : g.events()) onEvent(e);
        g.events().clear();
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

    // Inventory: weapons in both hands and the bag, armour by slot, relics, consumables; equipping only
    // works at a bonfire (Game::canChangeGear)
    void HollowDescentApp::inventoryMenu() {
        hd::Game& g = *m_game;
        const bool edit = g.canChangeGear();
        auto pct = [](float f) { return std::to_string(int(std::lround(f * 100.0f))) + "%"; };
        auto pieceNote = [&](hd::ArmorId a, bool slot) {
            const hd::ArmorDef& d = hd::armorDef(a);
            const std::string head = slot ? std::string(hd::armorSlotName(d.slot)) + ":  " : std::string();
            std::string extra;
            if (d.magicBonus > 0.0f) extra += "  mag +" + pct(d.magicBonus);
            if (d.staminaRegen > 0.0f) extra += "  stam +" + pct(d.staminaRegen);
            if (d.backstabBonus > 0.0f) extra += "  crit +" + pct(d.backstabBonus);
            const std::string weight = "  wt " + std::to_string(int(std::lround(d.weight)));
            if (d.slot == hd::ArmorSlot::Shield) // What gets through a block, and what it costs
                return head + "chip " + pct(hd::shieldDef(a).chip) + "  guard " +
                       pct(1.0f / hd::shieldDef(a).stamina) + extra + weight;
            return head + "def " + pct(d.defence) + "  poise " + std::to_string(int(d.poise)) + extra +
                   weight;
        };
        auto weaponName = [](hd::WeaponId w, int level) {
            return std::string(hd::weaponDef(w).name) + (level > 0 ? " +" + std::to_string(level) : "");
        };
        const float load = g.player().loadFactor();
        beginMenu("inventory", mge::ui::Anchor::Center, {760, 0}, mge::ui::Axis::Column, {-180, 10});
        mge::ui::TextOptions center;
        center.align = mge::ui::Align::Center;
        m_ui.label("EQUIPMENT", center);
        note(edit ? "At the bonfire: click a piece to put it on or take it off"
                  : "Gear can only be changed at a bonfire",
             true);
        wrapped("Defence " + pct(g.player().defence()) + "   Poise " +
                std::to_string(int(g.player().poise())) + "   Load " +
                std::to_string(int(std::lround(g.player().equipLoad()))) + " (" +
                (load < 0.34f   ? "light"
                 : load < 0.75f ? "medium"
                                : "heavy") +
                ")   Speed " + pct(g.player().moveSpeed() / g.rules.player.runSpeed));
        m_ui.beginRow();
        m_ui.beginColumn(mge::ui::Size::percent(0.5f));
        m_ui.label("Hands");
        for (int hand = 0; hand < 2; ++hand) {
            const hd::WeaponId w = g.player().weaponIn(hand);
            m_ui.pushId("hand" + std::to_string(hand));
            const std::string text = w == hd::WeaponId::Count ? std::string("(empty)")
                                                              : weaponName(w, g.player().weaponLevelIn(hand));
            if (m_ui.button(text) && edit && !g.storeWeapon(hand)) play(m_sndClick, 0.3f);
            note(w == hd::WeaponId::Count
                     ? std::string(hand == g.player().activeHand() ? "In hand" : "[F] to switch")
                     : weaponNeeds(g, w),
                 false);
            m_ui.popId();
        }
        m_ui.label("Armour");
        for (int slot = 0; slot < hd::kArmorSlotCount; ++slot) {
            const hd::ArmorId a = g.player().armor(hd::ArmorSlot(slot));
            m_ui.pushId("slot" + std::to_string(slot));
            if (m_ui.button(a == hd::ArmorId::Count
                                ? std::string("(no ") + hd::armorSlotName(hd::ArmorSlot(slot)) + ")"
                                : std::string(hd::armorDef(a).name)) &&
                edit)
                g.unequipArmor(hd::ArmorSlot(slot));
            if (a != hd::ArmorId::Count) note(pieceNote(a, false));
            m_ui.popId();
        }
        m_ui.endLayout();
        m_ui.beginColumn(mge::ui::Size::percent(0.5f));
        m_ui.label("Consumables");
        bool anyItem = false;
        for (int i = 0; i < hd::kConsumableCount; ++i) {
            const auto c = hd::Consumable(i);
            if (g.player().consumables(c) == 0) continue;
            anyItem = true;
            m_ui.pushId("item" + std::to_string(i));
            const bool marked = c == g.player().selectedConsumable();
            if (m_ui.button((marked ? "> " : "") + std::string(hd::consumableInfo(c).name) + " x" +
                            std::to_string(g.player().consumables(c))))
                g.selectConsumable(c); // Anywhere, not only at a bonfire
            if (marked) note("[C] " + std::string(hd::consumableInfo(c).description));
            m_ui.popId();
        }
        if (!anyItem) note("None");
        m_ui.label("Bag");
        m_ui.beginScroll("bag", 420.0f);
        if (g.player().storedWeapons().empty() && g.player().storedArmor().empty()) note("Empty");
        for (std::size_t i = 0; i < g.player().storedWeapons().size(); ++i) {
            const hd::StoredWeapon& w = g.player().storedWeapons()[i];
            m_ui.pushId("weapon" + std::to_string(i));
            if (m_ui.button(weaponName(w.weapon, w.level)) && edit) {
                // Into an empty hand, else the one not in use
                const int hand = g.player().weaponIn(1 - g.player().activeHand()) == hd::WeaponId::Count
                                     ? 1 - g.player().activeHand()
                                 : g.player().weaponIn(g.player().activeHand()) == hd::WeaponId::Count
                                     ? g.player().activeHand()
                                     : 1 - g.player().activeHand();
                g.equipWeapon(i, hand);
                m_ui.popId();
                break; // The bag changed
            }
            note(weaponNeeds(g, w.weapon));
            m_ui.popId();
        }
        for (std::size_t i = 0; i < g.player().storedArmor().size(); ++i) {
            const hd::ArmorId a = g.player().storedArmor()[i];
            m_ui.pushId("armor" + std::to_string(i));
            if (m_ui.button(std::string(hd::armorDef(a).name)) && edit) {
                g.equipArmor(i);
                m_ui.popId();
                break;
            }
            note(pieceNote(a, true));
            m_ui.popId();
        }
        m_ui.endScroll();
        m_ui.endLayout();
        m_ui.endLayout();
        if (m_ui.button("Back") || m_ui.backPressed()) {
            m_screen = m_inventoryFrom;
            if (m_screen == Screen::Game) resume();
        }
        endMenu();
        for (const hd::Event& e : g.events()) onEvent(e);
        g.events().clear();
    }

    // The forge: temper the weapon in hand for souls
    void HollowDescentApp::forgeMenu() {
        hd::Game& g = *m_game;
        beginMenu("forge", mge::ui::Anchor::Center, {460, 0});
        mge::ui::TextOptions center;
        center.align = mge::ui::Align::Center;
        m_ui.label("FORGE", center);
        m_ui.label("Souls " + amount(g.player().souls()), center);
        const std::string name =
            std::string(g.player().weaponDef().name) + " +" + std::to_string(g.player().weaponLevel());
        if (g.player().weaponLevel() >= hd::kMaxWeaponLevel) {
            wrapped(name + "  (fully reinforced)");
        } else {
            wrapped(name + "  ->  +" + std::to_string(g.player().weaponLevel() + 1));
            note("+12% damage", true);
            if (m_ui.button("Reinforce  -  " + amount(g.upgradeCost()) + " souls")) {
                if (!g.upgradeWeapon()) play(m_sndClick, 0.3f);
            }
        }
        if (m_ui.button("Leave") || m_ui.backPressed()) resume();
        endMenu();
        for (const hd::Event& e : g.events()) onEvent(e);
        g.events().clear();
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
        case hd::OfferKind::Armor: {
            const hd::ArmorDef& d = hd::armorDef(offer.armor);
            auto pct = [](float f) { return std::to_string(int(std::lround(f * 100.0f))) + "%"; };
            std::string text = std::string(hd::armorSlotName(d.slot)) + " - ";
            if (d.slot == hd::ArmorSlot::Shield)
                text += "chip " + pct(hd::shieldDef(offer.armor).chip) + " guard " +
                        pct(1.0f / hd::shieldDef(offer.armor).stamina);
            else
                text += "def " + pct(d.defence) + " poise " + std::to_string(int(d.poise));
            if (d.magicBonus > 0.0f) text += " mag +" + pct(d.magicBonus);
            if (d.staminaRegen > 0.0f) text += " stam +" + pct(d.staminaRegen);
            if (d.backstabBonus > 0.0f) text += " crit +" + pct(d.backstabBonus);
            return {std::string(d.name), text};
        }
        case hd::OfferKind::Weapon: {
            const hd::WeaponDef& w = hd::weaponDef(offer.weapon);
            const char* grip = w.grip == hd::Grip::TwoHanded ? "2H"
                               : w.grip == hd::Grip::Dual    ? "Dual"
                               : w.grip == hd::Grip::Magic   ? "Magic"
                                                             : "1H";
            return {std::string(w.name), std::string(grip) + "  " + weaponNeeds(*m_game, offer.weapon)};
        }
        case hd::OfferKind::WeaponUpgrade: {
            const std::string w(m_game->player().weaponDef().name);
            if (m_game->player().weaponLevel() >= hd::kMaxWeaponLevel)
                return {"Temper the " + w, "Fully reinforced"};
            return {"Temper the " + w,
                    "Your " + w + " becomes +" + std::to_string(m_game->player().weaponLevel() + 1)};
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
        beginMenu("shop", mge::ui::Anchor::Center, {560, 0});
        mge::ui::TextOptions center;
        center.align = mge::ui::Align::Center;
        m_ui.label(altar ? "SOUL ALTAR" : "THE PEDDLER", center);
        wrapped(m_shopLine);
        m_ui.label("Souls " + amount(g.player().souls()), center);
        const std::vector<hd::ShopItem>& stock = g.stock(m_shop);
        m_ui.beginScroll("shop_wares", 360.0f);
        for (std::size_t i = 0; i < stock.size(); ++i) {
            const auto [name, text] = offerText(stock[i].offer);
            m_ui.pushId("ware" + std::to_string(i));
            const bool maxed = stock[i].offer.kind == hd::OfferKind::WeaponUpgrade &&
                               g.player().weaponLevel() >= hd::kMaxWeaponLevel;
            if (stock[i].sold || maxed) {
                note(name + (stock[i].sold ? "  (sold)" : ""));
            } else if (m_ui.button(name + "  -  " + amount(g.price(m_shop, i)))) {
                if (!g.buy(m_shop, i)) {
                    play(m_sndClick, 0.3f);
                    if (!altar) m_shopLine = std::string(hd::lore::kPeddlerTooPoor);
                }
            }
            note(text);
            m_ui.popId();
        }
        if (stock.empty()) note("Nothing left");
        m_ui.endScroll();
        if (!altar && m_ui.button("Talk"))
            startDialogue(hd::lore::peddlerDialogue(g.depth(), g.player().race()), VoiceProfile::Peddler,
                          Screen::Shop);
        if (m_ui.button("Leave") || m_ui.backPressed()) resume();
        endMenu();
        for (const hd::Event& e : g.events()) onEvent(e);
        g.events().clear();
    }

} // namespace hd::app
