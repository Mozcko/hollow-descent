#pragma once

// The player's settings (view only: none of them changes the rules): display, controls, audio and graphics,
// saved as "key value" lines in settings.cfg next to the progress file.

#include <glm/vec2.hpp>

#include <array>
#include <filesystem>

namespace hd {

    // Graphics quality presets; Custom = the advanced values match none of them
    enum class Quality {
        Low,
        Medium,
        High,
        Ultra,
        Custom
    };
    inline constexpr int kQualityPresets = 4; // Low..Ultra
    // The frame rate caps the menu offers (0 = unlimited)
    inline constexpr std::array<int, 7> kFrameCaps{30, 60, 100, 120, 180, 240, 0};
    const char* qualityName(Quality quality);

    struct Settings {
        // General
        bool fullscreen = false;
        bool vsync = true;
        int maxFps = 0;              // Frame rate cap, one of kFrameCaps (0 = unlimited)
        glm::ivec2 resolution{0, 0}; // Window size picked in the menu (0 = the size the window opened at)
        int uiSize = 1;              // Index into the UI size presets (kUiSizes, App.h)
        int performance = 0;         // Overlay: 0 off, 1 FPS, 2 detailed
        float sensitivity = 0.15f;
        bool invertY = false;
        float cameraShake = 1.0f; // 0 = off
        float flashes = 1.0f;     // The white of a blow on a body: 0 = none
        int textSize = 0;         // 0 normal, 1 large, 2 larger (the text alone; uiSize scales everything)
        bool lessons = true;      // The first floor's tablets teach to fight
        bool damageNumbers = false;
        float volume = 1.0f; // Master, and each kind of sound under it
        float music = 1.0f;
        float effects = 1.0f; // The interface's sounds, too
        float voices = 1.0f;

        // Graphics
        float renderScale = 1.0f; // The 3D scene's resolution against the window's
        bool autoScale = false;   // Lowers it by itself while the game runs under 60 FPS (AutoScale)
        float brightness = 1.0f;  // Exposure
        float visibility = 0.5f;  // How much the dark is lifted (the dungeon sight pass): 0 = none, 1 = most
        bool shadows = true;
        bool bloom = true;
        bool antiAliasing = true;
        bool vignette = true;
        bool mist = true;           // Volumetric fog: the light seen in the air
        bool contactShadows = true; // Ambient occlusion: darker corners

        // Advanced
        int shadowResolution = 2048; // Per cascade
        int shadowCascades = 3;
        float shadowDistance = 35.0f; // Metres
        float bloomIntensity = 0.5f;
        float bloomThreshold = 1.0f;
        float contrast = 1.08f;
        float saturation = 0.9f;
        float warmth = 0.08f; // Colour temperature: < 0 cooler, > 0 warmer
        float vignetteStrength = 0.45f;
        float fieldOfView = 55.0f; // Vertical, degrees

        // Missing file or keys keep their defaults; values are clamped to what the menu allows
        void load(const std::filesystem::path& file);
        bool save(const std::filesystem::path& file) const;
        void clamp();

        void applyQuality(Quality quality); // Render scale, shadows, bloom, anti-aliasing, mist
        Quality quality() const;            // The preset these values match, or Custom
        void resetAdvanced();               // The advanced values back to their defaults (quality stays)
    };

} // namespace hd
