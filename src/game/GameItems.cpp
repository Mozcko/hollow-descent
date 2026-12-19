// Consumables and the shops (soul altar, the Peddler)
#include "game/Game.h"
#include "game/GameMath.h"

#include <mge/core/Random.h>
#include <mge/core/ai/Perception.h>
#include <mge/physics/CapsuleCharacterController.h>

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

    bool Game::nearShop(Shop shop) const {
        const bool altar = shop == Shop::Altar;
        if (altar ? !m_dungeon.hasAltar() : !m_dungeon.hasMerchant()) return false;
        return flatDistance(m_position, altar ? m_dungeon.altar() : m_dungeon.merchant()) <
               rules.player.interactRadius + (altar ? 0.2f : 0.6f);
    }

    void Game::stockShops() {
        mge::Pcg32 rng(mge::hash3i(int(m_runSeed), m_depth, 0, 0x5409u));
        auto relic = [&](Rarity rarity, const std::vector<ShopItem>& already) {
            std::vector<Relic> pool;
            for (int i = 0; i < kRelicCount; ++i) {
                const Relic r = Relic(i);
                const bool listed = std::any_of(already.begin(), already.end(), [&](const ShopItem& s) {
                    return s.offer.kind == OfferKind::Relic && s.offer.relic == r;
                });
                if (relicInfo(r).rarity == rarity && !listed &&
                    !(relicInfo(r).kind == RelicKind::Unique && hasRelic(r)))
                    pool.push_back(r);
            }
            ShopItem s;
            if (pool.empty()) return s;
            s.offer = {OfferKind::Relic, pool[rng.nextBounded(std::uint32_t(pool.size()))]};
            s.price = Rules::shopPrice(
                rarity == Rarity::Rare ? Rules::kRareRelicPrice : Rules::kCommonRelicPrice, m_depth);
            return s;
        };
        auto consumable = [&](int count) {
            ShopItem s;
            s.offer.kind = OfferKind::Consumable;
            s.offer.item = Consumable(rng.nextBounded(std::uint32_t(kConsumableCount)));
            s.offer.count = count;
            s.price = Rules::shopPrice(consumableInfo(s.offer.item).price * count, m_depth);
            return s;
        };
        auto add = [](std::vector<ShopItem>& list, const ShopItem& s) {
            if (s.offer.kind != OfferKind::Souls) list.push_back(s);
        };
        for (std::vector<ShopItem>& list : m_stock) list.clear();
        // The altar: two relics (one may be rare) and a few of a consumable
        if (m_dungeon.hasAltar()) {
            std::vector<ShopItem>& a = m_stock[std::size_t(Shop::Altar)];
            add(a, relic(Rarity::Common, a));
            add(a, relic(rng.nextFloat01() < 0.4f ? Rarity::Rare : Rarity::Common, a));
            add(a, consumable(2));
        }
        // The Peddler: consumables, a relic, and he will temper your weapon (for more than the forge)
        if (m_dungeon.hasMerchant()) {
            std::vector<ShopItem>& m = m_stock[std::size_t(Shop::Merchant)];
            for (int k = 0; k < 3; ++k) {
                ShopItem s = consumable(1 + int(rng.nextBounded(2)));
                const bool same = std::any_of(
                    m.begin(), m.end(), [&](const ShopItem& o) { return o.offer.item == s.offer.item; });
                if (!same) add(m, s);
            }
            add(m, relic(Rarity::Common, m));
            ShopItem temper;
            temper.offer.kind = OfferKind::WeaponUpgrade;
            temper.price = 0; // Priced when bought: it depends on the weapon in hand
            m.push_back(temper);
        }
    }

    bool Game::buy(Shop shop, std::size_t index) {
        std::vector<ShopItem>& list = m_stock[std::size_t(shop)];
        if (index >= list.size() || !nearShop(shop) || dead()) return false;
        ShopItem& s = list[index];
        const bool temper = s.offer.kind == OfferKind::WeaponUpgrade;
        // The tempering is the only thing he sells again and again; the rest goes once
        const int cost = price(shop, index);
        if (s.sold || m_souls < cost) return false;
        if (temper && weaponLevel() >= kMaxWeaponLevel) return false;
        m_souls -= cost;
        switch (s.offer.kind) {
        case OfferKind::Relic:
            addRelic(s.offer.relic);
            m_events.push_back({EventKind::RelicChosen, m_position, int(s.offer.relic)});
            break;
        case OfferKind::Consumable: addConsumable(s.offer.item, s.offer.count); break;
        case OfferKind::WeaponUpgrade: {
            int& level = m_weaponLevels[std::size_t(m_slot)];
            ++level;
            m_events.push_back({EventKind::WeaponUpgraded, m_position, level});
            break;
        }
        case OfferKind::Souls: break;
        }
        if (!temper) s.sold = true;
        m_events.push_back({EventKind::Bought, m_position, int(index)});
        return true;
    }

    int Game::price(Shop shop, std::size_t index) const {
        const std::vector<ShopItem>& list = m_stock[std::size_t(shop)];
        if (index >= list.size()) return 0;
        // The Peddler's tempering follows the weapon in hand: a quarter more than the forge
        if (list[index].offer.kind == OfferKind::WeaponUpgrade) return upgradeCost() * 5 / 4;
        return list[index].price;
    }

    void Game::selectConsumable(Consumable c) {
        if (c == Consumable::Count || consumables(c) > 0) m_selected = c;
    }

    void Game::addConsumable(Consumable c, int count) {
        if (c == Consumable::Count || count <= 0) return;
        std::uint8_t& n = m_consumables[std::size_t(c)];
        n = std::uint8_t(std::min(kMaxConsumables, int(n) + count));
        if (m_selected == Consumable::Count || consumables(m_selected) == 0) m_selected = c;
        m_events.push_back({EventKind::ConsumableTaken, m_position, int(c)});
    }

    void Game::applyConsumable(Consumable c) {
        const ConsumableRules& ir = rules.items;
        const float depthScale = 1.0f + ir.perDepth * float(m_depth - 1);
        const glm::vec3 forward(std::sin(m_yaw), 0.0f, std::cos(m_yaw));
        const glm::vec3 hand = m_position + forward * 0.5f + glm::vec3(0.0f, 1.4f, 0.0f);
        switch (c) {
        case Consumable::EmberOil: m_oilTimer = ir.oilTime; break;
        case Consumable::AshWard: m_wardTimer = ir.wardTime; break;
        case Consumable::SoulLure: m_soulLure = true; break;
        case Consumable::ClearDraught:
            m_stamina = maxStamina();
            m_draughtTimer = ir.draughtTime;
            break;
        case Consumable::Firebomb:
            m_bolts.push_back({hand, forward * ir.bombSpeed + glm::vec3(0.0f, ir.bombLift, 0.0f),
                               ir.bombDamage * depthScale * damageMultiplier(DamageType::Magic), 3.0f, true,
                               BoltKind::Firebomb});
            break;
        case Consumable::ThrowingKnife:
            m_bolts.push_back({hand, forward * ir.knifeSpeed,
                               ir.knifeDamage * depthScale * damageMultiplier(DamageType::Physical), 1.5f,
                               true, BoltKind::Knife});
            break;
        case Consumable::Count: return;
        }
        m_events.push_back({EventKind::ConsumableUsed, m_position, int(c)});
    }

    void Game::burst(const Bolt& bomb) {
        const ConsumableRules& ir = rules.items;
        glm::vec3 at = bomb.position;
        at.y = m_position.y; // Flames on the floor (the floors are flat)
        explode(at, ir.bombRadius, bomb.damage, false);
        m_hazards.push_back({at, ir.bombFireRadius, ir.bombFireTime, false});
    }

} // namespace hd
