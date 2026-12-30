#pragma once

#include "game/core/Rules.h"

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <type_traits>
#include <vector>

namespace hd {

    class Game;

    enum class EnemyState : std::uint8_t {
        Idle,
        Wander,
        Notice,
        Chase,
        Retreat, // Casters keep their distance
        Windup,
        Strike,
        Recover,
        Stagger,
        Parried,     // Open to a riposte
        Backstabbed, // Held while the hero's backstab plays out, then gets up
        Return,      // Lost the player: back home
        Dead
    };

    // Bosses' special attacks (the current one while winding up / striking)
    enum class Ability : std::uint8_t {
        Melee,
        Bolt,
        Volley, // Three bolts in a fan
        Slam,   // A shockwave around the boss
        Dash,   // A charge across the room
        Summon  // Raises two minions
    };

    // What a creature weighs when it decides whether (and how) to attack
    struct AttackContext {
        float distance = 0.0f; // To the player, on the ground
        const EnemyStats& stats;
        int livingSummons = 0; // Summoned creatures still alive on the floor
    };

    // A creature of the abyss. The AI every kind shares lives here: perception, chasing along the navmesh,
    // wandering, the attack cycle (windup, strike, recover), staggers, parries, going home. Each kind is a
    // subclass in src/game/enemies/ and overrides only what makes it different.
    class Enemy {
    public:
        static std::unique_ptr<Enemy> create(EnemyKind kind); // The subclass for that kind
        virtual ~Enemy() = default;

        // The kind (its numbers: rules.stats(kind) in Rules.h) and its elite modifier, if any
        EnemyKind kind = EnemyKind::Minion;
        Elite elite = Elite::None;
        glm::vec3 position{0.0f};
        glm::vec3 home{0.0f};
        glm::vec3 knockback{0.0f}; // Velocity, decays
        float yaw = 0.0f;          // Radians, 0 = facing +z
        float health = 0.0f;
        float maxHealth = 0.0f;
        float damage = 0.0f;
        EnemyState state = EnemyState::Idle;
        Ability ability = Ability::Melee;
        // Seconds in the current state (every state change resets it)
        float timer = 0.0f;
        // Cooldowns for special abilities (dash, summon), in seconds; they tick every step
        float abilityCooldown = 0.0f;
        float summonCooldown = 8.0f;
        float hazardTimer = 0.0f; // Burning elites drop fire
        bool struck = false;      // This strike already hit
        int combo = 0;            // Bosses chain a second swing
        int attacks = 0;          // Attacks made (bosses alternate abilities)
        bool phase2 = false;      // The Warden below half health
        bool summoned = false;
        bool caughtUnaware = false; // Backstabbed before it had noticed the hero (the blow hits harder)
        float fuse = -1.0f;         // Explosive elites: seconds left after death (−1 = none)
        // Navmesh waypoints toward the current target, and the time until the path is recomputed
        std::vector<glm::vec3> path;
        float repath = 0.0f;
        glm::vec3 wanderTarget{0.0f};
        // Where it last saw the hero, and how many seconds it will keep looking for it
        glm::vec3 lastSeen{0.0f};
        float memory = 0.0f;
        // Damage soaked toward a stagger
        float poiseDamage = 0.0f;
        // Floor spikes hurt it at most this often
        float spikeCooldown = 0.0f;
        // What it suffers (Game::applyStatus): seconds left, and the damage per second or the open wounds
        struct Affliction {
            float time = 0.0f;
            float power = 0.0f;
        };
        std::array<Affliction, kStatusCount> afflictions{};
        bool suffers(Status s) const { return afflictions[std::size_t(s)].time > 0.0f; }
        // The dungeon room it belongs to (doors close while a room's creatures live)
        int room = -1;
        bool alive() const { return state != EnemyState::Dead; }
        // Fighting: anything but idling, wandering, going home or dead
        bool aggressive() const {
            return state != EnemyState::Idle && state != EnemyState::Wander && state != EnemyState::Return &&
                   state != EnemyState::Dead;
        }
        bool attacking() const { return state == EnemyState::Windup || state == EnemyState::Strike; }
        glm::vec3 forward() const { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }

        // One fixed step of its AI (`index` is its place in the game's list)
        void update(Game& game, std::size_t index);

    protected:
        // Built through create() only; the subclasses below override these hooks
        Enemy() = default;
        Enemy(const Enemy&) = default;
        Enemy& operator=(const Enemy&) = default;

        // In range of the player (and seeing it): the attack to start, or none to keep closing in
        virtual std::optional<Ability> chooseAttack(const AttackContext& context);
        // Percent chance that a melee swing is followed at once by a second one
        virtual unsigned followUpChance() const { return 0; }
        // Below half health (bosses): raise creatures as the second phase begins
        virtual bool summonsOnPhaseTwo() const { return false; }
    };

    // The game's creatures, owned through their base class; indexing and iteration give Enemy&
    // (The iterator dereferences the unique_ptr, so `for (Enemy& e : list)` works.)
    class EnemyList {
        using Storage = std::vector<std::unique_ptr<Enemy>>;
        template <class Base, class T> class Iterator {
        public:
            using iterator_category = std::forward_iterator_tag;
            using value_type = std::remove_const_t<T>;
            using difference_type = std::ptrdiff_t;
            using pointer = T*;
            using reference = T&;
            Iterator() = default;
            explicit Iterator(Base it) : m_it(it) {}
            T& operator*() const { return **m_it; }
            T* operator->() const { return m_it->get(); }
            Iterator& operator++() {
                ++m_it;
                return *this;
            }
            Iterator operator++(int) {
                Iterator before = *this;
                ++m_it;
                return before;
            }
            bool operator==(const Iterator& o) const { return m_it == o.m_it; }
            bool operator!=(const Iterator& o) const { return m_it != o.m_it; }

        private:
            Base m_it{};
        };

    public:
        using iterator = Iterator<Storage::iterator, Enemy>;
        using const_iterator = Iterator<Storage::const_iterator, const Enemy>;

        Enemy& add(std::unique_ptr<Enemy> enemy) { return *m_items.emplace_back(std::move(enemy)); }
        void clear() { m_items.clear(); }
        std::size_t size() const { return m_items.size(); }
        bool empty() const { return m_items.empty(); }
        Enemy& operator[](std::size_t i) { return *m_items[i]; }
        const Enemy& operator[](std::size_t i) const { return *m_items[i]; }
        Enemy& front() { return *m_items.front(); }
        const Enemy& front() const { return *m_items.front(); }
        Enemy& back() { return *m_items.back(); }
        const Enemy& back() const { return *m_items.back(); }
        iterator begin() { return iterator(m_items.begin()); }
        iterator end() { return iterator(m_items.end()); }
        const_iterator begin() const { return const_iterator(m_items.begin()); }
        const_iterator end() const { return const_iterator(m_items.end()); }

    private:
        Storage m_items;
    };

} // namespace hd
