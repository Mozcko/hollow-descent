#pragma once

#include "game/core/Rules.h"

#include <mge/core/Random.h>

#include <vector>

// Who waits in a room, and how they stand: creatures drawn from the floor's roster within the room's threat
// budget, sometimes as a group with a plan instead of whoever fits
namespace hd {

    enum class Encounter : std::uint8_t {
        Loose,  // Whoever fits, wherever
        Pack,   // Many of the weakest, together
        Line,   // The toughest in front, a caster behind
        Ambush, // One in the open, the others still along the walls until the hero is well inside
    };
    struct EncounterPlan {
        Encounter type = Encounter::Loose;
        std::vector<EnemyKind> kinds; // At most five; only the first may go over the budget
    };

    EncounterPlan planEncounter(mge::Pcg32& rng, int depth, int budget);
    // A common creature of the floor's roster, by weight, among those that fit (Count = none does)
    EnemyKind pickKind(mge::Pcg32& rng, int depth, int budget);

} // namespace hd
