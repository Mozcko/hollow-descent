#pragma once

#include "game/run/Game.h"

namespace hd {

    // A player that plays by itself: explores a floor for its chests, fights (dodges, parries, drinks),
    // levels up, takes relics that go together, beats the boss and goes down. It is no expert: `skill` is how
    // often it answers a blow it sees coming. HD_DEMO shows it playing; tools/bot plays hundreds of runs with
    // it to see where they end
    class Bot {
    public:
        explicit Bot(float skill = 0.75f) : m_skill(skill) {}
        // What it presses this step
        Input think(const Game& game);
        // Between blows: picks relics and spends souls at the bonfire (the menus' part)
        void manage(Game& game);

    private:
        bool answers(const Enemy& enemy, int index) const; // Does it see this attack coming?
        Input fight(const Game& game, int target);
        glm::vec3 objective(const Game& game);
        glm::vec2 towards(const Game& game, const glm::vec3& goal);

        float m_skill = 0.75f;
        int m_tick = 0;
        int m_pathTick = -100;
        glm::vec3 m_next{0.0f}, m_pathGoal{0.0f};
        glm::vec3 m_lastPlace{0.0f};
        int m_stuck = 0;
        int m_asideUntil = 0; // Going around something until then
        glm::vec2 m_aside{0.0f};
        int m_target = -1, m_targetTick = 0; // Whom it fights, and when it last hurt them
        float m_targetHealth = 0.0f;
        int m_given = -1, m_givenUntil = 0; // Whom it gave up on, and until when
        int m_depth = 0;
        int m_floorTick = 0;
    };

} // namespace hd
