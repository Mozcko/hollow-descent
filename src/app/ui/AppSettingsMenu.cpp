// The settings menu, and how the settings reach the window, the renderers and the mixer
#include "app/core/App.h"

namespace hd::app {

    // The tabs of settings (saved to settings.cfg when it closes). Every row says what it does at the foot
    void HollowDescentApp::settingsMenu() {
        beginMenu("settings", mge::ui::Anchor::Center, {800, 0});
        menuTitle("Settings");
        static const std::vector<std::string> kTabs{"General",   "Graphics", "Sound",   "Controls",
                                                    "Interface", "Access",   "Advanced"};
        tabs(m_settingsTab, kTabs);
        m_ui.beginScroll("settings", 283.0f); // Seven rows, whatever the tab, so the slab keeps its size
        bool graphics = false;
        switch (m_settingsTab) {
        case 0: graphics = generalSettings(); break;
        case 1: graphics = graphicsSettings(); break;
        case 2: soundSettings(); break;
        case 3: controlSettings(); break;
        case 4: interfaceSettings(); break;
        case 5: accessSettings(); break;
        default: graphics = advancedSettings(); break;
        }
        m_ui.endScroll();
        helpLine();
        const bool back = option("Back") || backPressed();
        endMenu();
        if (graphics) applyGraphics();
        if (back) closeSettings();
    }

    // Saves them and goes back to where they were opened
    void HollowDescentApp::closeSettings() {
        if (!m_headless) m_settings.save(m_settingsFile);
        m_screen = m_settingsFromTitle ? Screen::Title : Screen::Pause;
    }

    auto HollowDescentApp::generalSettings() -> bool {
        hd::Settings& st = m_settings;
        bool changed = toggle("Fullscreen", st.fullscreen, "Fill the monitor, without borders");
        changed |= resolutionStepper();
        changed |= toggle("V-Sync", st.vsync,
                          "Never more FPS than the monitor shows: no torn frames, a little more delay");
        std::vector<std::string> caps;
        int cap = 0;
        for (std::size_t i = 0; i < hd::kFrameCaps.size(); ++i) {
            caps.push_back(hd::kFrameCaps[i] > 0 ? std::to_string(hd::kFrameCaps[i]) : "Unlimited");
            if (hd::kFrameCaps[i] == st.maxFps) cap = int(i);
        }
        if (stepper("Max FPS", cap, caps,
                    st.vsync ? "V-Sync is on: the monitor is the limit too"
                             : "Limits how many frames are drawn each second")) {
            st.maxFps = hd::kFrameCaps[std::size_t(cap)];
            changed = true;
        }
        changed |= valueSlider("Brightness", st.brightness, 0.5f, 1.8f, 0.05f, percent(st.brightness),
                               "The light of the whole picture");
        changed |= valueSlider("Visibility", st.visibility, 0.0f, 1.0f, 0.05f, percent(st.visibility),
                               "How much of the dark is lifted, above all around the hero");
        return changed;
    }

    auto HollowDescentApp::graphicsSettings() -> bool {
        hd::Settings& st = m_settings;
        bool changed = false;
        // Low..Ultra; Custom shows when the values match none (picking moves to a preset)
        std::vector<std::string> names;
        for (int q = 0; q <= hd::kQualityPresets; ++q) names.emplace_back(hd::qualityName(hd::Quality(q)));
        int quality = int(st.quality());
        if (stepper("Quality", quality, names, "Sets the options below and the shadows' detail at once")) {
            if (quality == int(hd::Quality::Custom)) quality = 0; // Wraps past Custom
            st.applyQuality(hd::Quality(quality));
            changed = true;
        }
        changed |= valueSlider("Render scale", st.renderScale, 0.5f, 1.0f, 0.05f, percent(st.renderScale),
                               "The resolution of the 3D world. Lower is faster and softer");
        changed |= toggle("Automatic resolution", st.autoScale,
                          "Lowers the render scale by itself while the game runs under 60 FPS");
        changed |= toggle("Shadows", st.shadows, "Shadows cast by the moonlight");
        changed |= toggle("Bloom", st.bloom, "Fire and magic glow");
        changed |= toggle("Mist", st.mist, "The light of fire and moon, seen in the air");
        changed |=
            toggle("Contact shadows", st.contactShadows, "Darker corners, and feet that touch the floor");
        changed |= toggle("Anti-aliasing", st.antiAliasing, "Smooths the jagged edges");
        changed |= toggle("Vignette", st.vignette, "Darkens the corners of the screen");
        return changed;
    }

    void HollowDescentApp::soundSettings() {
        hd::Settings& st = m_settings;
        bool changed = valueSlider("Master volume", st.volume, 0.0f, 1.0f, 0.05f, percent(st.volume),
                                   "Everything you hear");
        changed |= valueSlider("Music", st.music, 0.0f, 1.0f, 0.05f, percent(st.music),
                               "The themes of the strata and their guardians");
        changed |= valueSlider("Effects", st.effects, 0.0f, 1.0f, 0.05f, percent(st.effects),
                               "Blows, steps, creatures and the abyss itself");
        changed |=
            valueSlider("Voices", st.voices, 0.0f, 1.0f, 0.05f, percent(st.voices), "Those who speak to you");
        if (changed) applyAudio();
    }

    void HollowDescentApp::controlSettings() {
        hd::Settings& st = m_settings;
        valueSlider("Camera sensitivity", st.sensitivity, 0.03f, 0.5f, 0.01f, percent(st.sensitivity / 0.15f),
                    "How fast the camera turns");
        toggle("Invert Y", st.invertY, "Up looks down");
        keySettings();
    }

    // What makes the game easier to see, read and bear
    void HollowDescentApp::accessSettings() {
        hd::Settings& st = m_settings;
        valueSlider("Camera shake", st.cameraShake, 0.0f, 1.0f, 0.1f, percent(st.cameraShake),
                    "How much heavy blows shake the picture");
        valueSlider("Flashes", st.flashes, 0.0f, 1.0f, 0.1f, percent(st.flashes),
                    "The white flash of a body that is struck");
        stepper("Text size", st.textSize, {"Normal", "Large", "Larger"},
                "The text alone. Interface size makes everything bigger");
        toggle("First floor lessons", st.lessons,
               "Tablets on the first floor teach to dodge, block, parry and backstab");
        toggle("Damage numbers", st.damageNumbers, "How much each of your blows takes");
    }

    void HollowDescentApp::interfaceSettings() {
        std::vector<std::string> sizes;
        for (const UiSize& size : kUiSizes) sizes.emplace_back(size.name);
        stepper("Interface size", m_settings.uiSize, sizes, "Bars, menus and text");
        static const std::vector<std::string> kPerf{"Off", "FPS", "Detailed"};
        stepper("Performance", m_settings.performance, kPerf, "Shows the frame rate at the top");
    }

    auto HollowDescentApp::advancedSettings() -> bool {
        hd::Settings& st = m_settings;
        bool changed = false;
        static const std::vector<std::string> kShadowSizes{"1024", "2048", "4096"};
        int size = st.shadowResolution <= 1024 ? 0 : st.shadowResolution <= 2048 ? 1 : 2;
        if (stepper("Shadow detail", size, kShadowSizes, "Pixels of each shadow map")) {
            st.shadowResolution = 1024 << size;
            changed = true;
        }
        static const std::vector<std::string> kCascades{"1", "2", "3", "4"};
        int cascades = st.shadowCascades - 1;
        if (stepper("Shadow cascades", cascades, kCascades, "More keep near shadows sharp")) {
            st.shadowCascades = cascades + 1;
            changed = true;
        }
        changed |= valueSlider("Shadow distance", st.shadowDistance, 15.0f, 80.0f, 5.0f,
                               decimal(st.shadowDistance, 0) + " m", "How far away shadows are drawn");
        valueSlider("Field of view", st.fieldOfView, 45.0f, 80.0f, 1.0f, decimal(st.fieldOfView, 0) + "°",
                    "How wide the camera sees");
        changed |= valueSlider("Bloom strength", st.bloomIntensity, 0.0f, 1.5f, 0.05f,
                               decimal(st.bloomIntensity, 2), "How strong the glow is");
        changed |= valueSlider("Bloom threshold", st.bloomThreshold, 0.5f, 2.0f, 0.05f,
                               decimal(st.bloomThreshold, 2), "How bright something must be to glow");
        changed |= valueSlider("Contrast", st.contrast, 0.8f, 1.4f, 0.01f, decimal(st.contrast, 2),
                               "The distance between light and dark");
        changed |= valueSlider("Saturation", st.saturation, 0.0f, 1.5f, 0.05f, percent(st.saturation),
                               "How vivid the colours are");
        changed |= valueSlider("Warmth", st.warmth, -0.5f, 0.5f, 0.01f, decimal(st.warmth, 2),
                               "Colder below zero, warmer above");
        changed |= valueSlider("Vignette strength", st.vignetteStrength, 0.0f, 1.0f, 0.05f,
                               percent(st.vignetteStrength), "How dark the corners get");
        if (option("Reset advanced")) {
            st.resetAdvanced();
            changed = true;
        }
        return changed;
    }

    // The volumes onto the mixer's buses (the music sits under the rest)
    void HollowDescentApp::applyAudio() {
        if (!m_audio) return;
        m_audio->setMasterVolume(m_settings.volume);
        m_audio->setBusVolume(mge::AudioBus::Music, 0.55f * m_settings.music);
        m_audio->setBusVolume(mge::AudioBus::Effects, m_settings.effects);
        m_audio->setBusVolume(mge::AudioBus::Ui, m_settings.effects);
        m_audio->setBusVolume(mge::AudioBus::Voice, m_settings.voices);
    }

    // Window sizes offered in the settings (those that fit the display)
    auto HollowDescentApp::resolutions() const -> std::vector<glm::ivec2> {
        glm::ivec2 usable{1920, 1040};
        if (m_platform) {
            SDL_Rect bounds{};
            if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(m_platform->getWindow().getSDLWindow()),
                                           &bounds))
                usable = {bounds.w, bounds.h};
        }
        constexpr int kTitleBar = 48;
        std::vector<glm::ivec2> sizes;
        for (const glm::ivec2 size :
             {glm::ivec2{960, 540}, glm::ivec2{1280, 720}, glm::ivec2{1366, 768}, glm::ivec2{1600, 900},
              glm::ivec2{1920, 1080}, glm::ivec2{2560, 1440}, glm::ivec2{3200, 1800}, glm::ivec2{3840, 2160}})
            if (size.x <= usable.x && size.y + kTitleBar <= usable.y) sizes.push_back(size);
        if (sizes.empty()) sizes.push_back({960, 540});
        return sizes;
    }

    // The resolution picker; true when it changed
    auto HollowDescentApp::resolutionStepper() -> bool {
        if (m_settings.fullscreen) { // Always the monitor's own size
            int only = 0;
            stepper("Resolution", only, {"Desktop"}, "Fullscreen always uses the monitor's own size");
            return false;
        }
        const std::vector<glm::ivec2> sizes = resolutions();
        std::vector<std::string> names;
        int current = -1;
        for (std::size_t i = 0; i < sizes.size(); ++i) {
            names.push_back(std::to_string(sizes[i].x) + " × " + std::to_string(sizes[i].y));
            if (sizes[i] == m_settings.resolution) current = int(i);
        }
        const bool custom = current < 0;
        if (custom) {
            names.insert(names.begin(),
                         std::to_string(int(m_uiScreen.x)) + " × " + std::to_string(int(m_uiScreen.y)));
            current = 0;
        }
        if (!stepper("Resolution", current, names, "The size of the window") || (custom && current == 0))
            return false;
        m_settings.resolution = sizes[std::size_t(custom ? current - 1 : current)];
        return true;
    }

    // Applies the graphics settings to the renderers (shadows, post-processing, window, vsync)
    void HollowDescentApp::applyGraphics() {
        const hd::Settings& st = m_settings;
        if (m_post) {
            mge::PostSettings post;
            post.renderScale = std::max(0.5f, st.renderScale * m_autoScale.scale());
            post.bloom = st.bloom;
            post.bloomThreshold = st.bloomThreshold;
            post.bloomIntensity = st.bloomIntensity;
            post.tonemap = mge::Tonemap::Aces;
            post.exposure = st.brightness;
            post.colorGrading = true;
            post.grade.contrast = st.contrast;
            post.grade.saturation = st.saturation;
            post.grade.temperature = st.warmth;
            post.vignette = st.vignette ? st.vignetteStrength : 0.0f;
            post.fxaa = st.antiAliasing;
            post.dither = false;
            post.ssao = st.contactShadows;
            post.ssaoRadius = 0.7f;
            post.ssaoIntensity = 1.3f;
            m_post->setSettings(post);
        }
        if (m_shadows) {
            mge::ShadowSettings shadows = m_shadows->settings();
            shadows.resolution = std::uint32_t(st.shadowResolution);
            shadows.cascadeCount = st.shadowCascades;
            shadows.maxDistance = std::min(st.shadowDistance, kSightReach); // Beyond, only fog
            m_shadows->setSettings(shadows);
        }
        const bool vsync = st.vsync && !m_bench; // The benchmark runs as fast as it can
        if (m_gpu && m_gpu->vsync() != vsync) m_gpu->setVsync(vsync);
        if (!std::getenv("MGE_MAX_FPS")) // A cap asked for in the environment stays
            setMaxFps(m_bench ? 0.0
                              : double(st.maxFps)); // The frame rate cap (the engine's loop waits it out)
        if (m_platform && !m_headless) {
            // Fullscreen is borderless at the monitor's own size (changing the monitor's mode shuffles
            // windows between monitors); the resolution sizes the window, centred on its own monitor
            SDL_Window* window = m_platform->getWindow().getSDLWindow();
            const SDL_DisplayID display = SDL_GetDisplayForWindow(window);
            if (st.fullscreen != m_appliedFullscreen) {
                SDL_SetWindowFullscreenMode(window, nullptr);
                SDL_SetWindowFullscreen(window, st.fullscreen);
                m_appliedFullscreen = st.fullscreen;
                m_appliedResolution = {0, 0}; // Back in a window: size it again
            }
            if (!st.fullscreen && st.resolution.x > 0 && st.resolution != m_appliedResolution) {
                // A saved size that doesn't fit this monitor becomes the largest one that does
                const std::vector<glm::ivec2> sizes = resolutions();
                if (std::find(sizes.begin(), sizes.end(), st.resolution) == sizes.end()) {
                    glm::ivec2 fit = sizes.front();
                    for (const glm::ivec2 size : sizes)
                        if (size.x <= st.resolution.x && size.y <= st.resolution.y) fit = size;
                    m_settings.resolution = fit;
                }
                SDL_SetWindowSize(window, st.resolution.x, st.resolution.y);
                // Wayland doesn't let a window place itself: the compositor keeps it where it is
                const char* driver = SDL_GetCurrentVideoDriver();
                if (!driver || std::string_view(driver) != "wayland")
                    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED_DISPLAY(display),
                                          SDL_WINDOWPOS_CENTERED_DISPLAY(display));
                m_appliedResolution = st.resolution;
            }
        }
    }

} // namespace hd::app
