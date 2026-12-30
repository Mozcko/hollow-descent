#pragma once

// What the interface is made of (assets/fonts, assets/game/ui): the two typefaces, the carved slabs, the gold
// lozenge and the icons of our own models. The rules it follows are in docs/ART_DIRECTION.md, "Interface".

#include <mge/graphics/Renderer2D.h>
#include <mge/graphics/Texture2D.h>
#include <mge/ui/Ui.h>

#include <glm/glm.hpp>

#include <string>
#include <unordered_map>

namespace hd {

    // The interface's colours: near-black stone, iron, old gold and ember
    namespace ink {
        inline constexpr glm::vec4 kText{0.88f, 0.84f, 0.77f, 1.0f};
        inline constexpr glm::vec4 kMuted{0.64f, 0.60f, 0.54f, 1.0f};
        inline constexpr glm::vec4 kGold{0.90f, 0.83f, 0.64f, 1.0f};   // Headings
        inline constexpr glm::vec4 kBright{1.0f, 0.93f, 0.74f, 1.0f};  // What is chosen
        inline constexpr glm::vec4 kAccent{0.85f, 0.64f, 0.25f, 1.0f}; // Sliders, thin lines
        inline constexpr glm::vec4 kLine{0.69f, 0.55f, 0.29f, 0.55f};
        inline constexpr glm::vec4 kRare{0.50f, 0.72f, 0.92f, 1.0f};
        inline constexpr glm::vec4 kCursed{0.74f, 0.54f, 0.92f, 1.0f};
        inline constexpr glm::vec4 kWarning{0.93f, 0.45f, 0.34f, 1.0f};
    } // namespace ink

    struct UiSkin {
        mge::GpuFont title, body; // Cinzel for headings, EB Garamond for the rest
        mge::Texture2D slab, slabOn, row, rowOn, lozenge, fade, line, icons;

        // False (and logged) if a file is missing
        bool load(mge::GpuDevice& device);

        mge::ui::NineSlice slabSlice(bool chosen) const; // Panels and cards
        mge::ui::NineSlice rowSlice(bool chosen) const;  // Buttons, rows and slots

        // Where a model's icon is in `icons`, by the model's file name ("wpn_sword")
        struct Icon {
            glm::vec2 uvMin{0.0f}, uvMax{0.0f};
        };
        const Icon* icon(const std::string& model) const;

    private:
        std::unordered_map<std::string, Icon> m_icons;
    };

} // namespace hd
