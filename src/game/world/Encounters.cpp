#include "game/world/Encounters.h"

#include <algorithm>

namespace hd {

    EnemyKind pickKind(mge::Pcg32& rng, int depth, int budget = 1 << 20) {
        const Roster& roster = rosterOfDepth(depth);
        int total = 0;
        for (const RosterEntry& e : roster)
            if (threatOf(e.kind) <= budget) total += e.weight;
        if (total <= 0) return EnemyKind::Count;
        int r = int(rng.nextBounded(std::uint32_t(total)));
        for (const RosterEntry& e : roster) {
            if (threatOf(e.kind) > budget) continue;
            if (r < e.weight) return e.kind;
            r -= e.weight;
        }
        return EnemyKind::Count;
    }

    namespace {
        // Many of the weakest kind the floor has: three at least, or it isn't a pack
        std::vector<EnemyKind> pack(int depth, int budget) {
            EnemyKind weakest = EnemyKind::Count;
            for (const RosterEntry& e : rosterOfDepth(depth))
                if (e.weight > 0 && !kRules.stats(e.kind).ranged &&
                    (weakest == EnemyKind::Count || threatOf(e.kind) < threatOf(weakest)))
                    weakest = e.kind;
            const int many = weakest == EnemyKind::Count ? 0 : std::min(5, budget / threatOf(weakest));
            return many >= 3 ? std::vector<EnemyKind>(std::size_t(many), weakest) : std::vector<EnemyKind>{};
        }

        // The toughest that leaves room for a caster, the caster, and whoever else fits
        std::vector<EnemyKind> line(mge::Pcg32& rng, int depth, int budget) {
            EnemyKind caster = EnemyKind::Count, front = EnemyKind::Count;
            for (const RosterEntry& e : rosterOfDepth(depth))
                if (e.weight > 0 && kRules.stats(e.kind).ranged &&
                    (caster == EnemyKind::Count || rng.nextFloat01() < 0.5f))
                    caster = e.kind;
            if (caster == EnemyKind::Count) return {};
            budget -= threatOf(caster);
            for (const RosterEntry& e : rosterOfDepth(depth))
                if (e.weight > 0 && !kRules.stats(e.kind).ranged && threatOf(e.kind) <= budget &&
                    (front == EnemyKind::Count || threatOf(e.kind) > threatOf(front)))
                    front = e.kind;
            if (front == EnemyKind::Count) return {};
            budget -= threatOf(front);
            std::vector<EnemyKind> kinds{front, caster};
            if (const EnemyKind more = pickKind(rng, depth, budget); more != EnemyKind::Count)
                kinds.push_back(more);
            return kinds;
        }
    } // namespace

    EncounterPlan planEncounter(mge::Pcg32& rng, int depth, int budget) {
        const float roll = rng.nextFloat01();
        EncounterPlan plan;
        if (roll < 0.2f) {
            plan = {Encounter::Pack, pack(depth, budget)};
        } else if (roll < 0.45f) {
            plan = {Encounter::Line, line(rng, depth, budget)};
        }
        if (!plan.kinds.empty()) return plan;
        // Whoever fits: the first always comes, then up to five
        plan.type = Encounter::Loose;
        for (int n = 0; n < 5; ++n) {
            const EnemyKind kind = pickKind(rng, depth, n == 0 ? 1 << 20 : budget);
            if (kind == EnemyKind::Count) break;
            budget -= threatOf(kind);
            plan.kinds.push_back(kind);
        }
        if (roll > 0.8f && depth >= 2 && plan.kinds.size() >= 2) plan.type = Encounter::Ambush;
        return plan;
    }

} // namespace hd
