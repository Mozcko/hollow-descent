#pragma once

#include "game/Dungeon.h"
#include "game/Progress.h"
#include "game/Rules.h"

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// The rules of a run, headless and deterministic at 60 Hz: the player (stamina-gated light / heavy attacks,
// shield block with guard breaks, a dodge roll with i-frames, healing flasks), skeletons that notice, chase
// along the navmesh, attack in readable windows or cast bolts from range, chests with relics, a bonfire per
// floor (rest once, level up with souls), the way down, a boss every third floor and permadeath: dying ends
// the run and leaves your souls as an echo for the next one.
namespace hd {

    enum class PlayerAction : std::uint8_t {
        Move,
        Roll,
        LightAttack,
        HeavyAttack,
        Hit,
        GuardBreak,
        Flask,
        Dead
    };

    enum class EnemyState : std::uint8_t {
        Idle,
        Wander,
        Notice,
        Chase,
        Retreat, // Mages keep their distance
        Windup,
        Strike,
        Recover,
        Stagger,
        Return, // Lost the player: back home
        Dead
    };

    enum class RunOutcome : std::uint8_t {
        Running,
        Died,
        Victory
    };

    struct Input {
        glm::vec2 move{0.0f}; // World xz direction (camera-relative, from the view), length ≤ 1
        bool light = false;   // Pressed this step
        bool heavy = false;
        bool roll = false;
        bool interact = false;
        bool flask = false;
        bool block = false; // Held
        // Locked on: the player faces lockYaw (strafing) and attacks towards it
        bool lockOn = false;
        float lockYaw = 0.0f;
    };

    struct Enemy {
        EnemyKind kind = EnemyKind::Minion;
        glm::vec3 position{0.0f};
        glm::vec3 home{0.0f};
        float yaw = 0.0f; // Radians, 0 = facing +z
        float health = 0.0f;
        float maxHealth = 0.0f;
        float damage = 0.0f;
        EnemyState state = EnemyState::Idle;
        float timer = 0.0f;
        bool struck = false; // This strike already hit
        int combo = 0;       // Bosses chain a second swing
        std::vector<glm::vec3> path;
        float repath = 0.0f;
        glm::vec3 wanderTarget{0.0f};
        glm::vec3 lastSeen{0.0f};
        float memory = 0.0f;
        float poiseDamage = 0.0f;
        int room = -1;
        bool alive() const { return state != EnemyState::Dead; }
        bool aggressive() const {
            return state != EnemyState::Idle && state != EnemyState::Wander && state != EnemyState::Return &&
                   state != EnemyState::Dead;
        }
        glm::vec3 forward() const { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }
    };

    struct Bolt {
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f};
        float damage = 0.0f;
        float life = 0.0f;
    };

    struct Chest {
        glm::vec3 position{0.0f};
        float yaw = 0.0f;
        bool opened = false;
        Relic relic = Relic::Count; // What it gave (Count = souls instead: every relic was owned)
    };

    struct EchoDrop {
        bool active = false;
        glm::vec3 position{0.0f};
        int souls = 0;
    };

    enum class EventKind : std::uint8_t {
        PlayerHit,
        Blocked,
        GuardBroken,
        PlayerDied,
        Rolled,
        Attack,
        EnemyHit,
        EnemyStaggered,
        EnemyNoticed,
        EnemyKilled,
        EnemyCast,
        BoltHit,
        BoltFizzled,
        Rested,
        LeveledUp,
        FlaskUsed,
        FlaskEmpty,
        ChestOpened,
        EchoRecovered,
        Descended,
        BossDefeated,
        Victory,
        NotEnoughStamina,
        NeedBoss // Tried the way down with the boss alive
    };
    struct Event {
        EventKind kind;
        glm::vec3 position{0.0f};
        int value = 0;
    };

    class Game {
    public:
        static constexpr float kStep = 1.0f / 60.0f;
        Rules rules;

        // A new run from the first floor. `echo` = the souls a previous run left behind
        explicit Game(std::uint32_t runSeed = 1, Echo echo = {});
        void step(const Input& input);

        // --- The run ---
        std::uint32_t runSeed() const { return m_runSeed; }
        int depth() const { return m_depth; }
        RunOutcome outcome() const { return m_outcome; }
        int souls() const { return m_souls; }
        int kills() const { return m_kills; }
        int level(Stat s) const { return m_levels[std::size_t(s)]; }
        int levelsBought() const { return m_levels[0] + m_levels[1] + m_levels[2]; }
        int nextLevelCost() const { return Rules::levelCost(levelsBought()); }
        bool hasRelic(Relic r) const { return (m_relics >> unsigned(r)) & 1u; }
        std::vector<Relic> relics() const;
        // The echo still waiting somewhere deeper (or on this floor, until it is picked up)
        Echo pendingEcho() const { return m_echo; }
        // The echo this run leaves behind once it has ended in death
        Echo deathEcho() const { return {m_outcome == RunOutcome::Died ? m_depth : 0, m_droppedSouls}; }

        // --- The floor ---
        const Dungeon& dungeon() const { return m_dungeon; }
        const std::vector<Enemy>& enemies() const { return m_enemies; }
        const std::vector<Bolt>& bolts() const { return m_bolts; }
        const std::vector<Chest>& chests() const { return m_chests; }
        const EchoDrop& echoDrop() const { return m_echoDrop; }
        bool restedHere() const { return m_rested; }
        int bossIndex() const { return m_boss; } // -1 on floors without a boss
        bool bossAlive() const;

        // --- The player ---
        glm::vec3 playerPosition() const { return m_position; }
        float playerYaw() const { return m_yaw; }
        float health() const { return m_health; }
        float maxHealth() const;
        float stamina() const { return m_stamina; }
        float maxStamina() const;
        int flasks() const { return m_flasks; }
        int maxFlasks() const;
        PlayerAction action() const { return m_action; }
        float actionTime() const { return m_actionTime; } // Seconds into the current action
        bool blocking() const { return m_blocking; }
        bool invulnerable() const;
        bool dead() const { return m_action == PlayerAction::Dead; }
        float damageMultiplier() const;
        float moveSpeed() const;

        // What E would do here (for the prompt): nothing, open a chest, rest, descend
        enum class Interaction : std::uint8_t {
            None,
            Chest,
            Bonfire,
            Descend
        };
        Interaction interaction() const;
        bool nearBonfire() const;
        // Spend souls on a level (only at the bonfire); false if too poor or too far
        bool levelUp(Stat stat);

        // The closest living enemy within range in front (lock-on target), or -1
        int lockOnCandidate(float range = 14.0f) const;
        std::vector<Event>& events() { return m_events; }

        // Tests
        void setPlayer(const glm::vec3& position, float yaw);
        void setStamina(float stamina) { m_stamina = stamina; }
        void setHealth(float health) { m_health = health; }
        void setSouls(int souls) { m_souls = souls; }
        void giveRelic(Relic r) { m_relics |= 1u << unsigned(r); }
        Enemy& enemy(std::size_t i) { return m_enemies[i]; }
        void clearEnemies() {
            m_enemies.clear();
            m_hitThisSwing.clear();
            m_boss = -1;
        }
        void addEnemy(EnemyKind kind, const glm::vec3& position, float yaw = 0.0f);
        void startFloor(int depth);

    private:
        void updatePlayer(const Input& input);
        void updateEnemy(std::size_t index);
        void updateBolts();
        void separate();
        void damageEnemy(std::size_t index, float damage, bool heavy);
        void hitPlayer(float damage, const glm::vec3& from, bool unblockable = false);
        void alertNear(const glm::vec3& position, float radius);
        bool spend(float cost);
        void interact();
        bool moveCapsule(glm::vec3& feet, const glm::vec3& delta, float radius, bool& grounded) const;

        std::uint32_t m_runSeed = 1;
        int m_depth = 1;
        RunOutcome m_outcome = RunOutcome::Running;
        int m_souls = 0;
        int m_droppedSouls = 0;
        int m_kills = 0;
        std::array<int, 3> m_levels{0, 0, 0};
        std::uint32_t m_relics = 0;
        Echo m_echo;

        Dungeon m_dungeon;
        std::vector<Enemy> m_enemies;
        std::vector<Bolt> m_bolts;
        std::vector<Chest> m_chests;
        EchoDrop m_echoDrop;
        bool m_rested = false;
        int m_boss = -1;

        glm::vec3 m_position{0.0f};
        float m_yaw = 3.14159265f;
        float m_verticalSpeed = 0.0f;
        bool m_grounded = true;
        float m_health = 100.0f;
        float m_stamina = 100.0f;
        float m_staminaCooldown = 0.0f;
        int m_flasks = 3;
        bool m_flaskHealed = false;
        bool m_blocking = false;
        PlayerAction m_action = PlayerAction::Move;
        float m_actionTime = 0.0f;
        glm::vec2 m_rollDirection{0.0f};
        std::vector<bool> m_hitThisSwing;
        std::vector<Event> m_events;
    };

} // namespace hd
