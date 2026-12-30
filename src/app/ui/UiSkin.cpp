#include "app/ui/UiSkin.h"

#include <mge/core/Assets.h>
#include <mge/core/Log.h>
#include <mge/procgen/FontAtlas.h>

#include <fstream>

namespace hd {

    namespace {
        constexpr float kIconCell = 160.0f; // Pixels, as in assets-src/custom/ui_kit.py

        // The pictures have twice the pixels that they cover at 1280 x 720, so half of them are declared
        mge::ui::NineSlice slice(const mge::Texture2D& texture, float size, float border) {
            mge::ui::NineSlice s;
            s.texture = &texture;
            s.textureSize = glm::vec2(size);
            s.border = {border, border, border, border};
            return s;
        }
    } // namespace

    bool UiSkin::load(mge::GpuDevice& device) {
        title = mge::GpuFont::create(device, mge::loadFontAtlas("fonts/title.json"));
        body = mge::GpuFont::create(device, mge::loadFontAtlas("fonts/body.json"));
        auto picture = [&](const char* name) {
            return mge::Texture2D::fromFile(device, std::string("game/ui/") + name + ".png");
        };
        slab = picture("slab");
        slabOn = picture("slab_on");
        row = picture("row");
        rowOn = picture("row_on");
        lozenge = picture("lozenge");
        fade = picture("fade");
        line = picture("line");
        mge::TextureOptions mipmaps; // Icons are drawn at many sizes
        mipmaps.mipmaps = true;
        icons = mge::Texture2D::fromFile(device, "game/ui/icons.png", mipmaps);
        for (const mge::Texture2D* t : {&slab, &slabOn, &row, &rowOn, &lozenge, &fade, &line, &icons})
            if (!*t) return false;
        if (!title.valid() || !body.valid()) return false;

        std::ifstream index(mge::assetPath("game/ui/icons.txt"));
        std::string name;
        const glm::vec2 cell = kIconCell / glm::vec2(float(icons.width()), float(icons.height()));
        for (glm::vec2 at; index >> name >> at.x >> at.y;) // v points up: row 0 is at the top
            m_icons[name] = {{at.x * cell.x, 1.0f - (at.y + 1.0f) * cell.y},
                             {(at.x + 1.0f) * cell.x, 1.0f - at.y * cell.y}};
        if (m_icons.empty()) MGE_LOG_ERROR("Ui", "No icons in game/ui/icons.txt");
        return !m_icons.empty();
    }

    mge::ui::NineSlice UiSkin::slabSlice(bool chosen) const {
        return slice(chosen ? slabOn : slab, 96.0f, 22.0f);
    }

    mge::ui::NineSlice UiSkin::rowSlice(bool chosen) const {
        return slice(chosen ? rowOn : row, 48.0f, 9.0f);
    }

    const UiSkin::Icon* UiSkin::icon(const std::string& model) const {
        const auto it = m_icons.find(model);
        return it == m_icons.end() ? nullptr : &it->second;
    }

} // namespace hd
