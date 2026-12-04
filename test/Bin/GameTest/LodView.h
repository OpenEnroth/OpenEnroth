#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/Resources/ResourceManager.h"

#include "Library/LodFormats/LodImage.h"

/**
 * Read-only view of one of the LODs behind `ResourceManager`, for tests that probe which entries a game ships.
 */
class LodView {
 public:
    enum class Kind {
        ICONS,
        ENGLISH_D,
        ICONS_UI,
        BITMAPS,
        SPRITES
    };

    explicit LodView(Kind kind) : _kind(kind) {}

    bool exists(std::string_view name) const {
        ResourceManager *res = engine->resources();
        switch (_kind) {
        case Kind::ICONS: return res->hasIcon(name);
        case Kind::ENGLISH_D: return res->hasEnglishD(name);
        case Kind::ICONS_UI: return res->hasIconsUi(name);
        case Kind::BITMAPS: return res->hasBitmap(name);
        case Kind::SPRITES: return res->hasSprite(name);
        }
        return false;
    }

    /**
     * @param name                      Entry name.
     * @param useDummyOnError           Whether to return the `pending` placeholder for a missing icon.
     * @return                          Cached image, or `nullptr` if the entry is missing.
     */
    LodImage *loadTexture(std::string_view name, bool useDummyOnError = true) {
        if (!exists(name)) {
            if (!useDummyOnError || _kind != Kind::ICONS)
                return nullptr;
            name = "pending";
        }

        auto pos = _cache.find(std::string(name));
        if (pos == _cache.end()) {
            ResourceManager *res = engine->resources();
            LodImage image;
            switch (_kind) {
            case Kind::ICONS: image = res->rawIcon(name); break;
            case Kind::ENGLISH_D: image = res->rawEnglishD(name); break;
            case Kind::ICONS_UI: image = res->rawIconsUi(name); break;
            case Kind::BITMAPS: image = res->rawBitmap(name); break;
            case Kind::SPRITES: break;
            }
            pos = _cache.emplace(std::string(name), std::move(image)).first;
        }
        return &pos->second;
    }

 private:
    Kind _kind;
    std::unordered_map<std::string, LodImage> _cache;
};

inline LodView iconsLodView(LodView::Kind::ICONS);
inline LodView *pIcons_LOD = &iconsLodView;
