// Input: the bindings, lock-on (choosing, switching and losing a target) and the demo player
#include "app/core/App.h"

namespace hd::app {

    // Keyboard / mouse and gamepad bindings for every action and axis (names used across the app)
    void HollowDescentApp::bindInput() {
        auto& actions = m_platform->actions();
        actions.bindAxis("MoveX", mge::Key::D, mge::Key::A);
        actions.bindAxis("MoveZ", mge::Key::S, mge::Key::W);
        actions.bindAxis("MoveX", mge::GamepadAxis::LeftX);
        actions.bindAxis("MoveZ", mge::GamepadAxis::LeftY);
        actions.bindAxis("LookX", mge::GamepadAxis::RightX);
        actions.bindAxis("LookY", mge::GamepadAxis::RightY);
        actions.bind("Light", mge::MouseButton::Left);
        actions.bind("Light", mge::Key::J);
        actions.bind("Light", mge::GamepadButton::RightShoulder);
        actions.bind("Heavy", mge::MouseButton::Right);
        actions.bind("Heavy", mge::Key::K);
        actions.bindAxis("HeavyTrigger", mge::GamepadAxis::RightTrigger);
        actions.bind("Skill", mge::Key::V);
        actions.bindAxis("SkillTrigger", mge::GamepadAxis::LeftTrigger);
        actions.bind("Block", mge::Key::LeftShift);
        actions.bind("Block", mge::Key::L);
        actions.bind("Block", mge::GamepadButton::LeftShoulder);
        actions.bind("Roll", mge::Key::Space);
        actions.bind("Roll", mge::GamepadButton::East);
        actions.bind("Flask", mge::Key::R);
        actions.bind("Flask", mge::GamepadButton::West);
        actions.bind("Interact", mge::Key::E);
        actions.bind("Interact", mge::GamepadButton::South);
        actions.bind("Item", mge::Key::C);
        actions.bind("Item", mge::GamepadButton::DpadDown);
        actions.bind("Swap", mge::Key::F);
        actions.bind("Swap", mge::GamepadButton::North);
        actions.bind("LockOn", mge::Key::Q);
        actions.bind("LockOn", mge::MouseButton::Middle);
        actions.bind("LockOn", mge::GamepadButton::RightStick);
        actions.bind("Map", mge::Key::M);
        actions.bind("Map", mge::Key::Tab);
        actions.bind("Map", mge::GamepadButton::Back);
        actions.bind("Inventory", mge::Key::I);
        actions.bind("Inventory", mge::GamepadButton::DpadUp);
        actions.bind("Pause", mge::Key::Escape);
        actions.bind("Pause", mge::GamepadButton::Start);
    }

    // A creature the hero can see (lock-on never goes through walls)
    auto HollowDescentApp::visible(const hd::Enemy& e) const -> bool {
        return m_game->dungeon().lineOfSight(m_game->player().position(), e.position);
    }

    // Locks on to the best target in front, or releases the lock
    void HollowDescentApp::toggleLockOn() {
        if (m_lockedEnemy >= 0) {
            m_lockedEnemy = -1;
            m_camera.clearLockOn();
            return;
        }
        int target = m_game->lockOnCandidate();
        if (target < 0) {
            std::vector<glm::vec3> positions;
            std::vector<int> indices;
            for (std::size_t i = 0; i < m_game->enemies().size(); ++i)
                if (m_game->enemies()[i].alive() && visible(m_game->enemies()[i])) {
                    positions.push_back(m_game->enemies()[i].position);
                    indices.push_back(int(i));
                }
            if (auto best =
                    mge::selectLockOnTarget(m_camera.position(), m_camera.forward(), positions, 16.0f))
                target = indices[*best];
        }
        m_lockedEnemy = target;
        if (target >= 0) play(m_sndClick, 0.4f);
    }

    // While locked: a flick of the mouse or right stick moves the lock to the next creature on that side
    void HollowDescentApp::flickLockOn(float mouseX, float stickX, float dt) {
        m_flickCooldown = std::max(0.0f, m_flickCooldown - dt);
        m_flickMouse *= std::exp(-dt * 12.0f); // Only the last ~0.1 s of movement counts
        if (m_lockedEnemy < 0) {
            m_flickMouse = 0.0f;
            m_stickFlicked = false;
            return;
        }
        m_flickMouse += mouseX;
        int direction = 0;
        if (std::abs(m_flickMouse) > 90.0f) direction = m_flickMouse > 0.0f ? 1 : -1;
        const bool stick = std::abs(stickX) > 0.7f;
        if (stick && !m_stickFlicked) direction = stickX > 0.0f ? 1 : -1;
        m_stickFlicked = stick || (m_stickFlicked && std::abs(stickX) > 0.3f);
        if (direction == 0 || m_flickCooldown > 0.0f) return;
        m_flickMouse = 0.0f;
        m_flickCooldown = 0.25f;

        std::vector<glm::vec3> positions;
        std::vector<int> indices;
        std::size_t current = std::size_t(-1);
        for (std::size_t i = 0; i < m_game->enemies().size(); ++i) {
            const hd::Enemy& e = m_game->enemies()[i];
            if (!e.alive() || (int(i) != m_lockedEnemy && !visible(e))) continue;
            if (int(i) == m_lockedEnemy) current = positions.size();
            positions.push_back(e.position);
            indices.push_back(int(i));
        }
        const glm::vec3 forward = m_camera.forward();
        const glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f)));
        if (auto next = mge::switchLockOnTarget(m_camera.position(), forward, right, positions, current,
                                                direction, 22.0f)) {
            m_lockedEnemy = indices[*next];
            play(m_sndClick, 0.3f);
        }
    }

    // Drops the lock when the target dies, goes out of sight or too far
    void HollowDescentApp::updateLockOn(float dt) {
        if (m_lockedEnemy < 0) return;
        if (std::size_t(m_lockedEnemy) >= m_game->enemies().size()) {
            m_lockedEnemy = -1;
            m_camera.clearLockOn();
            return;
        }
        const hd::Enemy& enemy = m_game->enemies()[std::size_t(m_lockedEnemy)];
        // A target hidden behind a wall for a moment keeps the lock; for longer, it lets go
        m_lockHidden = visible(enemy) ? 0.0f : m_lockHidden + dt;
        if (!enemy.alive() || m_game->player().dead() || m_lockHidden > 1.0f ||
            glm::distance(enemy.position, m_game->player().position()) > 22.0f) {
            m_lockHidden = 0.0f;
            m_lockedEnemy = -1;
            m_camera.clearLockOn();
        } else {
            const float scale = m_game->rules.stats(enemy.kind).scale * enemy.size;
            m_camera.setLockOnTarget(enemy.position + glm::vec3(0.0f, 1.3f * scale, 0.0f));
        }
    }

    // HD_DEMO: the Bot of the rules plays by itself, for tests, captures and benchmarks
    auto HollowDescentApp::demoInput() -> hd::Input {
        return m_bot.think(*m_game);
    }

    // HD_KEYS="Down Down Return" (SDL's key names): presses them one after another, 8 frames apart from frame
    // 20, to go through the menus in a capture
    void HollowDescentApp::debugKeys() {
        static const std::vector<SDL_Scancode> keys = [] {
            std::vector<SDL_Scancode> out;
            const char* list = std::getenv("HD_KEYS");
            std::istringstream names(list ? list : "");
            for (std::string name; names >> name;) out.push_back(SDL_GetScancodeFromName(name.c_str()));
            return out;
        }();
        const std::uint64_t frame = time().frameCount();
        if (frame < 20 || (frame - 20) / 8 >= keys.size()) return;
        const std::uint64_t phase = (frame - 20) % 8;
        if (phase != 0 && phase != 4) return;
        SDL_Event e{};
        e.type = phase == 0 ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        e.key.scancode = keys[std::size_t((frame - 20) / 8)];
        e.key.key = SDL_GetKeyFromScancode(e.key.scancode, SDL_KMOD_NONE, false);
        e.key.down = phase == 0;
        SDL_PushEvent(&e);
    }

} // namespace hd::app
