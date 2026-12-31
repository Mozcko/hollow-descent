// Consumables and the shops (soul altar, the Peddler)
#include "game/run/Game.h"
#include "game/core/GameMath.h"

#include <mge/core/Random.h>
#include <mge/core/ai/Perception.h>
#include <mge/physics/CapsuleCharacterController.h>

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

    // Is the hero close enough to this floor's altar / Peddler to use it?
    bool Game::nearShop(Shop shop) const {
        const bool altar = shop == Shop::Altar;
        if (altar ? !m_dungeon.hasAltar() : !m_dungeon.hasMerchant()) return false;
        return flatDistance(m_player.m_position, altar ? m_dungeon.altar() : m_dungeon.merchant()) <
               rules.player.interactRadius + (altar ? 0.2f : 0.6f);
    }

    // Fills the floor's shops when it starts. Seeded by run and depth, so a floor's shop is always the same.
    // Prices grow with depth (Rules::shopPrice)
    void Game::stockShops() {
        mge::Pcg32 rng(mge::hash3i(int(m_runSeed), m_depth, 0, 0x5409u));
        // A relic of that rarity not yet in this list (nor a unique one the hero has); empty if none is left
        auto relic = [&](Rarity rarity, const std::vector<ShopItem>& already) {
            std::vector<Relic> pool;
            for (int i = 0; i < kRelicCount; ++i) {
                const Relic r = Relic(i);
                const bool listed = std::any_of(already.begin(), already.end(), [&](const ShopItem& s) {
                    return s.offer.kind == OfferKind::Relic && s.offer.relic == r;
                });
                if (offered(r) && relicInfo(r).rarity == rarity && !listed &&
                    !(relicInfo(r).kind == RelicKind::Unique && m_player.hasRelic(r)))
                    pool.push_back(r);
            }
            ShopItem s;
            if (pool.empty()) return s;
            s.offer = {OfferKind::Relic, pool[rng.nextBounded(std::uint32_t(pool.size()))]};
            s.price = Rules::shopPrice(
                rarity == Rarity::Rare ? Rules::kRareRelicPrice : Rules::kCommonRelicPrice, m_depth);
            return s;
        };
        // `count` of a random consumable
        auto consumable = [&](int count) {
            ShopItem s;
            s.offer.kind = OfferKind::Consumable;
            s.offer.item = Consumable(rng.nextBounded(std::uint32_t(kConsumableCount)));
            s.offer.count = count;
            s.price = Rules::shopPrice(consumableInfo(s.offer.item).price * count, m_depth);
            return s;
        };
        // Skips the empty item `relic` returns when its pool ran out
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
        // The Peddler: consumables, a relic, 1 modular armor/robe piece, 1 weapon, and tempering
        if (m_dungeon.hasMerchant()) {
            std::vector<ShopItem>& m = m_stock[std::size_t(Shop::Merchant)];
            for (int k = 0; k < 3; ++k) {
                ShopItem s = consumable(1 + int(rng.nextBounded(2)));
                const bool same = std::any_of(
                    m.begin(), m.end(), [&](const ShopItem& o) { return o.offer.item == s.offer.item; });
                if (!same) add(m, s);
            }
            add(m, relic(Rarity::Common, m));
            // Modular armor or robe piece (any class can buy & equip!)
            ShopItem armItem;
            armItem.offer.kind = OfferKind::Armor;
            armItem.offer.armor = randomArmor(rng.nextU32());
            armItem.price = Rules::shopPrice(armorDef(armItem.offer.armor).price, m_depth);
            m.push_back(armItem);
            // Weapon for any build
            ShopItem wpnItem;
            wpnItem.offer.kind = OfferKind::Weapon;
            wpnItem.offer.weapon = WeaponId(rng.nextBounded(std::uint32_t(kWeaponCount)));
            wpnItem.price = Rules::shopPrice(260, m_depth);
            m.push_back(wpnItem);
            ShopItem temper;
            temper.offer.kind = OfferKind::WeaponUpgrade;
            temper.price = 0; // Priced when bought: it depends on the weapon in hand
            m.push_back(temper);
        }
    }

    // Buys item `index` of a shop with souls. False when it can't (far, sold, too poor, weapon at max level)
    bool Game::buy(Shop shop, std::size_t index) {
        std::vector<ShopItem>& list = m_stock[std::size_t(shop)];
        if (index >= list.size() || !nearShop(shop) || m_player.dead()) return false;
        ShopItem& s = list[index];
        const bool temper = s.offer.kind == OfferKind::WeaponUpgrade;
        // The tempering is the only thing he sells again and again; the rest goes once
        const int cost = price(shop, index);
        if (s.sold || m_player.m_souls < cost) return false;
        if (temper && m_player.weaponLevel() >= kMaxWeaponLevel) return false;
        m_player.m_souls -= cost;
        switch (s.offer.kind) {
        case OfferKind::Relic:
            addRelic(s.offer.relic);
            m_events.push_back({EventKind::RelicChosen, m_player.m_position, int(s.offer.relic)});
            break;
        case OfferKind::Consumable: addConsumable(s.offer.item, s.offer.count); break;
        case OfferKind::Armor:
            m_player.m_storedArmor.push_back(s.offer.armor);
            m_events.push_back({EventKind::ArmorTaken, m_player.m_position, int(s.offer.armor)});
            break;
        case OfferKind::Weapon:
            m_player.m_storedWeapons.push_back({s.offer.weapon, 0});
            m_events.push_back({EventKind::WeaponTaken, m_player.m_position, int(s.offer.weapon)});
            break;
        case OfferKind::WeaponUpgrade: {
            int& level = m_player.m_weaponLevels[std::size_t(m_player.m_slot)];
            ++level;
            m_events.push_back({EventKind::WeaponUpgraded, m_player.m_position, level});
            break;
        }
        case OfferKind::Pact:
        case OfferKind::Souls: break;
        }
        if (!temper) s.sold = true;
        m_events.push_back({EventKind::Bought, m_player.m_position, int(index)});
        return true;
    }

    // What an item costs right now (reduced by Miser's Coin & Pact Signet)
    int Game::price(Shop shop, std::size_t index) const {
        const std::vector<ShopItem>& list = m_stock[std::size_t(shop)];
        if (index >= list.size()) return 0;
        // The Peddler's tempering follows the weapon in hand: a quarter more than the forge
        const int base =
            list[index].offer.kind == OfferKind::WeaponUpgrade ? upgradeCost() * 5 / 4 : list[index].price;
        float mult = 1.0f - 0.15f * m_player.relicScale(Relic::MiserCoin);
        if (m_pactSignet) mult *= 0.8f;
        mult *= 1.0f + m_player.bonus(Bonus::Price);
        // The tempering already carries it, from the forge's price
        if (descends(Descent::DearSouls) && list[index].offer.kind != OfferKind::WeaponUpgrade) mult *= 1.35f;
        return std::max(1, int(float(base) * std::max(0.35f, mult) + 0.5f));
    }

    // Picks the consumable the Item button uses (Count = none)
    void Game::selectConsumable(Consumable c) {
        if (c == Consumable::Count || m_player.consumables(c) > 0) m_player.m_selected = c;
    }

    // Puts consumables in the bag (each kind stacks up to kMaxConsumables); selects it if nothing was
    // selected
    void Game::addConsumable(Consumable c, int count) {
        if (c == Consumable::Count || count <= 0) return;
        std::uint8_t& n = m_player.m_consumables[std::size_t(c)];
        n = std::uint8_t(std::min(kMaxConsumables, int(n) + count));
        if (m_player.m_selected == Consumable::Count || m_player.consumables(m_player.m_selected) == 0)
            m_player.m_selected = c;
        m_events.push_back({EventKind::ConsumableTaken, m_player.m_position, int(c)});
    }

    // The consumable's effect, at the moment it lands in the use / throw action (Player::update).
    // Buffs set a timer; thrown ones become bolts (Bolt, flown by updateBolts). Numbers in Rules.h
    // (ConsumableRules); thrown damage grows with depth and the hero's damage multipliers
    void Game::applyConsumable(Consumable c) {
        const ConsumableRules& ir = rules.items;
        const float depthScale = 1.0f + ir.perDepth * float(m_depth - 1);
        const glm::vec3 forward(std::sin(m_player.m_yaw), 0.0f, std::cos(m_player.m_yaw));
        const glm::vec3 hand = m_player.m_position + forward * 0.5f + glm::vec3(0.0f, 1.4f, 0.0f);
        switch (c) {
        case Consumable::EmberOil: m_player.m_oilTimer = ir.oilTime; break;
        case Consumable::AshWard: m_player.m_wardTimer = ir.wardTime; break;
        case Consumable::SoulLure: m_player.m_soulLure = true; break;
        case Consumable::ClearDraught:
            m_player.m_stamina = m_player.maxStamina();
            m_player.m_draughtTimer = ir.draughtTime;
            break;
        case Consumable::Firebomb:
            m_bolts.push_back({hand, forward * ir.bombSpeed + glm::vec3(0.0f, ir.bombLift, 0.0f),
                               ir.bombDamage * depthScale * m_player.damageMultiplier(DamageType::Magic),
                               3.0f, true, BoltKind::Firebomb});
            break;
        case Consumable::ThrowingKnife:
            m_bolts.push_back({hand, forward * ir.knifeSpeed,
                               ir.knifeDamage * depthScale * m_player.damageMultiplier(DamageType::Physical),
                               1.5f, true, BoltKind::Knife});
            break;
        case Consumable::FrostFlask:
            m_bolts.push_back({hand, forward * ir.bombSpeed + glm::vec3(0.0f, ir.bombLift, 0.0f),
                               ir.frostDamage * depthScale * m_player.damageMultiplier(DamageType::Magic),
                               3.0f, true, BoltKind::FrostFlask});
            break;
        case Consumable::IronElixir: m_player.m_ironTimer = ir.ironTime; break;
        case Consumable::ArcaneTonic: m_player.m_arcaneTimer = ir.arcaneTime; break;
        case Consumable::SoulShard: m_player.m_souls += int(float(ir.shardSouls) * depthScale); break;
        case Consumable::VenomDart:
            m_bolts.push_back({hand, forward * ir.knifeSpeed,
                               ir.venomDamage * depthScale * m_player.damageMultiplier(DamageType::Physical),
                               1.5f, true, BoltKind::VenomDart});
            break;
        case Consumable::Count: return;
        }
        m_events.push_back({EventKind::ConsumableUsed, m_player.m_position, int(c)});
    }

    // A thrown flask/bomb lands: firebomb bursts in flame, frost flask chills & slows, acid bomb hurts hero
    void Game::burst(const Bolt& bomb) {
        const ConsumableRules& ir = rules.items;
        glm::vec3 at = bomb.position;
        at.y = m_player.m_position.y; // On the floor (the floors are flat)
        if (bomb.kind == BoltKind::FrostFlask) {
            m_events.push_back({EventKind::Nova, at, int(ir.frostRadius * 10.0f)});
            for (std::size_t i = 0; i < m_enemies.size(); ++i) {
                Enemy& e = m_enemies[i];
                if (!e.alive() || flatDistance(e.position, at) > ir.frostRadius + rules.stats(e.kind).radius)
                    continue;
                damageEnemy(i, bomb.damage, false, at);
                applyStatus(i, Status::Frost, ir.frostSlowTime, 1.0f);
            }
            return;
        }
        if (bomb.kind == BoltKind::AcidBomb) {
            explode(at, 2.2f, bomb.damage, true, rules.stats(EnemyKind::Spitter).name);
            m_hazards.push_back({at, 1.8f, 3.5f, true});
            return;
        }
        explode(at, ir.bombRadius, bomb.damage, false);
        m_hazards.push_back({at, ir.bombFireRadius, ir.bombFireTime, false});
    }

} // namespace hd
