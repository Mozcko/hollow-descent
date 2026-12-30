#include "app/core/Settings.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <string>
#include <type_traits>

namespace hd {

    namespace {
        // Every saved setting with its name in settings.cfg; loading and saving both walk this list
        template <class S, class F> void fields(S& s, F&& f) {
            f("fullscreen", s.fullscreen);
            f("vsync", s.vsync);
            f("max_fps", s.maxFps);
            f("width", s.resolution.x);
            f("height", s.resolution.y);
            f("ui_size", s.uiSize);
            f("performance", s.performance);
            f("sensitivity", s.sensitivity);
            f("invert_y", s.invertY);
            f("camera_shake", s.cameraShake);
            f("flashes", s.flashes);
            f("text_size", s.textSize);
            f("lessons", s.lessons);
            f("damage_numbers", s.damageNumbers);
            f("volume", s.volume);
            f("music", s.music);
            f("effects", s.effects);
            f("voices", s.voices);
            f("render_scale", s.renderScale);
            f("auto_scale", s.autoScale);
            f("brightness", s.brightness);
            f("visibility", s.visibility);
            f("shadows", s.shadows);
            f("bloom", s.bloom);
            f("fxaa", s.antiAliasing);
            f("vignette", s.vignette);
            f("mist", s.mist);
            f("contact_shadows", s.contactShadows);
            f("shadow_resolution", s.shadowResolution);
            f("shadow_cascades", s.shadowCascades);
            f("shadow_distance", s.shadowDistance);
            f("bloom_intensity", s.bloomIntensity);
            f("bloom_threshold", s.bloomThreshold);
            f("contrast", s.contrast);
            f("saturation", s.saturation);
            f("warmth", s.warmth);
            f("vignette_strength", s.vignetteStrength);
            f("field_of_view", s.fieldOfView);
        }

        struct Preset {
            float renderScale;
            bool shadows;
            int shadowResolution, shadowCascades;
            float shadowDistance;
            bool bloom, antiAliasing, mist, contactShadows;
        };
        constexpr Preset kPresets[kQualityPresets] = {
            {0.75f, false, 1024, 1, 20.0f, false, false, false, false}, // Low
            {1.0f, true, 1024, 2, 25.0f, true, true, false, true},      // Medium
            {1.0f, true, 2048, 3, 35.0f, true, true, true, true},       // High (the defaults)
            {1.0f, true, 4096, 4, 60.0f, true, true, true, true},       // Ultra
        };
    } // namespace

    const char* qualityName(Quality quality) {
        switch (quality) {
        case Quality::Low: return "Low";
        case Quality::Medium: return "Medium";
        case Quality::High: return "High";
        case Quality::Ultra: return "Ultra";
        case Quality::Custom: break;
        }
        return "Custom";
    }

    // Reads settings.cfg (missing or broken values keep their defaults)
    void Settings::load(const std::filesystem::path& file) {
        std::ifstream in(file);
        std::string key;
        double value = 0.0;
        while (in >> key >> value)
            fields(*this, [&](const char* name, auto& field) {
                if (key == name) field = static_cast<std::remove_reference_t<decltype(field)>>(value);
            });
        clamp();
    }

    // Writes settings.cfg
    bool Settings::save(const std::filesystem::path& file) const {
        std::ofstream out(file);
        fields(*this, [&](const char* name, const auto& field) { out << name << ' ' << field << '\n'; });
        return bool(out);
    }

    // Keeps every value inside its valid range
    void Settings::clamp() {
        resolution = {std::max(resolution.x, 0), std::max(resolution.y, 0)};
        uiSize = std::clamp(uiSize, 0, 3);
        if (std::find(kFrameCaps.begin(), kFrameCaps.end(), maxFps) == kFrameCaps.end()) maxFps = 0;
        performance = std::clamp(performance, 0, 2);
        sensitivity = std::clamp(sensitivity, 0.03f, 0.5f);
        cameraShake = std::clamp(cameraShake, 0.0f, 1.0f);
        flashes = std::clamp(flashes, 0.0f, 1.0f);
        textSize = std::clamp(textSize, 0, 2);
        for (float* v : {&volume, &music, &effects, &voices}) *v = std::clamp(*v, 0.0f, 1.0f);
        renderScale = std::clamp(renderScale, 0.5f, 1.0f);
        brightness = std::clamp(brightness, 0.5f, 1.8f);
        visibility = std::clamp(visibility, 0.0f, 1.0f);
        shadowResolution = shadowResolution <= 1024 ? 1024 : shadowResolution <= 2048 ? 2048 : 4096;
        shadowCascades = std::clamp(shadowCascades, 1, 4);
        shadowDistance = std::clamp(shadowDistance, 15.0f, 80.0f);
        bloomIntensity = std::clamp(bloomIntensity, 0.0f, 1.5f);
        bloomThreshold = std::clamp(bloomThreshold, 0.5f, 2.0f);
        contrast = std::clamp(contrast, 0.8f, 1.4f);
        saturation = std::clamp(saturation, 0.0f, 1.5f);
        warmth = std::clamp(warmth, -0.5f, 0.5f);
        vignetteStrength = std::clamp(vignetteStrength, 0.0f, 1.0f);
        fieldOfView = std::clamp(fieldOfView, 45.0f, 80.0f);
    }

    // A graphics preset sets the advanced options at once
    void Settings::applyQuality(Quality quality) {
        if (quality == Quality::Custom) return;
        const Preset& p = kPresets[int(quality)];
        renderScale = p.renderScale;
        shadows = p.shadows;
        shadowResolution = p.shadowResolution;
        shadowCascades = p.shadowCascades;
        shadowDistance = p.shadowDistance;
        bloom = p.bloom;
        antiAliasing = p.antiAliasing;
        mist = p.mist;
        contactShadows = p.contactShadows;
    }

    // The preset the advanced options match, or Custom
    Quality Settings::quality() const {
        for (int i = 0; i < kQualityPresets; ++i) {
            const Preset& p = kPresets[i];
            // With shadows off, their resolution and range don't matter
            const bool shadowsMatch =
                shadows == p.shadows &&
                (!shadows || (shadowResolution == p.shadowResolution && shadowCascades == p.shadowCascades &&
                              std::abs(shadowDistance - p.shadowDistance) < 0.5f));
            if (std::abs(renderScale - p.renderScale) < 0.01f && shadowsMatch && bloom == p.bloom &&
                antiAliasing == p.antiAliasing && mist == p.mist && contactShadows == p.contactShadows)
                return Quality(i);
        }
        return Quality::Custom;
    }

    // Advanced options back to their defaults
    void Settings::resetAdvanced() {
        const Settings defaults;
        shadowResolution = defaults.shadowResolution;
        shadowCascades = defaults.shadowCascades;
        shadowDistance = defaults.shadowDistance;
        bloomIntensity = defaults.bloomIntensity;
        bloomThreshold = defaults.bloomThreshold;
        contrast = defaults.contrast;
        saturation = defaults.saturation;
        warmth = defaults.warmth;
        vignetteStrength = defaults.vignetteStrength;
        fieldOfView = defaults.fieldOfView;
    }

} // namespace hd
