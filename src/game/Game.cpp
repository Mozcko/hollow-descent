#include "game/Game.h"

#include <mge/core/Random.h>
#include <mge/core/ai/Perception.h>
#include <mge/physics/CapsuleCharacterController.h>

#include <algorithm>
#include <cmath>

namespace hd {

    namespace {
        constexpr float kPi = 3.14159265f;

        float wrapAngle(float a) {
            while (a > kPi) a -= 2.0f * kPi;
            while (a < -kPi) a += 2.0f * kPi;
            return a;
        }
        float approachAngle(float from, float to, float maxStep) {
            return from + std::clamp(wrapAngle(to - from), -maxStep, maxStep);
        }
        float yawOf(const glm::vec3& v) {
            return std::atan2(v.x, v.z);
        }
        float flatDistance(const glm::vec3& a, const glm::vec3& b) {
            return glm::length(glm::vec2(a.x - b.x, a.z - b.z));
        }
        glm::vec3 flatDir(const glm::vec3& from, const glm::vec3& to) {
            glm::vec3 d = to - from;
            d.y = 0.0f;
            const float l = glm::length(d);
            return l > 1e-4f ? d / l : glm::vec3(0.0f, 0.0f, 1.0f);
        }
        // Target in front within reach and the cone
        bool inReach(const glm::vec3& from, float yaw, const glm::vec3& target, float reach,
                     float coneDegrees) {
            const glm::vec3 d = target - from;
            const float dist = glm::length(glm::vec2(d.x, d.z));
            if (dist > reach) return false;
            if (dist < 0.5f || coneDegrees >= 360.0f) return true;
            return std::abs(wrapAngle(yawOf(d) - yaw)) <= glm::radians(coneDegrees) * 0.5f;
        }
        float chestHeight(float scale) {
            return 1.1f * scale;
        }
    } // namespace

    Game::Game(std::uint32_t runSeed, RunConfig config) : m_runSeed(runSeed), m_config(config) {
        m_weapons = {classDef().weapon, WeaponId::Count};
        m_armor = classDef().armor;
        m_health = maxHealth();
        m_stamina = maxStamina();
        m_flasks = maxFlasks();
        const int act = std::clamp(config.startAct, 0, kStartingActs - 1);
        startFloor(firstDepthOfAct(act));
        // A late start catches up: relic picks and souls for levels
        m_souls = 450 * act;
        for (int i = 0; i < 2 * act; ++i) offerRelics(RelicSource::StartBoon, 100 + i);
    }

    // --- Derived stats ---

    float Game::maxHealth() const {
        const PlayerRules& pr = rules.player;
        return raceDef().health * (pr.baseHealth + pr.healthPerVigor * float(level(Stat::Vigor))) +
               30.0f * relicScale(Relic::EmberHeart);
    }
    float Game::maxStamina() const {
        return rules.player.baseStamina + rules.player.staminaPerEndurance * float(level(Stat::Endurance));
    }
    int Game::maxFlasks() const {
        if (hasRelic(Relic::VampirePact)) return 0;
        return rules.player.flasks + relicCopies(Relic::DeepFlask);
    }
    float Game::damageMultiplier(DamageType type) const {
        const float race = type == DamageType::Magic ? raceDef().magicDamage : raceDef().physicalDamage;
        float m = race;
        m *= 1.0f + 0.15f * relicScale(Relic::Whetstone);
        if (m_oilTimer > 0.0f) m *= rules.items.oilDamage;
        if (hasRelic(Relic::GlassSoul)) m *= 2.0f;
        if (hasRelic(Relic::HollowCrown)) m *= 1.3f;
        if (hasRelic(Relic::BerserkerBrand))
            m *= 1.0f + 0.5f * relicScale(Relic::BerserkerBrand) *
                            (1.0f - std::clamp(m_health / maxHealth(), 0.0f, 1.0f));
        return m;
    }
    float Game::moveSpeed() const {
        const PlayerRules& pr = rules.player;
        return pr.runSpeed * raceDef().speed * (pr.lightSpeed - pr.loadSpeedLoss * loadFactor()) *
               (1.0f + 0.1f * relicScale(Relic::SwiftBoots));
    }
    int Game::levelsBought() const {
        int n = 0;
        for (const int l : m_levels) n += l;
        return n;
    }
    float Game::attributeFactor(WeaponId w) const {
        const PlayerRules& pr = rules.player;
        const WeaponScaling& ws = weaponScaling(w);
        float bonus = 0.0f;
        int missing = 0;
        for (std::size_t i = 0; i < 3; ++i) {
            const int have = level(Stat(int(Stat::Strength) + int(i)));
            const int need = ws.requirement[i];
            if (have < need)
                missing += need - have;
            else
                bonus += ws.scaling[i] * float(have - need);
        }
        const float penalty = std::max(pr.minRequirementFactor, 1.0f - pr.penaltyPerMissing * float(missing));
        return (1.0f + pr.damagePerPoint * bonus) * penalty;
    }
    bool Game::meetsRequirements(WeaponId w) const {
        const WeaponScaling& ws = weaponScaling(w);
        for (std::size_t i = 0; i < 3; ++i)
            if (level(Stat(int(Stat::Strength) + int(i))) < ws.requirement[i]) return false;
        return true;
    }
    DamageType Game::weaponDamageType() const {
        return weaponDef().grip == Grip::Magic ? DamageType::Magic : DamageType::Physical;
    }
    float Game::defence() const {
        float d = 0.0f;
        for (const ArmorId a : m_armor)
            if (a != ArmorId::Count) d += armorDef(a).defence;
        return d;
    }
    float Game::poise() const {
        float p = 0.0f;
        for (const ArmorId a : m_armor)
            if (a != ArmorId::Count) p += armorDef(a).poise;
        return p * classDef().poise;
    }
    float Game::equipLoad() const {
        float w = 0.0f;
        for (const ArmorId a : m_armor)
            if (a != ArmorId::Count) w += armorDef(a).weight;
        return w;
    }
    float Game::loadFactor() const {
        return std::clamp(equipLoad() / rules.player.heavyLoad, 0.0f, 1.0f);
    }
    float Game::rollSpeed() const {
        const PlayerRules& pr = rules.player;
        return pr.rollSpeed * (pr.lightRoll - pr.loadRollLoss * loadFactor());
    }

    ArmorId Game::randomArmor(std::uint32_t seed) const {
        mge::Pcg32 rng(seed);
        const float roll = rng.nextFloat01() + 0.25f * float(actOf(m_depth));
        const int set = roll < 0.5f ? 0 : roll < 0.95f ? 1 : 2; // Leather, chain, plate
        return armorPiece(ArmorSlot(rng.nextBounded(kArmorSlotCount)), set);
    }

    // --- Gear (only at a bonfire) ---

    bool Game::canChangeGear() const {
        return nearBonfire() && !dead() && m_action == PlayerAction::Move && !bossFight();
    }
    bool Game::equipArmor(std::size_t bagIndex) {
        if (!canChangeGear() || bagIndex >= m_storedArmor.size()) return false;
        const ArmorId piece = m_storedArmor[bagIndex];
        ArmorId& slot = m_armor[std::size_t(armorDef(piece).slot)];
        m_storedArmor.erase(m_storedArmor.begin() + std::ptrdiff_t(bagIndex));
        if (slot != ArmorId::Count) m_storedArmor.push_back(slot);
        slot = piece;
        m_events.push_back({EventKind::GearChanged, m_position});
        return true;
    }
    bool Game::unequipArmor(ArmorSlot s) {
        ArmorId& slot = m_armor[std::size_t(s)];
        if (!canChangeGear() || slot == ArmorId::Count) return false;
        m_storedArmor.push_back(slot);
        slot = ArmorId::Count;
        m_events.push_back({EventKind::GearChanged, m_position});
        return true;
    }
    bool Game::equipWeapon(std::size_t bagIndex, int hand) {
        if (!canChangeGear() || bagIndex >= m_storedWeapons.size() || hand < 0 || hand > 1) return false;
        const StoredWeapon w = m_storedWeapons[bagIndex];
        m_storedWeapons.erase(m_storedWeapons.begin() + std::ptrdiff_t(bagIndex));
        const auto h = std::size_t(hand);
        if (m_weapons[h] != WeaponId::Count) m_storedWeapons.push_back({m_weapons[h], m_weaponLevels[h]});
        m_weapons[h] = w.weapon;
        m_weaponLevels[h] = w.level;
        m_comboStep = 0;
        m_events.push_back({EventKind::GearChanged, m_position});
        return true;
    }
    bool Game::storeWeapon(int hand) {
        if (!canChangeGear() || hand < 0 || hand > 1) return false;
        const auto h = std::size_t(hand);
        if (m_weapons[h] == WeaponId::Count || m_weapons[1 - h] == WeaponId::Count) return false;
        m_storedWeapons.push_back({m_weapons[h], m_weaponLevels[h]});
        m_weapons[h] = WeaponId::Count;
        m_weaponLevels[h] = 0;
        m_slot = int(1 - h); // The other hand holds the weapon now
        m_comboStep = 0;
        m_events.push_back({EventKind::GearChanged, m_position});
        return true;
    }

    float Game::attackDamage(const AttackDef& a) const {
        return a.damage * damageMultiplier(weaponDamageType()) * attributeFactor(weapon()) *
               Rules::forgeDamage(weaponLevel());
    }
    float Game::attackCost(const AttackDef& a) const {
        return a.cost * (weaponDef().grip == Grip::Magic ? classDef().spellCost : 1.0f);
    }
    const AttackDef& Game::currentAttack() const {
        const WeaponDef& w = weaponDef();
        if (m_action == PlayerAction::LightAttack) return w.combo[std::size_t(std::clamp(m_comboStep, 0, 2))];
        return w.heavy;
    }
    std::vector<Relic> Game::relics() const {
        std::vector<Relic> out;
        for (int i = 0; i < kRelicCount; ++i)
            if (hasRelic(Relic(i))) out.push_back(Relic(i));
        return out;
    }

    bool Game::bossAlive() const {
        return m_boss >= 0 && m_enemies[std::size_t(m_boss)].alive();
    }

    bool Game::invulnerable() const {
        if (m_action == PlayerAction::Riposte) return true;
        const float end = rules.player.rollIFrameEnd + 0.12f * relicScale(Relic::FeatherStep);
        return m_action == PlayerAction::Roll && m_actionTime >= rules.player.rollIFrameStart &&
               m_actionTime < end;
    }

    bool Game::nearForge() const {
        return m_dungeon.hasForge() &&
               flatDistance(m_position, m_dungeon.forge()) < rules.player.interactRadius + 0.6f;
    }

    bool Game::upgradeWeapon() {
        int& level = m_weaponLevels[std::size_t(m_slot)];
        if (!nearForge() || dead() || level >= kMaxWeaponLevel || m_souls < upgradeCost()) return false;
        m_souls -= upgradeCost();
        ++level;
        m_events.push_back({EventKind::WeaponUpgraded, m_dungeon.forge(), level});
        return true;
    }

    bool Game::nearBonfire() const {
        return flatDistance(m_position, m_dungeon.bonfire()) < rules.player.interactRadius;
    }

    bool Game::seen(const glm::ivec2& c) const {
        if (c.x < 0 || c.y < 0 || c.x >= m_dungeon.width() || c.y >= m_dungeon.height()) return false;
        return m_seen[std::size_t(c.y * m_dungeon.width() + c.x)] != 0;
    }

    int Game::trapState(std::size_t trap) const {
        const SpikeTrap& t = m_dungeon.traps()[trap];
        const float c = std::fmod(m_time + t.phase, rules.spikePeriod);
        return c < rules.spikeWarn ? 0 : (c < rules.spikeUp ? 1 : 2);
    }

    float Game::windupTime(const Enemy& e) const {
        float t = rules.stats(e.kind).windup;
        switch (e.ability) {
        case Ability::Slam: t *= 1.15f; break;
        case Ability::Dash: t = 0.55f; break;
        case Ability::Summon: t = 1.2f; break;
        default: break;
        }
        if (e.elite == Elite::Swift) t *= 0.7f;
        if (e.combo > 0) t *= 0.6f;
        if (e.phase2) t *= 0.8f;
        return t;
    }

    Game::Interaction Game::interaction() const {
        if (dead()) return Interaction::None;
        const float r = rules.player.interactRadius;
        for (const Chest& c : m_chests)
            if (!c.opened && flatDistance(m_position, c.position) < r) return Interaction::Chest;
        for (const WeaponPickup& w : m_weaponPickups)
            if (!w.taken && flatDistance(m_position, w.position) < r * 0.8f) return Interaction::Weapon;
        for (const ArmorPickup& a : m_armorPickups)
            if (!a.taken && flatDistance(m_position, a.position) < r * 0.8f) return Interaction::Armor;
        if (nearForge()) return Interaction::Forge;
        if (nearShop(Shop::Altar)) return Interaction::Altar;
        if (nearShop(Shop::Merchant)) return Interaction::Merchant;
        if (nearBonfire()) return Interaction::Bonfire;
        if (flatDistance(m_position, m_dungeon.trapdoor()) < r && !bossAlive()) return Interaction::Descend;
        return Interaction::None;
    }

    // --- Floors ---

    void Game::startFloor(int depth) {
        m_depth = depth;
        m_dungeon = Dungeon::generate(m_runSeed, depth);
        clearEnemies();
        for (const EnemySpawn& s : m_dungeon.enemies()) {
            addEnemy(s.kind, s.position, s.yaw, s.elite);
            m_enemies.back().room = s.room;
        }
        m_bolts.clear();
        m_hazards.clear();
        m_pickups.clear();
        m_chests.clear();
        for (const ChestSpawn& c : m_dungeon.chests()) m_chests.push_back({c.position, c.yaw, c.kind, false});
        m_weaponPickups.clear();
        m_armorPickups.clear();
        for (std::size_t i = 0; i < m_dungeon.weapons().size(); ++i) {
            const WeaponSpawn& w = m_dungeon.weapons()[i];
            mge::Pcg32 rng(mge::hash3i(int(m_runSeed), depth, int(i), 0xa77u));
            if (rng.nextFloat01() < 0.5f)
                m_armorPickups.push_back({w.position, randomArmor(rng.nextU32()), false});
            else
                m_weaponPickups.push_back({w.position, w.weapon, false});
        }
        m_items.clear();
        for (const ItemSpawn& it : m_dungeon.items())
            m_items.push_back(
                {it.position, it.kind == ItemKind::Lantern && m_lantern ? ItemKind::Map : it.kind, false});
        m_mapRevealed = false;
        m_compass = false;
        m_seen.assign(std::size_t(m_dungeon.width() * m_dungeon.height()), 0);
        m_trapCooldown.assign(m_dungeon.traps().size(), 0.0f);
        m_rested = false;
        m_bossFight = false;
        m_secondWindsUsed = 0;
        m_soulLure = false;
        stockShops();
        m_position = m_dungeon.playerStart();
        m_yaw = kPi;
        m_verticalSpeed = 0.0f;
        m_grounded = true;
        m_action = PlayerAction::Move;
        m_actionTime = 0.0f;
        m_comboStep = 0;
        markSeen();
    }

    void Game::clearEnemies() {
        m_enemies.clear();
        m_hitThisSwing.clear();
        m_boss = -1;
    }

    void Game::addEnemy(EnemyKind kind, const glm::vec3& position, float yaw, Elite elite) {
        Enemy e;
        e.kind = kind;
        e.elite = elite;
        e.position = position;
        e.home = position;
        e.wanderTarget = position;
        e.yaw = yaw;
        e.maxHealth = rules.scaledHealth(kind, m_depth) * (elite != Elite::None ? 1.6f : 1.0f) *
                      (hasRelic(Relic::HollowCrown) ? 1.3f : 1.0f);
        e.health = e.maxHealth;
        e.damage = rules.scaledDamage(kind, m_depth) * (hasRelic(Relic::HollowCrown) ? 1.2f : 1.0f);
        if (isBoss(kind)) m_boss = int(m_enemies.size());
        m_enemies.push_back(e);
        m_hitThisSwing.resize(m_enemies.size(), false);
    }

    void Game::setPlayer(const glm::vec3& position, float yaw) {
        m_position = position;
        m_yaw = yaw;
        markSeen();
    }

    void Game::markSeen() {
        const glm::ivec2 c = Dungeon::cellAt(m_position);
        auto mark = [&](const glm::ivec2& cell) {
            if (m_dungeon.floor(cell)) m_seen[std::size_t(cell.y * m_dungeon.width() + cell.x)] = 1;
        };
        for (int dz = -1; dz <= 1; ++dz)
            for (int dx = -1; dx <= 1; ++dx)
                if (dx == 0 || dz == 0) mark(c + glm::ivec2(dx, dz));
        if (const int r = m_dungeon.roomAt(c); r >= 0) {
            const Room& room = m_dungeon.rooms()[std::size_t(r)];
            for (int z = room.min.y - 1; z <= room.max.y; ++z)
                for (int x = room.min.x - 1; x <= room.max.x; ++x) mark({x, z});
        }
    }

    // --- Relics ---

    void Game::offerRelics(RelicSource source, int salt) {
        mge::Pcg32 rng(mge::hash3i(int(m_runSeed), m_depth, salt + 7919 * m_choiceSalt++, 0x2e11cu));
        std::array<Offer, 3> choice{};
        // Unique relics are offered until taken; the others never run out. A relic is offered once per choice
        auto taken = [&](Relic r) {
            return (relicInfo(r).kind == RelicKind::Unique && hasRelic(r)) ||
                   std::find(choice.begin(), choice.end(), Offer{OfferKind::Relic, r}) != choice.end();
        };
        for (std::size_t slot = 0; slot < 3; ++slot) {
            // Rarity odds by source (common, rare, cursed)
            int w[3] = {80, 20, 0};
            if (source == RelicSource::Treasure) w[0] = 30, w[1] = 70;
            if (source == RelicSource::Boss) w[0] = 0, w[1] = 100;
            if (source == RelicSource::StartBoon) w[0] = 50, w[1] = 50;
            if (source == RelicSource::Shrine)
                w[0] = 0, w[1] = slot == 2 ? 100 : 0, w[2] = slot == 2 ? 0 : 100;
            int roll = int(rng.nextBounded(100));
            Rarity rarity =
                roll < w[0] ? Rarity::Common : (roll < w[0] + w[1] ? Rarity::Rare : Rarity::Cursed);
            std::vector<Relic> pool;
            for (int i = 0; i < kRelicCount; ++i)
                if (relicInfo(Relic(i)).rarity == rarity && !taken(Relic(i))) pool.push_back(Relic(i));
            if (pool.empty())
                for (int i = 0; i < kRelicCount; ++i)
                    if (relicInfo(Relic(i)).rarity != Rarity::Cursed && !taken(Relic(i)))
                        pool.push_back(Relic(i));
            if (!pool.empty())
                choice[slot] = {OfferKind::Relic, pool[rng.nextBounded(std::uint32_t(pool.size()))]};
        }
        // Chests sometimes offer to temper the weapon in hand instead of the last relic
        const float temper = source == RelicSource::Chest      ? Rules::kChestUpgradeChance
                             : source == RelicSource::Treasure ? Rules::kTreasureUpgradeChance
                                                               : 0.0f;
        if (weaponLevel() < kMaxWeaponLevel && rng.nextFloat01() < temper)
            choice[2] = {OfferKind::WeaponUpgrade};
        // …and sometimes a few consumables instead of the second
        if ((source == RelicSource::Chest || source == RelicSource::Treasure) &&
            rng.nextFloat01() < Rules::kChestConsumableChance) {
            choice[1] = {OfferKind::Consumable};
            choice[1].item = Consumable(rng.nextBounded(std::uint32_t(kConsumableCount)));
            choice[1].count = 2 + int(rng.nextBounded(2));
        }
        m_choices.push_back(choice);
    }

    void Game::chooseRelic(int index) {
        if (m_choices.empty()) return;
        const std::array<Offer, 3> choice = m_choices.front();
        m_choices.erase(m_choices.begin());
        if (index < 0 || index > 2) return;
        const Offer offer = choice[std::size_t(index)];
        switch (offer.kind) {
        case OfferKind::Souls: m_souls += 80 * m_depth; break;
        case OfferKind::Relic: addRelic(offer.relic); break;
        case OfferKind::Consumable: addConsumable(offer.item, offer.count); return;
        case OfferKind::WeaponUpgrade: {
            int& level = m_weaponLevels[std::size_t(m_slot)];
            if (level < kMaxWeaponLevel) ++level;
            m_events.push_back({EventKind::WeaponUpgraded, m_position, level});
            return;
        }
        }
        m_events.push_back({EventKind::RelicChosen, m_position, int(offer.relic)});
    }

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

    void Game::addRelic(Relic r) {
        if (relicInfo(r).kind == RelicKind::Unique && hasRelic(r)) return;
        std::uint8_t& copies = m_relicCopies[std::size_t(r)];
        if (copies < 255) ++copies;
        if (r == Relic::EmberHeart) m_health += 30.0f;
        if (r == Relic::DeepFlask) ++m_flasks;
        if (r == Relic::VampirePact) m_flasks = 0;
    }

    // --- Player ---

    bool Game::spend(float cost) {
        if (m_stamina <= 0.0f) {
            m_events.push_back({EventKind::NotEnoughStamina, m_position});
            return false;
        }
        m_stamina = std::max(0.0f, m_stamina - cost); // Allowed while any stamina is left (goes to 0)
        m_staminaCooldown = rules.player.staminaDelay;
        return true;
    }

    bool Game::moveCapsule(glm::vec3& feet, const glm::vec3& delta, float radius, bool& grounded) const {
        mge::Capsule capsule;
        capsule.feet = feet;
        capsule.radius = radius;
        capsule.height = rules.player.height;
        mge::CapsuleMoveOptions options;
        options.wasGrounded = grounded;
        options.stepHeight = 0.3f;
        const mge::CapsuleMoveResult r = mge::moveCapsule(capsule, delta, m_dungeon.collider(), options);
        feet = r.feet;
        grounded = r.grounded;
        return r.hitWall;
    }

    bool Game::parrying() const {
        const PlayerRules& pr = rules.player;
        const float window = pr.parryWindow + (canBlock() ? 0.0f : pr.bareParryBonus);
        return m_action == PlayerAction::Parry && m_actionTime >= pr.parryStart &&
               m_actionTime < pr.parryStart + window;
    }

    void Game::hitPlayer(float damage, const glm::vec3& from, bool unblockable, int attacker) {
        if (invulnerable() || dead()) return;
        const PlayerRules& pr = rules.player;
        damage *= 1.0f - 0.15f * relicScale(Relic::IronSkin);
        if (m_wardTimer > 0.0f) damage *= rules.items.wardTaken;
        damage *= 1.0f - std::clamp(defence(), 0.0f, 0.8f);
        const bool facing = inReach(m_position, m_yaw, from, 1000.0f, pr.blockConeDegrees);
        auto thorns = [&](float amount) {
            if (hasRelic(Relic::ThornGuard) && attacker >= 0 && m_enemies[std::size_t(attacker)].alive())
                damageEnemy(std::size_t(attacker), amount * 0.6f * relicScale(Relic::ThornGuard), false,
                            m_position);
        };
        // Parry: a melee blow from the front during the parry's active window
        if (parrying() && !unblockable && attacker >= 0 && facing) {
            Enemy& e = m_enemies[std::size_t(attacker)];
            e.state = EnemyState::Parried;
            e.timer = 0.0f;
            e.combo = 0;
            m_hitstop = std::max(m_hitstop, 0.12f);
            m_actionTime = std::max(m_actionTime, pr.parryTime - 0.2f); // A clean deflect recovers quickly
            if (hasRelic(Relic::ParryBloom)) {
                m_health = std::min(maxHealth(), m_health + 15.0f);
                m_stamina = maxStamina();
            }
            m_events.push_back({EventKind::Parried, e.position + glm::vec3(0.0f, 1.2f, 0.0f)});
            thorns(damage);
            return;
        }
        if (m_blocking && !unblockable && facing && !hasRelic(Relic::GlassSoul)) {
            const ShieldDef shield = shieldDef(armor(ArmorSlot::Shield));
            const float perDamage = shield.stamina * classDef().blockStamina;
            const float cost = damage * perDamage;
            if (m_stamina >= cost) {
                m_stamina -= cost;
                m_staminaCooldown = pr.staminaDelay;
                m_health = std::max(1.0f, m_health - damage * shield.chip); // Chip damage never kills
                m_events.push_back({EventKind::Blocked, m_position, int(damage)});
                thorns(damage);
                return;
            }
            damage -= m_stamina / perDamage; // Guard break: the rest goes through
            m_stamina = 0.0f;
            m_staminaCooldown = pr.staminaDelay * 1.5f;
            m_events.push_back({EventKind::GuardBroken, m_position});
            m_health -= damage;
            if (m_health > 0.0f) {
                m_action = PlayerAction::GuardBreak;
                m_actionTime = 0.0f;
                m_blocking = false;
                m_comboStep = 0;
                return;
            }
        } else {
            m_health -= hasRelic(Relic::GlassSoul) ? m_health + 1.0f : damage;
        }
        m_blocking = false;
        m_hitstop = std::max(m_hitstop, 0.06f);
        if (m_health <= 0.0f && m_secondWindsUsed < relicCopies(Relic::SecondWind)) {
            ++m_secondWindsUsed;
            m_health = 1.0f;
            m_hitstop = 0.2f;
            m_events.push_back({EventKind::SecondWind, m_position});
        }
        if (m_health <= 0.0f) {
            m_health = 0.0f;
            m_action = PlayerAction::Dead;
            m_actionTime = 0.0f;
            m_outcome = RunOutcome::Died;
            m_events.push_back({EventKind::PlayerDied, m_position, m_souls});
            return;
        }
        m_events.push_back({EventKind::PlayerHit, m_position, int(damage)});
        // Two-handed heavies don't flinch; armour's poise soaks blows until it breaks
        if (m_action == PlayerAction::HeavyAttack && weaponDef().superArmor) return;
        m_poiseTimer = 0.0f;
        m_poiseDamage += damage;
        if (m_poiseDamage < poise()) {
            m_events.push_back({EventKind::PoiseHeld, m_position});
            return;
        }
        m_poiseDamage = 0.0f;
        m_action = PlayerAction::Hit;
        m_actionTime = 0.0f;
        m_comboStep = 0;
        m_yaw = yawOf(from - m_position);
    }

    bool Game::levelUp(Stat stat) {
        if (!nearBonfire() || dead() || m_souls < nextLevelCost()) return false;
        m_souls -= nextLevelCost();
        const float healthBefore = maxHealth();
        ++m_levels[std::size_t(stat)];
        m_health += maxHealth() - healthBefore;
        m_stamina = maxStamina();
        m_events.push_back({EventKind::LeveledUp, m_position, int(stat)});
        return true;
    }

    void Game::interact() {
        const float r = rules.player.interactRadius;
        switch (interaction()) {
        case Interaction::Chest:
            for (std::size_t i = 0; i < m_chests.size(); ++i) {
                Chest& c = m_chests[i];
                if (c.opened || flatDistance(m_position, c.position) >= r) continue;
                c.opened = true;
                const RelicSource source = c.kind == ChestKind::Golden   ? RelicSource::Treasure
                                           : c.kind == ChestKind::Shrine ? RelicSource::Shrine
                                                                         : RelicSource::Chest;
                offerRelics(source, int(i));
                m_events.push_back({EventKind::ChestOpened, c.position, int(c.kind)});
                break;
            }
            break;
        case Interaction::Weapon:
            for (WeaponPickup& w : m_weaponPickups) {
                if (w.taken || flatDistance(m_position, w.position) >= r * 0.8f) continue;
                // An empty hand takes it; otherwise it goes to the bag (changed at a bonfire)
                w.taken = true;
                const int empty = m_weapons[0] == WeaponId::Count   ? 0
                                  : m_weapons[1] == WeaponId::Count ? 1
                                                                    : -1;
                if (empty >= 0) {
                    m_weapons[std::size_t(empty)] = w.weapon;
                    m_weaponLevels[std::size_t(empty)] = w.level;
                    m_slot = empty;
                    m_comboStep = 0;
                } else {
                    m_storedWeapons.push_back({w.weapon, w.level});
                }
                m_events.push_back({EventKind::WeaponTaken, w.position, int(w.weapon)});
                break;
            }
            break;
        case Interaction::Armor:
            for (ArmorPickup& a : m_armorPickups) {
                if (a.taken || flatDistance(m_position, a.position) >= r * 0.8f) continue;
                a.taken = true;
                m_storedArmor.push_back(a.armor);
                m_events.push_back({EventKind::ArmorTaken, a.position, int(a.armor)});
                break;
            }
            break;
        case Interaction::Forge: m_events.push_back({EventKind::ForgeOpened, m_dungeon.forge()}); break;
        case Interaction::Altar:
            m_events.push_back({EventKind::ShopOpened, m_dungeon.altar(), int(Shop::Altar)});
            break;
        case Interaction::Merchant:
            m_events.push_back({EventKind::ShopOpened, m_dungeon.merchant(), int(Shop::Merchant)});
            break;
        case Interaction::Bonfire:
            // One rest per floor heals and refills; the bonfire is also where levels are bought (the view)
            if (!m_rested) {
                m_rested = true;
                m_health = maxHealth();
                m_flasks = maxFlasks();
            }
            m_stamina = maxStamina();
            m_events.push_back({EventKind::Rested, m_dungeon.bonfire(), m_rested ? 1 : 0});
            break;
        case Interaction::Descend:
            if (bossAlive()) {
                m_events.push_back({EventKind::NeedBoss, m_dungeon.trapdoor()});
                break;
            }
            startFloor(m_depth + 1);
            m_events.push_back({EventKind::Descended, m_position, m_depth});
            break;
        case Interaction::None: break;
        }
    }

    void Game::updatePlayer(const Input& input) {
        const PlayerRules& pr = rules.player;
        const float dt = kStep;
        const bool attacking = m_action == PlayerAction::LightAttack || m_action == PlayerAction::HeavyAttack;
        m_actionTime += attacking ? dt * raceDef().attackSpeed : dt;
        m_staminaCooldown = std::max(0.0f, m_staminaCooldown - dt);
        m_poiseTimer += dt;
        if (m_poiseTimer >= pr.poiseRecovery) m_poiseDamage = 0.0f;
        m_oilTimer = std::max(0.0f, m_oilTimer - dt);
        m_wardTimer = std::max(0.0f, m_wardTimer - dt);
        m_draughtTimer = std::max(0.0f, m_draughtTimer - dt);
        m_lockOn = input.lockOn;
        if (m_action == PlayerAction::Dead) return;
        const glm::vec2 move = glm::length(input.move) > 1.0f ? glm::normalize(input.move) : input.move;
        const float rollCost =
            pr.rollCost * classDef().rollCost * (1.0f - 0.25f * relicScale(Relic::SwiftBoots));
        auto startRoll = [&] {
            m_action = PlayerAction::Roll;
            m_actionTime = 0.0f;
            m_comboStep = 0;
            m_comboQueued = false;
            m_rollDirection =
                glm::length(move) > 0.1f ? glm::normalize(move) : glm::vec2(std::sin(m_yaw), std::cos(m_yaw));
            m_yaw = std::atan2(m_rollDirection.x, m_rollDirection.y);
            m_events.push_back({EventKind::Rolled, m_position});
        };
        auto faceAttack = [&] {
            if (input.lockOn)
                m_yaw = input.lockYaw;
            else if (glm::length(move) > 0.1f)
                m_yaw = std::atan2(move.x, move.y);
        };
        auto beginAttack = [&](PlayerAction action, int step) {
            m_action = action;
            m_actionTime = 0.0f;
            m_comboStep = step;
            m_comboQueued = false;
            m_projectileFired = false;
            std::fill(m_hitThisSwing.begin(), m_hitThisSwing.end(), false);
            faceAttack();
            m_events.push_back({EventKind::Attack, m_position, action == PlayerAction::HeavyAttack ? 1 : 0});
        };

        // Start actions (only from free movement)
        if (m_action == PlayerAction::Move) {
            if (input.roll && spend(rollCost)) {
                startRoll();
            } else if (input.light) {
                // A riposte on a parried enemy in front, else the first light of the combo
                int target = -1;
                for (std::size_t i = 0; i < m_enemies.size(); ++i) {
                    const Enemy& e = m_enemies[i];
                    if (e.state == EnemyState::Parried &&
                        inReach(m_position, input.lockOn ? input.lockYaw : m_yaw, e.position,
                                2.4f + rules.stats(e.kind).radius, 120.0f))
                        target = int(i);
                }
                if (target >= 0) {
                    m_action = PlayerAction::Riposte;
                    m_actionTime = 0.0f;
                    m_riposteTarget = target;
                    m_yaw = yawOf(m_enemies[std::size_t(target)].position - m_position);
                    m_events.push_back({EventKind::Attack, m_position, 2});
                } else if (input.block && canParry()) {
                    if (spend(pr.parryCost)) {
                        m_action = PlayerAction::Parry;
                        m_actionTime = 0.0f;
                        m_comboStep = 0;
                        faceAttack();
                        m_events.push_back({EventKind::Attack, m_position, 3});
                    }
                } else if (spend(attackCost(weaponDef().combo[0]))) {
                    beginAttack(PlayerAction::LightAttack, 0);
                }
            } else if (input.heavy && spend(attackCost(weaponDef().heavy))) {
                beginAttack(PlayerAction::HeavyAttack, 0);
            } else if (input.flask) {
                if (m_flasks > 0) {
                    m_action = PlayerAction::Flask;
                    m_actionTime = 0.0f;
                    m_flaskHealed = false;
                    --m_flasks;
                    m_events.push_back({EventKind::FlaskUsed, m_position, m_flasks});
                } else {
                    m_events.push_back({EventKind::FlaskEmpty, m_position});
                }
            } else if (input.item) {
                if (m_selected == Consumable::Count || consumables(m_selected) == 0) {
                    m_events.push_back({EventKind::NoConsumable, m_position});
                } else {
                    const bool thrown = consumableInfo(m_selected).thrown;
                    m_action = thrown ? PlayerAction::Throw : PlayerAction::UseItem;
                    m_actionTime = 0.0f;
                    m_using = m_selected;
                    m_itemDone = false;
                    if (thrown) faceAttack();
                    --m_consumables[std::size_t(m_selected)];
                    if (consumables(m_selected) == 0) { // The next kind in the bag, if any
                        for (int k = 1; k <= kConsumableCount; ++k) {
                            const Consumable next = Consumable((int(m_selected) + k) % kConsumableCount);
                            if (consumables(next) > 0) {
                                m_selected = next;
                                break;
                            }
                        }
                    }
                }
            } else if (input.swap && otherWeapon() != WeaponId::Count) {
                m_slot = 1 - m_slot;
                m_comboStep = 0;
                m_events.push_back({EventKind::WeaponSwapped, m_position, int(weapon())});
            } else if (input.interact) {
                const int depthBefore = m_depth;
                interact();
                if (m_depth != depthBefore) return;
            }
        } else if (m_action == PlayerAction::LightAttack || m_action == PlayerAction::HeavyAttack) {
            const AttackDef& a = currentAttack();
            // Buffer the next light; cancel the recovery into a roll
            if (input.light && m_action == PlayerAction::LightAttack && m_actionTime >= a.hitStart)
                m_comboQueued = true;
            if (input.roll && m_actionTime > a.hitEnd + 0.05f && spend(rollCost)) startRoll();
        }
        m_blocking = input.block && canBlock() && m_action == PlayerAction::Move;

        // Regeneration after the action checks: an empty bar stays empty this step
        if ((m_action == PlayerAction::Move || m_action == PlayerAction::Flask) && m_staminaCooldown <= 0.0f)
            m_stamina = std::min(
                maxStamina(), m_stamina + pr.staminaRegen * (m_blocking ? pr.blockRegenFactor : 1.0f) *
                                              (m_draughtTimer > 0.0f ? rules.items.draughtRegen : 1.0f) * dt);

        glm::vec3 delta{0.0f};
        switch (m_action) {
        case PlayerAction::Move:
            if (input.lockOn) m_yaw = approachAngle(m_yaw, input.lockYaw, 14.0f * dt);
            if (glm::length(move) > 0.05f) {
                if (!m_blocking && !input.lockOn)
                    m_yaw = approachAngle(m_yaw, std::atan2(move.x, move.y), 12.0f * dt);
                delta = glm::vec3(move.x, 0.0f, move.y) * (m_blocking ? pr.blockSpeed : moveSpeed()) * dt;
            }
            break;
        case PlayerAction::Roll:
            delta = glm::vec3(m_rollDirection.x, 0.0f, m_rollDirection.y) * rollSpeed() * dt *
                    (1.0f - m_actionTime / pr.rollTime * 0.5f);
            if (hasRelic(Relic::EmberTrail)) {
                m_emberTimer -= dt;
                if (m_emberTimer <= 0.0f) {
                    m_emberTimer = 0.1f;
                    m_hazards.push_back({m_position, 1.0f, 2.5f, false});
                }
            }
            if (m_actionTime >= pr.rollTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::LightAttack:
        case PlayerAction::HeavyAttack:
        case PlayerAction::Riposte: {
            updateAttack();
            const bool riposte = m_action == PlayerAction::Riposte;
            if (m_action == PlayerAction::LightAttack || m_action == PlayerAction::HeavyAttack || riposte) {
                const AttackDef& a = currentAttack();
                if (!riposte && m_actionTime >= a.hitStart && m_actionTime < a.hitEnd)
                    delta = glm::vec3(std::sin(m_yaw), 0.0f, std::cos(m_yaw)) * a.lunge * dt;
            }
            break;
        }
        case PlayerAction::Flask:
            if (glm::length(move) > 0.05f)
                delta = glm::vec3(move.x, 0.0f, move.y) * pr.blockSpeed * 0.6f * dt;
            if (!m_flaskHealed && m_actionTime >= pr.flaskHealAt) {
                m_flaskHealed = true;
                m_health = std::min(maxHealth(), m_health + maxHealth() * pr.flaskHeal);
            }
            if (m_actionTime >= pr.flaskTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::UseItem:
        case PlayerAction::Throw: {
            const ConsumableRules& ir = rules.items;
            const bool thrown = m_action == PlayerAction::Throw;
            if (!thrown && glm::length(move) > 0.05f)
                delta = glm::vec3(move.x, 0.0f, move.y) * pr.blockSpeed * 0.6f * dt;
            if (!m_itemDone && m_actionTime >= (thrown ? ir.throwAt : ir.useAt)) {
                m_itemDone = true;
                applyConsumable(m_using);
            }
            if (m_actionTime >= (thrown ? ir.throwTime : ir.useTime)) m_action = PlayerAction::Move;
            break;
        }
        case PlayerAction::Hit:
            if (m_actionTime >= pr.hitStunTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::GuardBreak:
            if (m_actionTime >= pr.guardBreakTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::Parry:
            if (m_actionTime >= pr.parryTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::Dead: return;
        }
        m_verticalSpeed = m_grounded ? -1.0f : std::max(m_verticalSpeed - 25.0f * dt, -30.0f);
        delta.y = m_verticalSpeed * dt;
        moveCapsule(m_position, delta, pr.radius, m_grounded);
        markSeen();
    }

    void Game::updateAttack() {
        const PlayerRules& pr = rules.player;
        const WeaponDef& w = weaponDef();
        if (m_action == PlayerAction::Riposte) {
            if (!m_projectileFired && m_actionTime >= pr.riposteHit) {
                m_projectileFired = true;
                if (m_riposteTarget >= 0 && std::size_t(m_riposteTarget) < m_enemies.size()) {
                    Enemy& e = m_enemies[std::size_t(m_riposteTarget)];
                    if (e.alive()) {
                        float dmg = attackDamage(w.heavy) * pr.riposteDamage *
                                    (weaponScaling(weapon()).backstab / 2.0f) * classDef().backstab;
                        dmg *= 1.0f + 0.5f * relicScale(Relic::AssassinMark);
                        m_hitstop = std::max(m_hitstop, 0.16f);
                        m_events.push_back({EventKind::Critical, e.position + glm::vec3(0, 1.2f, 0), 1});
                        damageEnemy(std::size_t(m_riposteTarget), dmg, true, m_position, true);
                    }
                }
            }
            if (m_actionTime >= pr.riposteTime) m_action = PlayerAction::Move;
            return;
        }
        const bool heavy = m_action == PlayerAction::HeavyAttack;
        const AttackDef& a = currentAttack();
        const bool finisher = !heavy && w.comboLength == 3 && m_comboStep == 2;

        if (w.grip == Grip::Magic) {
            if (!m_projectileFired && m_actionTime >= a.hitStart) {
                m_projectileFired = true;
                const glm::vec3 from = m_position + glm::vec3(0.0f, 1.4f, 0.0f) +
                                       glm::vec3(std::sin(m_yaw), 0, std::cos(m_yaw)) * 0.7f;
                // Soft aim: the nearest enemy within a narrow cone
                glm::vec3 dir(std::sin(m_yaw), 0.0f, std::cos(m_yaw));
                float best = 18.0f;
                for (const Enemy& e : m_enemies) {
                    if (!e.alive()) continue;
                    const float d = flatDistance(e.position, m_position);
                    if (d < best && inReach(m_position, m_yaw, e.position, 18.0f, 30.0f)) {
                        best = d;
                        dir = glm::normalize(e.position +
                                             glm::vec3(0, chestHeight(rules.stats(e.kind).scale), 0) - from);
                    }
                }
                const float dmg = attackDamage(a);
                if (heavy && w.magicHeavy == MagicHeavy::Nova) {
                    for (std::size_t i = 0; i < m_enemies.size(); ++i)
                        if (m_enemies[i].alive() && flatDistance(m_enemies[i].position, m_position) <
                                                        a.reach + rules.stats(m_enemies[i].kind).radius)
                            damageEnemy(i, dmg, true, m_position);
                    m_hitstop = std::max(m_hitstop, 0.08f);
                    m_events.push_back({EventKind::Nova, m_position, int(a.reach * 10.0f)});
                } else if (heavy && w.magicHeavy == MagicHeavy::Spread) {
                    for (const float spread : {-0.26f, 0.0f, 0.26f}) {
                        const glm::vec3 d =
                            glm::vec3(glm::cos(spread) * dir.x + glm::sin(spread) * dir.z, dir.y,
                                      -glm::sin(spread) * dir.x + glm::cos(spread) * dir.z);
                        m_bolts.push_back({from, glm::normalize(d) * w.boltSpeed, dmg, 2.0f, true});
                    }
                } else {
                    m_bolts.push_back({from, dir * w.boltSpeed, dmg, 2.0f, true});
                }
                m_events.push_back({EventKind::EnemyCast, from, 1});
            }
        } else if (m_actionTime >= a.hitStart && m_actionTime < a.hitEnd) {
            bool landed = false, critical = false;
            for (std::size_t i = 0; i < m_enemies.size(); ++i) {
                const Enemy& e = m_enemies[i];
                if (!e.alive() || m_hitThisSwing[i]) continue;
                const float reach = a.reach + rules.stats(e.kind).radius;
                if (!inReach(m_position, m_yaw, e.position, reach, a.cone)) continue;
                m_hitThisSwing[i] = true;
                // Backstab: behind an enemy that isn't swinging
                const float angleFromFront = std::abs(wrapAngle(yawOf(m_position - e.position) - e.yaw));
                const bool behind = angleFromFront > glm::radians(110.0f);
                const bool backstab = behind && !e.attacking() && !isBoss(e.kind);
                float dmg = attackDamage(a);
                if (backstab) {
                    dmg *= weaponScaling(weapon()).backstab * classDef().backstab *
                           (e.aggressive() ? 1.0f : 1.5f);
                    dmg *= 1.0f + 0.5f * relicScale(Relic::AssassinMark);
                    critical = true;
                    m_events.push_back({EventKind::Critical, e.position + glm::vec3(0, 1.2f, 0), 0});
                } else if (e.elite == Elite::Armored && angleFromFront < glm::radians(90.0f)) {
                    dmg *= 0.5f;
                }
                landed = true;
                damageEnemy(i, dmg, heavy || finisher, m_position, backstab);
            }
            // Barrels and crates break
            for (std::size_t b = 0; b < m_dungeon.breakables().size(); ++b) {
                if (m_dungeon.propBroken(int(b))) continue;
                const glm::vec3 p = m_dungeon.breakables()[b].position;
                if (!inReach(m_position, m_yaw, p, a.reach + 0.9f, a.cone)) continue;
                m_dungeon.breakProp(int(b));
                m_events.push_back({EventKind::PropBroken, p, int(b)});
                mge::Pcg32 rng(mge::hash3i(int(m_runSeed), m_depth, int(b), 0xb4e4u));
                const float roll = rng.nextFloat01();
                if (roll < 0.55f)
                    m_pickups.push_back({p + glm::vec3(0, 0.3f, 0), PickupKind::Souls, 10 + 6 * m_depth});
                else if (roll < 0.75f)
                    m_pickups.push_back(
                        {p + glm::vec3(0, 0.3f, 0), PickupKind::Heal, int(maxHealth() * 0.12f)});
                landed = true;
            }
            if (landed) {
                if (hasRelic(Relic::StaminaLeech))
                    m_stamina = std::min(maxStamina(), m_stamina + 6.0f * relicScale(Relic::StaminaLeech));
                m_hitstop = std::max(m_hitstop, critical ? 0.14f : (heavy || finisher ? 0.09f : 0.05f));
            }
            // Echo Strike: the finisher's shockwave
            if (finisher && hasRelic(Relic::EchoStrike) && !m_projectileFired) {
                m_projectileFired = true;
                for (std::size_t i = 0; i < m_enemies.size(); ++i)
                    if (m_enemies[i].alive() && !m_hitThisSwing[i] &&
                        flatDistance(m_enemies[i].position, m_position) < 3.5f)
                        damageEnemy(i, 25.0f * damageMultiplier(), true, m_position);
                m_events.push_back({EventKind::Shockwave, m_position});
            }
        }
        if (m_actionTime >= a.time) {
            if (m_action == PlayerAction::LightAttack && m_comboQueued && m_comboStep + 1 < w.comboLength &&
                spend(attackCost(w.combo[std::size_t(m_comboStep + 1)]))) {
                ++m_comboStep;
                m_actionTime = 0.0f;
                m_comboQueued = false;
                m_projectileFired = false;
                std::fill(m_hitThisSwing.begin(), m_hitThisSwing.end(), false);
                if (m_lockOn) {
                    // Keep facing the target through the combo (set by the view's lockYaw last step)
                }
                m_events.push_back({EventKind::Attack, m_position, 0});
            } else {
                m_action = PlayerAction::Move;
                m_comboStep = 0;
                m_comboQueued = false;
            }
        }
    }

    // --- Enemies ---

    void Game::damageEnemy(std::size_t index, float damage, bool heavy, const glm::vec3& from,
                           bool critical) {
        Enemy& e = m_enemies[index];
        if (!e.alive()) return;
        const EnemyStats& stats = rules.stats(e.kind);
        e.health -= damage;
        e.memory = 8.0f;
        e.lastSeen = m_position;
        const float push = (heavy ? 6.0f : 3.0f) * (isBoss(e.kind) ? 0.25f : 1.0f);
        e.knockback = flatDir(from, e.position) * push;
        if (hasRelic(Relic::BloodFang) && from == m_position)
            m_health = std::min(maxHealth(), m_health + 3.0f * relicScale(Relic::BloodFang));
        m_events.push_back(
            {EventKind::EnemyHit, e.position + glm::vec3(0, chestHeight(stats.scale), 0), int(damage)});
        if (e.health <= 0.0f) {
            killEnemy(index);
            return;
        }
        alertNear(e.position, 8.0f);
        if (e.state == EnemyState::Parried) return; // Still open
        bool stagger = false;
        if (stats.poise <= 0.0f) {
            stagger = heavy || critical || !e.aggressive();
        } else {
            e.poiseDamage += damage * (critical ? 2.0f : 1.0f);
            if (e.poiseDamage >= stats.poise) {
                stagger = true;
                e.poiseDamage = 0.0f;
            }
        }
        if (stagger) {
            e.state = EnemyState::Stagger;
            e.timer = 0.0f;
            e.combo = 0;
            e.path.clear();
            m_events.push_back({EventKind::EnemyStaggered, e.position});
        } else if (!e.attacking() && e.state != EnemyState::Recover) {
            e.state = EnemyState::Chase;
            e.timer = 0.0f;
        }
    }

    void Game::killEnemy(std::size_t index) {
        Enemy& e = m_enemies[index];
        e.state = EnemyState::Dead;
        e.timer = 0.0f;
        e.knockback *= 0.5f;
        float souls = float(rules.scaledSouls(e.kind, m_depth));
        if (e.elite != Elite::None) souls *= 2.5f;
        if (e.summoned) souls *= 0.3f;
        souls *= 1.0f + 0.5f * relicScale(Relic::SoulSiphon);
        if (hasRelic(Relic::HollowCrown)) souls *= 1.5f;
        if (m_soulLure) souls *= rules.items.lureSouls;
        m_souls += int(souls);
        ++m_kills;
        if (hasRelic(Relic::VampirePact)) m_health = std::min(maxHealth(), m_health + maxHealth() * 0.1f);
        m_events.push_back({EventKind::EnemyKilled, e.position, int(souls)});
        mge::Pcg32 rng(mge::hash3i(int(m_runSeed), m_depth, int(index), 0xd20bu));
        if (e.elite == Elite::Explosive) e.fuse = rules.explosionFuse;
        if (e.elite != Elite::None && rng.nextFloat01() < 0.35f) {
            if (rng.nextFloat01() < 0.5f)
                m_armorPickups.push_back({e.position, randomArmor(rng.nextU32()), false});
            else
                m_weaponPickups.push_back({e.position, WeaponId(rng.nextBounded(kWeaponCount)), false});
        } else if (!isBoss(e.kind) && rng.nextFloat01() < 0.08f)
            m_pickups.push_back(
                {e.position + glm::vec3(0, 0.3f, 0), PickupKind::Heal, int(maxHealth() * 0.12f)});
        if (isBoss(e.kind)) {
            m_events.push_back({EventKind::BossDefeated, e.position, m_depth});
            for (Enemy& other : m_enemies)
                if (other.summoned && other.alive()) {
                    other.state = EnemyState::Dead;
                    other.timer = 0.0f;
                }
            if (m_depth >= kFinalDepth) {
                m_outcome = RunOutcome::Victory;
                m_events.push_back({EventKind::Victory, e.position});
            }
        }
    }

    void Game::explode(const glm::vec3& position, float radius, float damage, bool hurtsPlayer) {
        m_events.push_back({EventKind::Explosion, position, int(radius * 10.0f)});
        for (std::size_t i = 0; i < m_enemies.size(); ++i)
            if (m_enemies[i].alive() && flatDistance(m_enemies[i].position, position) < radius)
                damageEnemy(i, damage, true, position);
        if (hurtsPlayer && flatDistance(m_position, position) < radius) hitPlayer(damage, position, true);
        for (std::size_t b = 0; b < m_dungeon.breakables().size(); ++b)
            if (!m_dungeon.propBroken(int(b)) &&
                flatDistance(m_dungeon.breakables()[b].position, position) < radius) {
                m_dungeon.breakProp(int(b));
                m_events.push_back({EventKind::PropBroken, m_dungeon.breakables()[b].position, int(b)});
            }
    }

    void Game::alertNear(const glm::vec3& position, float radius) {
        for (Enemy& o : m_enemies) {
            if (!o.alive() || o.aggressive() || isBoss(o.kind) || flatDistance(o.position, position) > radius)
                continue;
            o.state = EnemyState::Notice;
            o.timer = 0.0f;
            o.memory = 6.0f;
            o.lastSeen = m_position;
            m_events.push_back({EventKind::EnemyNoticed, o.position + glm::vec3(0, 2.4f, 0)});
        }
    }

    void Game::spawnSummons(const Enemy& caster) {
        const glm::vec3 side(std::cos(caster.yaw), 0.0f, -std::sin(caster.yaw));
        for (const float s : {-2.2f, 2.2f}) {
            const mge::NavPoint p = m_dungeon.navmesh().findNearest(caster.position + side * s, 2.0f);
            if (p.valid()) m_summonQueue.emplace_back(p.position, caster.room);
        }
        m_events.push_back({EventKind::EnemySummoned, caster.position});
    }

    void Game::updateEnemy(std::size_t index) {
        Enemy& e = m_enemies[index];
        const EnemyStats& stats = rules.stats(e.kind);
        const float dt = kStep;
        e.timer += dt;
        e.spikeCooldown = std::max(0.0f, e.spikeCooldown - dt);
        if (glm::length(e.knockback) > 0.05f) {
            bool grounded = true;
            moveCapsule(e.position, e.knockback * dt + glm::vec3(0, -0.02f, 0), stats.radius, grounded);
            e.knockback *= std::max(0.0f, 1.0f - 9.0f * dt);
        }
        if (e.state == EnemyState::Dead) {
            if (e.fuse > 0.0f) {
                e.fuse -= dt;
                if (e.fuse <= 0.0f) {
                    e.fuse = -1.0f;
                    explode(e.position, rules.explosionRadius,
                            rules.explosionDamage * (1.0f + 0.1f * float(m_depth - 1)), true);
                }
            }
            return;
        }
        const bool boss = isBoss(e.kind);
        const float speedMul = (e.elite == Elite::Swift ? 1.4f : 1.0f) * (e.phase2 ? 1.2f : 1.0f);
        // Bosses sleep until the gates close behind the player
        if (boss && !m_bossFight) {
            e.state = EnemyState::Idle;
            e.yaw = approachAngle(e.yaw, yawOf(m_dungeon.trapdoor() + glm::vec3(0, 0, 1) - e.position), dt);
            return;
        }
        if (boss && !e.phase2 && e.health < e.maxHealth * 0.5f) {
            e.phase2 = true;
            m_events.push_back({EventKind::BossPhase, e.position, int(e.kind)});
            if (e.kind == EnemyKind::Warden || e.kind == EnemyKind::Hexer) spawnSummons(e);
        }

        const glm::vec3 eye = e.position + glm::vec3(0, 1.6f * stats.scale, 0);
        mge::SightSettings sight;
        sight.range = stats.sightRange;
        sight.fovDegrees = boss ? 360.0f : 130.0f;
        sight.closeRange = 3.0f; // Heard
        bool sees = !dead() && mge::inSightCone(eye, e.forward(), m_position + glm::vec3(0, 1.0f, 0), sight);
        if (sees) {
            const glm::vec3 to = m_position + glm::vec3(0, 1.2f, 0) - eye;
            const float len = glm::length(to);
            if (len > 0.1f && m_dungeon.collider().raycast(mge::Ray(eye, to / len), len - 0.3f)) sees = false;
        }
        if (boss && !dead()) sees = true; // The arena is small and lit
        if (sees) {
            e.lastSeen = m_position;
            e.memory = 5.0f;
        } else {
            e.memory = std::max(0.0f, e.memory - dt);
        }
        const float distance = flatDistance(e.position, m_position);
        if (e.elite == Elite::Burning && e.aggressive()) {
            e.hazardTimer -= dt;
            if (e.hazardTimer <= 0.0f) {
                e.hazardTimer = 0.8f;
                m_hazards.push_back({e.position, 1.0f, 2.5f, true});
            }
        }
        auto moveTowards = [&](const glm::vec3& target, float speed) {
            e.repath -= dt;
            if (e.path.empty() || e.repath <= 0.0f) {
                const mge::NavPath path = m_dungeon.navmesh().findPath(e.position, target);
                e.path = path.points;
                if (!e.path.empty()) e.path.erase(e.path.begin());
                e.repath = 0.35f;
            }
            if (e.path.empty()) return;
            glm::vec3 to = e.path.front() - e.position;
            to.y = 0.0f;
            if (glm::length(to) < 0.25f) {
                e.path.erase(e.path.begin());
                return;
            }
            e.yaw = approachAngle(e.yaw, yawOf(to), 8.0f * dt);
            const glm::vec3 step = glm::normalize(to) * std::min(speed * dt, glm::length(to));
            bool grounded = true;
            moveCapsule(e.position, step + glm::vec3(0, -0.02f, 0), stats.radius, grounded);
        };
        auto startAttack = [&](Ability ability) {
            e.state = EnemyState::Windup;
            e.ability = ability;
            e.timer = 0.0f;
            e.struck = false;
            ++e.attacks;
        };
        auto notice = [&] {
            e.state = EnemyState::Notice;
            e.timer = 0.0f;
            e.path.clear();
            m_events.push_back({EventKind::EnemyNoticed, e.position + glm::vec3(0, 2.4f * stats.scale, 0)});
            alertNear(e.position, 7.0f);
        };
        auto fireBolt = [&](float spread) {
            const glm::vec3 from =
                e.position + glm::vec3(0.0f, 1.4f * stats.scale, 0.0f) + e.forward() * 0.6f * stats.scale;
            glm::vec3 dir = m_position + glm::vec3(0.0f, 1.1f, 0.0f) - from;
            dir = glm::length(dir) > 0.01f ? glm::normalize(dir) : e.forward();
            const glm::vec3 d(glm::cos(spread) * dir.x + glm::sin(spread) * dir.z, dir.y,
                              -glm::sin(spread) * dir.x + glm::cos(spread) * dir.z);
            m_bolts.push_back({from, glm::normalize(d) * rules.boltSpeed, e.damage, 3.0f, false});
        };
        // What to do when the player is in range (bosses pick abilities)
        auto tryAttack = [&]() -> bool {
            e.abilityCooldown -= dt;
            e.summonCooldown -= dt;
            switch (e.kind) {
            case EnemyKind::Brute:
            case EnemyKind::Warden:
                if (distance < 4.5f && (e.attacks % 3 == 2) && (e.kind == EnemyKind::Brute || e.phase2)) {
                    startAttack(Ability::Slam);
                    return true;
                }
                if (distance < stats.attackRange) {
                    startAttack(Ability::Melee);
                    return true;
                }
                return false;
            case EnemyKind::Stalker:
                if (distance > 4.0f && distance < 10.0f && e.abilityCooldown <= 0.0f) {
                    e.abilityCooldown = e.phase2 ? 3.0f : 4.5f;
                    startAttack(Ability::Dash);
                    return true;
                }
                if (distance < stats.attackRange) {
                    startAttack(Ability::Melee);
                    return true;
                }
                return false;
            case EnemyKind::Hexer: {
                const auto summons = std::count_if(m_enemies.begin(), m_enemies.end(),
                                                   [](const Enemy& o) { return o.summoned && o.alive(); });
                if (e.summonCooldown <= 0.0f && summons < 4) {
                    e.summonCooldown = 14.0f;
                    startAttack(Ability::Summon);
                    return true;
                }
                if (distance <= stats.attackRange && e.timer > 0.3f) {
                    startAttack(e.attacks % 2 == 1 || e.phase2 ? Ability::Volley : Ability::Bolt);
                    return true;
                }
                return false;
            }
            default:
                if (stats.ranged) {
                    if (distance <= stats.attackRange && e.timer > 0.4f) {
                        startAttack(Ability::Bolt);
                        return true;
                    }
                    return false;
                }
                if (distance < stats.attackRange) {
                    startAttack(Ability::Melee);
                    return true;
                }
                return false;
            }
        };

        switch (e.state) {
        case EnemyState::Idle:
            if (sees) {
                notice();
                break;
            }
            if (e.timer > 2.5f + float(index % 5) * 0.7f && !e.summoned) {
                const float a = float(mge::hash2i(int(index), int(e.timer * 10.0f), 3u) % 628u) * 0.01f;
                e.wanderTarget = e.home + glm::vec3(std::sin(a), 0.0f, std::cos(a)) * 2.0f;
                e.state = EnemyState::Wander;
                e.timer = 0.0f;
                e.path.clear();
            }
            break;
        case EnemyState::Wander:
            if (sees) {
                notice();
                break;
            }
            moveTowards(e.wanderTarget, stats.speed * 0.35f);
            if (flatDistance(e.position, e.wanderTarget) < 0.4f || e.timer > 4.0f || e.path.empty()) {
                e.state = EnemyState::Idle;
                e.timer = 0.0f;
            }
            break;
        case EnemyState::Notice:
            e.yaw = approachAngle(e.yaw, yawOf(m_position - e.position), 6.0f * dt);
            if (e.timer >= 0.5f) {
                e.state = EnemyState::Chase;
                e.timer = 0.0f;
            }
            break;
        case EnemyState::Chase:
            if ((e.memory <= 0.0f || dead()) && !boss) {
                e.state = EnemyState::Return;
                e.path.clear();
                break;
            }
            if (stats.ranged && sees && distance < (boss ? 5.0f : 4.0f)) {
                e.state = EnemyState::Retreat;
                e.timer = 0.0f;
                break;
            }
            if ((sees || boss) && tryAttack()) break;
            moveTowards(boss ? m_position : e.lastSeen, stats.speed * speedMul);
            break;
        case EnemyState::Retreat: {
            const glm::vec3 away = flatDir(m_position, e.position);
            bool grounded = true;
            const glm::vec3 before = e.position;
            moveCapsule(e.position, away * stats.speed * speedMul * dt + glm::vec3(0, -0.02f, 0),
                        stats.radius, grounded);
            e.yaw = approachAngle(e.yaw, yawOf(m_position - e.position), 6.0f * dt);
            if (glm::length(e.position - before) < stats.speed * dt * 0.3f || distance > 6.5f ||
                e.timer > 1.5f) {
                e.state = EnemyState::Chase;
                e.timer = 0.5f;
                if (sees) tryAttack();
            }
            break;
        }
        case EnemyState::Windup:
            if (e.ability != Ability::Dash || e.timer < windupTime(e) - 0.15f)
                e.yaw =
                    approachAngle(e.yaw, yawOf(m_position - e.position), (stats.ranged ? 6.0f : 3.5f) * dt);
            if (e.timer >= windupTime(e)) {
                e.state = EnemyState::Strike;
                e.timer = 0.0f;
                switch (e.ability) {
                case Ability::Bolt:
                    fireBolt(0.0f);
                    e.struck = true;
                    m_events.push_back(
                        {EventKind::EnemyCast, e.position + glm::vec3(0, 1.4f * stats.scale, 0)});
                    break;
                case Ability::Volley:
                    for (const float s : {-0.25f, 0.0f, 0.25f}) fireBolt(s);
                    if (e.phase2)
                        for (const float s : {-0.5f, 0.5f}) fireBolt(s);
                    e.struck = true;
                    m_events.push_back(
                        {EventKind::EnemyCast, e.position + glm::vec3(0, 1.4f * stats.scale, 0)});
                    break;
                case Ability::Summon:
                    spawnSummons(e);
                    e.struck = true;
                    break;
                case Ability::Slam: {
                    const glm::vec3 center = e.position + e.forward() * 1.2f;
                    m_events.push_back({EventKind::EnemySlam, center, 40});
                    if (flatDistance(center, m_position) < 4.0f)
                        hitPlayer(e.damage * 1.3f, center, true, int(index));
                    e.struck = true;
                    break;
                }
                case Ability::Dash: m_events.push_back({EventKind::EnemyDash, e.position}); break;
                case Ability::Melee: break;
                }
            }
            break;
        case EnemyState::Strike: {
            float active = stats.active;
            if (e.ability == Ability::Dash) {
                active = 0.45f;
                bool grounded = true;
                moveCapsule(e.position, e.forward() * 12.0f * dt + glm::vec3(0, -0.02f, 0), stats.radius,
                            grounded);
                if (!e.struck &&
                    flatDistance(e.position, m_position) < stats.radius + rules.player.radius + 0.6f) {
                    e.struck = true;
                    hitPlayer(e.damage, e.position, false, int(index));
                }
            } else if (e.ability == Ability::Melee) {
                const float reach = stats.attackRange + 0.4f + rules.player.radius;
                if (!e.struck && inReach(e.position, e.yaw, m_position, reach, boss ? 150.0f : 100.0f)) {
                    e.struck = true;
                    hitPlayer(e.damage, e.position, false, int(index));
                }
                bool grounded = true;
                moveCapsule(e.position, e.forward() * 2.0f * stats.scale * dt + glm::vec3(0, -0.02f, 0),
                            stats.radius, grounded);
            }
            if (e.state == EnemyState::Strike && e.timer >= active) {
                e.state = EnemyState::Recover;
                e.timer = 0.0f;
            }
            break;
        }
        case EnemyState::Recover: {
            const float recover = stats.recover * (e.phase2 ? 0.8f : 1.0f);
            if ((e.kind == EnemyKind::Warden || e.kind == EnemyKind::Brute) && e.ability == Ability::Melee &&
                e.combo == 0 && e.timer >= 0.35f && distance < stats.attackRange + 1.0f &&
                (mge::hash2i(int(m_depth), int(m_kills + int(e.health)), 9u) % 100u) <
                    (e.phase2 ? 65u : 40u)) {
                e.combo = 1;
                startAttack(Ability::Melee);
                break;
            }
            if (e.timer >= recover) {
                e.combo = 0;
                e.state = EnemyState::Chase;
                e.timer = 0.0f;
            }
            break;
        }
        case EnemyState::Stagger:
            if (e.timer >= stats.stagger) {
                e.combo = 0;
                e.state = EnemyState::Chase;
                e.timer = 0.0f;
                e.memory = std::max(e.memory, 3.0f);
            }
            break;
        case EnemyState::Parried:
            if (e.timer >= (boss ? 1.2f : 1.6f)) {
                e.state = EnemyState::Chase;
                e.timer = 0.0f;
            }
            break;
        case EnemyState::Return:
            if (sees) {
                notice();
                break;
            }
            moveTowards(e.home, stats.speed * 0.6f);
            if (flatDistance(e.position, e.home) < 0.5f || e.path.empty()) {
                e.state = EnemyState::Idle;
                e.timer = 0.0f;
                e.health = std::min(e.maxHealth, e.health + e.maxHealth * 0.5f);
            }
            break;
        case EnemyState::Dead: break;
        }
    }

    void Game::updateBolts() {
        const float dt = kStep;
        std::vector<Bolt> bursts; // Firebombs that landed (burst() may add hazards, not bolts)
        for (Bolt& b : m_bolts) {
            if (b.kind == BoltKind::Firebomb) b.velocity.y -= rules.items.gravity * dt;
            const glm::vec3 step = b.velocity * dt;
            const float len = glm::length(step);
            b.life -= dt;
            const bool landed = b.kind == BoltKind::Firebomb && b.position.y + step.y <= m_position.y;
            if (landed ||
                (len > 0.0f && m_dungeon.collider().raycast(mge::Ray(b.position, step / len), len)) ||
                (b.life <= 0.0f && b.kind == BoltKind::Firebomb)) {
                b.life = 0.0f;
                if (b.kind == BoltKind::Firebomb)
                    bursts.push_back(b);
                else
                    m_events.push_back({EventKind::BoltFizzled, b.position});
                continue;
            }
            b.position += step;
            if (b.fromPlayer) {
                for (std::size_t i = 0; i < m_enemies.size(); ++i) {
                    const Enemy& e = m_enemies[i];
                    const float scale = rules.stats(e.kind).scale;
                    if (!e.alive() ||
                        glm::length(b.position - (e.position + glm::vec3(0, chestHeight(scale), 0))) >
                            rules.boltRadius + rules.stats(e.kind).radius + 0.3f * scale)
                        continue;
                    b.life = 0.0f;
                    if (b.kind == BoltKind::Firebomb) {
                        bursts.push_back(b);
                        break;
                    }
                    damageEnemy(i, b.damage, false, b.position - b.velocity);
                    if (hasRelic(Relic::StaminaLeech))
                        m_stamina =
                            std::min(maxStamina(), m_stamina + 4.0f * relicScale(Relic::StaminaLeech));
                    m_hitstop = std::max(m_hitstop, 0.03f);
                    m_events.push_back({EventKind::BoltHit, b.position, 1});
                    break;
                }
                continue;
            }
            const glm::vec3 chest = m_position + glm::vec3(0.0f, 1.1f, 0.0f);
            if (!dead() && glm::length(b.position - chest) < rules.boltRadius + rules.player.radius + 0.2f) {
                b.life = 0.0f;
                if (invulnerable()) continue; // Rolled through
                hitPlayer(b.damage, b.position - b.velocity);
                m_events.push_back({EventKind::BoltHit, b.position, 0});
            }
        }
        m_bolts.erase(
            std::remove_if(m_bolts.begin(), m_bolts.end(), [](const Bolt& b) { return b.life <= 0.0f; }),
            m_bolts.end());
        for (const Bolt& b : bursts) burst(b);
    }

    void Game::updateHazards() {
        const float dt = kStep;
        for (Hazard& h : m_hazards) {
            h.life -= dt;
            if (h.hurtsPlayer) {
                if (!dead() && !invulnerable() &&
                    flatDistance(h.position, m_position) < h.radius + rules.player.radius) {
                    m_health -= rules.fireDps * dt;
                    if (m_health <= 0.0f) {
                        m_health = 0.5f;
                        hitPlayer(1.0f, h.position, true);
                    }
                }
                continue;
            }
            for (std::size_t i = 0; i < m_enemies.size(); ++i) {
                Enemy& e = m_enemies[i];
                if (!e.alive() ||
                    flatDistance(h.position, e.position) > h.radius + rules.stats(e.kind).radius)
                    continue;
                e.health -= rules.fireDps * damageMultiplier(DamageType::Magic) * dt;
                if (e.health <= 0.0f) killEnemy(i);
            }
        }
        m_hazards.erase(std::remove_if(m_hazards.begin(), m_hazards.end(),
                                       [](const Hazard& h) { return h.life <= 0.0f; }),
                        m_hazards.end());
    }

    void Game::updateTraps() {
        for (std::size_t t = 0; t < m_dungeon.traps().size(); ++t) {
            m_trapCooldown[t] = std::max(0.0f, m_trapCooldown[t] - kStep);
            if (trapState(t) != 2) continue;
            const glm::vec3 c = m_dungeon.traps()[t].center;
            auto inside = [&](const glm::vec3& p) {
                return std::abs(p.x - c.x) < 1.9f && std::abs(p.z - c.z) < 1.9f;
            };
            if (!dead() && m_trapCooldown[t] <= 0.0f && inside(m_position) && !invulnerable()) {
                m_trapCooldown[t] = rules.spikePeriod - rules.spikeUp;
                hitPlayer(rules.spikeDamage * (1.0f + 0.1f * float(m_depth - 1)), c, true);
                m_events.push_back({EventKind::SpikeHit, m_position});
            }
            for (std::size_t i = 0; i < m_enemies.size(); ++i) {
                Enemy& e = m_enemies[i];
                if (!e.alive() || e.spikeCooldown > 0.0f || !inside(e.position) || isBoss(e.kind)) continue;
                e.spikeCooldown = rules.spikePeriod - rules.spikeUp;
                damageEnemy(i, rules.spikeEnemyDamage, false, c);
            }
        }
    }

    void Game::updatePickups() {
        for (FloorItem& it : m_items) {
            if (it.taken || dead() || flatDistance(it.position, m_position) > 1.3f) continue;
            it.taken = true;
            if (it.kind == ItemKind::Map) m_mapRevealed = true;
            if (it.kind == ItemKind::Compass) m_compass = true;
            if (it.kind == ItemKind::Lantern) m_lantern = true;
            m_events.push_back({EventKind::ItemTaken, it.position, int(it.kind)});
        }
        for (Pickup& p : m_pickups) {
            if (dead() || flatDistance(p.position, m_position) > 1.3f) continue;
            if (p.kind == PickupKind::Souls)
                m_souls += p.amount;
            else
                m_health = std::min(maxHealth(), m_health + float(p.amount));
            m_events.push_back(
                {EventKind::PickedUp, p.position, p.kind == PickupKind::Souls ? p.amount : -p.amount});
            p.amount = 0;
        }
        m_pickups.erase(
            std::remove_if(m_pickups.begin(), m_pickups.end(), [](const Pickup& p) { return p.amount == 0; }),
            m_pickups.end());
    }

    void Game::updateBossRoom() {
        const Room& room = m_dungeon.rooms()[std::size_t(m_dungeon.bossRoom())];
        if (!m_bossFight && bossAlive() && !dead() && room.containsPoint(m_position, 1.3f)) {
            m_bossFight = true;
            m_dungeon.setGatesClosed(true);
            Enemy& boss = m_enemies[std::size_t(m_boss)];
            boss.state = EnemyState::Notice;
            boss.timer = 0.0f;
            boss.memory = 100.0f;
            m_events.push_back({EventKind::GatesClosed, room.center()});
            m_events.push_back({EventKind::BossAwake, boss.position, int(boss.kind)});
        }
        if (m_bossFight && !bossAlive()) {
            m_bossFight = false;
            m_dungeon.setGatesClosed(false);
            m_events.push_back({EventKind::GatesOpened, room.center()});
            if (m_outcome == RunOutcome::Running) offerRelics(RelicSource::Boss, 50);
        }
    }

    // Living bodies push each other apart (enemies never stack, nor stand inside the player)
    void Game::separate() {
        for (std::size_t i = 0; i < m_enemies.size(); ++i) {
            Enemy& a = m_enemies[i];
            if (!a.alive()) continue;
            const float ra = rules.stats(a.kind).radius;
            glm::vec3 push{0.0f};
            for (std::size_t j = 0; j < m_enemies.size(); ++j) {
                const Enemy& b = m_enemies[j];
                if (i == j || !b.alive()) continue;
                glm::vec3 d = a.position - b.position;
                d.y = 0.0f;
                const float minDist = ra + rules.stats(b.kind).radius;
                const float dist = glm::length(d);
                if (dist >= minDist) continue;
                push += (dist > 1e-4f ? d / dist : glm::vec3(1, 0, 0)) * (minDist - dist) * 0.5f;
            }
            if (!dead()) {
                glm::vec3 d = a.position - m_position;
                d.y = 0.0f;
                const float minDist = ra + rules.player.radius;
                const float dist = glm::length(d);
                if (dist < minDist) push += (dist > 1e-4f ? d / dist : glm::vec3(0, 0, 1)) * (minDist - dist);
            }
            if (glm::length(push) > 1e-4f) {
                bool grounded = true;
                moveCapsule(a.position, push, ra, grounded);
            }
        }
    }

    void Game::step(const Input& pressed) {
        // Presses during a freeze are kept for the step after it, so no input is lost
        m_buffered.light |= pressed.light;
        m_buffered.heavy |= pressed.heavy;
        m_buffered.roll |= pressed.roll;
        m_buffered.interact |= pressed.interact;
        m_buffered.flask |= pressed.flask;
        m_buffered.swap |= pressed.swap;
        m_buffered.item |= pressed.item;
        if (m_outcome == RunOutcome::Victory) return;
        if (choosingRelic()) {
            m_buffered = {};
            return;
        }
        if (m_hitstop > 0.0f) {
            m_hitstop = std::max(0.0f, m_hitstop - kStep);
            return;
        }
        Input input = pressed;
        input.light = m_buffered.light;
        input.heavy = m_buffered.heavy;
        input.roll = m_buffered.roll;
        input.interact = m_buffered.interact;
        input.flask = m_buffered.flask;
        input.swap = m_buffered.swap;
        input.item = m_buffered.item;
        m_buffered = {};
        m_time += kStep;
        const int depthBefore = m_depth;
        updatePlayer(input);
        if (m_depth != depthBefore) return; // A new floor starts next step
        for (std::size_t i = 0; i < m_enemies.size(); ++i) updateEnemy(i);
        for (const auto& [position, room] : m_summonQueue) {
            addEnemy(EnemyKind::Minion, position, 0.0f);
            Enemy& s = m_enemies.back();
            s.summoned = true;
            s.room = room;
            s.state = EnemyState::Notice;
            s.memory = 8.0f;
            s.lastSeen = m_position;
        }
        m_summonQueue.clear();
        updateBolts();
        updateHazards();
        updateTraps();
        updatePickups();
        updateBossRoom();
        separate();
    }

    int Game::lockOnCandidate(float range) const {
        int best = -1;
        float bestScore = 1e9f;
        for (std::size_t i = 0; i < m_enemies.size(); ++i) {
            const Enemy& e = m_enemies[i];
            if (!e.alive()) continue;
            const float d = flatDistance(e.position, m_position);
            if (d > range || !m_dungeon.lineOfSight(m_position, e.position)) continue; // Never through walls
            const float angle = std::abs(wrapAngle(yawOf(e.position - m_position) - m_yaw));
            const float score = d + angle * 3.0f;
            if (score < bestScore) {
                bestScore = score;
                best = int(i);
            }
        }
        return best;
    }

} // namespace hd
