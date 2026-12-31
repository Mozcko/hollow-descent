// Relic choices (chests, shrines, bosses) and what a relic adds
#include "game/run/Game.h"
#include "game/core/GameMath.h"

#include <mge/core/Random.h>
#include <mge/core/ai/Perception.h>
#include <mge/physics/CapsuleCharacterController.h>

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

    // Queues a choice of three (the view shows it and calls chooseRelic). Each slot draws a rarity by the
    // source's odds, then a relic of that rarity; chests may swap slot 3 for a weapon tempering and slot 2
    // for consumables. `salt` makes each chest / boss / boon give a different choice from the same seed
    // The relics of this run, from its seed: first both halves of a few fusions, then others by chance up to
    // the number of each rarity
    void Game::drawRunRelics() {
        mge::Pcg32 rng(mge::hash3i(int(m_runSeed), 0, 0, 0x9e11c5u), 17);
        std::array<int, 3> left{Rules::kRunRelics[0], Rules::kRunRelics[1], Rules::kRunRelics[2]};
        m_runRelics.fill(false);
        auto add = [&](Relic r) {
            const std::size_t rarity = std::size_t(relicInfo(r).rarity);
            if (m_runRelics[std::size_t(r)] || rarity >= left.size() || left[rarity] <= 0) return;
            --left[rarity];
            m_runRelics[std::size_t(r)] = true;
        };
        auto shuffled = [&](int count) {
            std::vector<int> order(static_cast<std::size_t>(count));
            for (int i = 0; i < count; ++i) order[std::size_t(i)] = i;
            for (std::size_t i = order.size(); i > 1; --i)
                std::swap(order[i - 1], order[rng.nextBounded(std::uint32_t(i))]);
            return order;
        };
        const std::vector<int> fusions = shuffled(int(kFusions.size()));
        for (int k = 0; k < Rules::kRunFusions; ++k) {
            add(kFusions[std::size_t(fusions[std::size_t(k)])].a);
            add(kFusions[std::size_t(fusions[std::size_t(k)])].b);
        }
        for (const int i : shuffled(kRelicCount)) add(Relic(i));
    }

    void Game::offerRelics(RelicSource source, int salt) {
        mge::Pcg32 rng(mge::hash3i(int(m_runSeed), m_depth, salt + 7919 * m_choiceSalt++, 0x2e11cu));
        std::array<Offer, 3> choice{};
        // Unique relics are offered until taken; the others never run out. A relic is offered once per choice
        auto taken = [&](Relic r) {
            return !offered(r) || (relicInfo(r).kind == RelicKind::Unique && m_player.hasRelic(r)) ||
                   std::find(choice.begin(), choice.end(), Offer{OfferKind::Relic, r}) != choice.end();
        };
        for (std::size_t slot = 0; slot < 3; ++slot) {
            // Rarity odds by source (common, rare, cursed)
            int w[3] = {80, 20, 0};
            if (source == RelicSource::Treasure) w[0] = 30, w[1] = 70;
            if (source == RelicSource::Boss || source == RelicSource::Challenge) w[0] = 0, w[1] = 100;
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
                    if (relicInfo(Relic(i)).rarity <= Rarity::Rare && !taken(Relic(i)))
                        pool.push_back(Relic(i));
            // Now and then the other half of a fusion, so that a build finds its way
            if (rarity != Rarity::Cursed && rng.nextFloat01() < Rules::kFusionOfferChance) {
                std::vector<Relic> halves;
                for (int i = 0; i < kRelicCount; ++i)
                    if (!taken(Relic(i)) && m_player.completes(Relic(i)) != Relic::Count)
                        halves.push_back(Relic(i));
                if (!halves.empty()) pool = halves;
            }
            if (!pool.empty())
                choice[slot] = {OfferKind::Relic, pool[rng.nextBounded(std::uint32_t(pool.size()))]};
        }
        // Chests sometimes offer to temper the weapon in hand instead of the last relic
        const float temper = source == RelicSource::Chest      ? Rules::kChestUpgradeChance
                             : source == RelicSource::Treasure ? Rules::kTreasureUpgradeChance
                                                               : 0.0f;
        if (m_player.weaponLevel() < kMaxWeaponLevel && rng.nextFloat01() < temper)
            choice[2] = {OfferKind::WeaponUpgrade};
        // …and sometimes a few consumables instead of the second
        if ((source == RelicSource::Chest || source == RelicSource::Treasure) &&
            rng.nextFloat01() < Rules::kChestConsumableChance) {
            choice[1] = {OfferKind::Consumable};
            choice[1].item = Consumable(rng.nextBounded(std::uint32_t(kConsumableCount)));
            choice[1].count = 2 + int(rng.nextBounded(2));
        }
        // A shrine's middle offer is usually a pact not yet sworn
        if (source == RelicSource::Shrine && rng.nextFloat01() < Rules::kPactChance) {
            std::vector<Pact> pacts;
            for (int i = 0; i < kPactCount; ++i)
                if (!m_player.sworn(Pact(i)) && (Pact(i) != Pact::Toll || m_player.m_souls >= 150))
                    pacts.push_back(Pact(i));
            if (!pacts.empty()) {
                choice[1] = {OfferKind::Pact};
                choice[1].pact = std::uint8_t(pacts[rng.nextBounded(std::uint32_t(pacts.size()))]);
            }
        }
        m_choices.push_back(choice);
    }

    // The player picked option `index` (0-2) of the oldest pending choice
    void Game::chooseRelic(int index) {
        if (m_choices.empty()) return;
        const std::array<Offer, 3> choice = m_choices.front();
        m_choices.erase(m_choices.begin());
        if (index < 0 || index > 2) return;
        const Offer offer = choice[std::size_t(index)];
        switch (offer.kind) {
        case OfferKind::Souls: m_player.m_souls += 80 * m_depth; break;
        case OfferKind::Relic: addRelic(offer.relic); break;
        case OfferKind::Consumable: addConsumable(offer.item, offer.count); return;
        case OfferKind::Pact: takePact(Pact(offer.pact)); return;
        case OfferKind::Armor:
            m_player.m_storedArmor.push_back(offer.armor);
            m_events.push_back({EventKind::ArmorTaken, m_player.m_position, int(offer.armor)});
            return;
        case OfferKind::Weapon:
            m_player.m_storedWeapons.push_back({offer.weapon, 0});
            m_events.push_back({EventKind::WeaponTaken, m_player.m_position, int(offer.weapon)});
            return;
        case OfferKind::WeaponUpgrade: {
            int& level = m_player.m_weaponLevels[std::size_t(m_player.m_slot)];
            if (level < kMaxWeaponLevel) ++level;
            m_events.push_back({EventKind::WeaponUpgraded, m_player.m_position, level});
            return;
        }
        }
        m_events.push_back({EventKind::RelicChosen, m_player.m_position, int(offer.relic)});
    }

    // Gives a relic (another copy if it stacks). A few take effect at once: Ember Heart's health, Deep
    // Flask's flask, the Vampire Pact taking the flasks away
    void Game::addRelic(Relic r) {
        if (relicInfo(r).kind == RelicKind::Unique && m_player.hasRelic(r)) return;
        const float healthBefore = m_player.maxHealth();
        const int flasksBefore = m_player.maxFlasks();
        std::uint8_t& copies = m_player.m_relicCopies[std::size_t(r)];
        if (copies < 255) ++copies;
        fuseRelics();
        // More health or flasks come full; less takes away what no longer fits
        const float health = m_player.maxHealth();
        const int flasks = m_player.maxFlasks();
        m_player.m_health = std::min(health, m_player.m_health + std::max(0.0f, health - healthBefore));
        m_player.m_flasks = std::min(flasks, m_player.m_flasks + std::max(0, flasks - flasksBefore));
    }

} // namespace hd
