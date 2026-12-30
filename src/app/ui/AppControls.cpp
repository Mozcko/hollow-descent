// The keys and buttons the player chooses: their rows in Settings > Controls, waiting for a new one, and
// controls.cfg (the engine's own lines, next to settings.cfg)
#include "app/core/App.h"

namespace hd::app {

    namespace {
        struct Control {
            const char* label;
            const char* action; // Or the axis
            int direction;      // 0: an action. -1 / 1: the axis's negative / positive key
        };
        constexpr Control kControls[] = {
            {"Forward", "MoveZ", -1},      {"Back", "MoveZ", 1},
            {"Left", "MoveX", -1},         {"Right", "MoveX", 1},
            {"Light attack", "Light", 0},  {"Heavy attack", "Heavy", 0},
            {"Weapon skill", "Skill", 0},  {"Block", "Block", 0},
            {"Roll", "Roll", 0},           {"Interact", "Interact", 0},
            {"Flask", "Flask", 0},         {"Consumable", "Item", 0},
            {"Swap weapon", "Swap", 0},    {"Lock on", "LockOn", 0},
            {"Inventory", "Inventory", 0}, {"Map", "Map", 0},
        };
        bool onPad(const mge::InputBinding& b) {
            return b.type == mge::InputBindingType::GamepadButton;
        }
        // The pair of keys of a movement axis
        std::optional<mge::AxisBinding> keysOf(const mge::ActionMap& map, const std::string& axis) {
            for (const mge::AxisBinding& b : map.axisBindingsFor(axis))
                if (b.type == mge::AxisBindingType::DigitalKeys) return b;
            return std::nullopt;
        }
        std::string nameOf(const mge::InputBinding& b) {
            std::string name = b.type == mge::InputBindingType::Key ? mge::keyName(b.key)
                               : onPad(b)                           ? mge::gamepadButtonName(b.gamepadButton)
                                                                    : mge::mouseButtonName(b.mouseButton);
            if (b.type == mge::InputBindingType::MouseButton) name = "Mouse " + name;
            return name;
        }
    } // namespace

    // The first key and the first pad button of an action, as text
    auto HollowDescentApp::boundTo(const std::string& action, bool pad) const -> std::string {
        for (const mge::InputBinding& b : m_platform->actions().bindingsFor(action))
            if (onPad(b) == pad) return nameOf(b);
        if (pad && action == "Heavy") return "RT";
        if (pad && action == "Skill") return "LT";
        return "";
    }

    // {Action} in a text becomes the key of that action, on the device used last
    auto HollowDescentApp::withKeys(std::string_view text) const -> std::string {
        const bool pad = m_platform->input().lastUsedDevice() == mge::InputDevice::Gamepad;
        std::string out;
        for (std::size_t i = 0; i < text.size(); ++i) {
            const std::size_t end = text[i] == '{' ? text.find('}', i) : std::string_view::npos;
            if (end == std::string_view::npos) {
                out += text[i];
                continue;
            }
            out += "[" + boundTo(std::string(text.substr(i + 1, end - i - 1)), pad) + "]";
            i = end;
        }
        return out;
    }

    void HollowDescentApp::keySettings() {
        const mge::ActionMap& map = m_platform->actions();
        for (int i = 0; i < int(std::size(kControls)); ++i) {
            const Control& c = kControls[i];
            RowLook look;
            look.id = "key" + std::to_string(i);
            look.valueColour = ink::kGold;
            if (m_rebinding == i) {
                look.value = "Press a key or button…";
            } else if (c.direction != 0) {
                if (const auto keys = keysOf(map, c.action))
                    look.value = mge::keyName(c.direction > 0 ? keys->positive : keys->negative);
            } else {
                const std::string pad = boundTo(c.action, true);
                look.value = boundTo(c.action, false) + (pad.empty() ? "" : "   ·   " + pad);
            }
            const Hit h = row(c.label, look);
            if (h.chosen) m_help = "Choose it, then press the new key or button. Escape leaves it as it was";
            if (h.pressed && m_rebinding < 0) {
                m_rebinding = i;
                m_rebindWait = true; // Not the press that chose it
            }
        }
        if (option("Reset the keys")) {
            m_platform->actions().clear();
            bindInput();
            saveControls();
        }
    }

    // Waiting for the new key: called every frame before anything else reads the input. True while it waits
    auto HollowDescentApp::captureControl() -> bool {
        if (m_rebinding < 0) return false;
        const auto pressed = mge::capturePressedInput(m_platform->input());
        if (m_rebindWait) { // Until the press that chose the row is over
            m_rebindWait = pressed.has_value();
            return true;
        }
        if (!pressed) return true;
        const Control& c = kControls[m_rebinding];
        m_rebinding = -1;
        const bool key = pressed->type == mge::InputBindingType::Key;
        if (!(key && pressed->key == mge::Key::Escape)) {
            rebind(c.action, c.direction, *pressed);
            saveControls();
            play(m_sndClick, 0.4f);
        }
        return true;
    }

    // Gives an action (or one side of a movement axis) a new key. Whoever had it takes the old one
    void HollowDescentApp::rebind(const std::string& action, int direction, const mge::InputBinding& to) {
        mge::ActionMap& map = m_platform->actions();
        const bool key = to.type == mge::InputBindingType::Key;
        std::optional<mge::InputBinding> old;
        if (direction != 0) {
            const auto keys = keysOf(map, action);
            if (!key || !keys) return; // Movement is for keys (and the left stick)
            old = mge::InputBinding::fromKey(direction > 0 ? keys->positive : keys->negative);
        } else {
            for (const mge::InputBinding& b : map.bindingsFor(action))
                if (onPad(b) == onPad(to) && !old) old = b;
        }
        if (old && *old == to) return;
        auto setAxis = [&](const std::string& axis, int side, mge::Key k) {
            std::vector<mge::AxisBinding> all = map.axisBindingsFor(axis);
            map.clearAxis(axis);
            for (mge::AxisBinding& b : all) {
                if (b.type == mge::AxisBindingType::DigitalKeys) (side > 0 ? b.positive : b.negative) = k;
                map.bindAxis(axis, b);
            }
        };
        // Whoever had it
        for (const Control& other : kControls) {
            if (other.direction != 0) {
                const auto keys = keysOf(map, other.action);
                if (key && keys && (other.direction > 0 ? keys->positive : keys->negative) == to.key && old &&
                    old->type == mge::InputBindingType::Key)
                    setAxis(other.action, other.direction, old->key);
                continue;
            }
            for (const mge::InputBinding& b : map.bindingsFor(other.action)) {
                if (b != to || other.action == action) continue;
                map.unbind(other.action, b);
                if (old) map.bind(other.action, *old);
            }
        }
        if (direction != 0) {
            setAxis(action, direction, to.key);
            return;
        }
        for (const mge::InputBinding& b : map.bindingsFor(action)) // One a device
            if (onPad(b) == onPad(to)) map.unbind(action, b);
        map.bind(action, to);
    }

    void HollowDescentApp::saveControls() const {
        if (m_headless) return;
        std::ofstream(m_controlsFile) << m_platform->actions().serialize();
    }

    // Only the actions this version knows, so a file from an older one doesn't lose the new ones
    void HollowDescentApp::loadControls(const std::filesystem::path& file) {
        std::ifstream in(file);
        if (!in) return;
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        mge::ActionMap saved;
        if (!saved.deserialize(text)) {
            MGE_LOG_WARN("Game", "controls.cfg can't be read: the keys are the usual ones");
            return;
        }
        mge::ActionMap& map = m_platform->actions();
        for (const Control& c : kControls) {
            if (c.direction != 0) {
                const std::vector<mge::AxisBinding> all = saved.axisBindingsFor(c.action);
                if (all.empty()) continue;
                map.clearAxis(c.action);
                for (const mge::AxisBinding& b : all) map.bindAxis(c.action, b);
                continue;
            }
            const std::vector<mge::InputBinding> all = saved.bindingsFor(c.action);
            if (all.empty()) continue;
            map.clearAction(c.action);
            for (const mge::InputBinding& b : all) map.bind(c.action, b);
        }
    }

} // namespace hd::app
