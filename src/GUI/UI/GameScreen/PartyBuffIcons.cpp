#include "PartyBuffIcons.h"

#include <array>
#include <memory>
#include <string>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/Graphics/AtlasLayout.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Party.h"
#include "Engine/Resources/ResourceManager.h"
#include "Engine/Timer.h"
#include "Engine/mm7_data.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/BuffIconRedraw.h"
#include "GUI/UI/UIGame.h"

#include "Utility/String/Ascii.h"

static constexpr int INFO_PANEL_TOP = 130; // Where the info panel starts in the right column's art.

static constexpr std::array<Pointi, 14> BUFF_ICON_POSITIONS = {{ // In the info panel.
    {9, 117},
    {29, 117},
    {54, 117},
    {74, 117},
    {96, 117},
    {113, 117},
    {146, 117},
    {9, 149},
    {29, 149},
    {54, 149},
    {74, 149},
    {96, 149},
    {121, 149},
    {144, 149}
}};

static constexpr std::array<uint8_t, 14> pPartySpellbuffsUI_smthns = {
    {14, 1, 10, 4, 7, 2, 9, 3, 6, 15, 8, 3, 12, 0}};

static constexpr std::array<PartyBuff, 14> spellBuffsAtRightPanel = {
    {PARTY_BUFF_FEATHER_FALL, PARTY_BUFF_RESIST_FIRE, PARTY_BUFF_RESIST_AIR,
     PARTY_BUFF_RESIST_WATER, PARTY_BUFF_RESIST_MIND, PARTY_BUFF_RESIST_EARTH,
     PARTY_BUFF_RESIST_BODY, PARTY_BUFF_HEROISM, PARTY_BUFF_HASTE,
     PARTY_BUFF_SHIELD, PARTY_BUFF_STONE_SKIN, PARTY_BUFF_PROTECTION_FROM_MAGIC,
     PARTY_BUFF_IMMOLATION, PARTY_BUFF_DAY_OF_GODS}};

/**
 * Buff icons of the right panel redrawn at 1.5x for the current skin, see `BuffIconRedraw.h`.
 */
struct RedrawnBuffIcons {
    GraphicsImage *panel = nullptr; // The panel these were made from.
    std::unique_ptr<GraphicsImage> erasedPanel; // The panel without its painted outlines, at 1x.
    std::array<std::unique_ptr<GraphicsImage>, 14> atlases; // 126 animation frames of each icon at 1.5x.
    std::array<std::unique_ptr<GraphicsImage>, 14> offImages; // Each icon's outline at 1.5x.
    std::array<Recti, 14> rects; // In pixels from the top left corner of the info panel at 1.5x.
};

static Color buffIconLineColor(GraphicsImage *panel) {
    std::string name = ascii::toLower(panel->name());
    if (name.contains("ib-r-b"))
        return Color(95, 178, 215);
    if (name.contains("ib-r-c"))
        return Color(122, 31, 31);
    return Color(82, 60, 15);
}

/**
 * @return                              The redrawn buff icons when the interface is at 1.5x, made on first use for the
 *                                      current skin, or null at any other scale.
 */
static RedrawnBuffIcons *redrawnBuffIcons() {
    static RedrawnBuffIcons result;

    if (render->uiTransform().scale != 1.5f)
        return nullptr;
    if (result.panel == game_ui_rightframe.get())
        return &result;

    std::vector<LodImage> icons;
    std::vector<BuffIconSource> sources;
    for (int i = 0; i < 14; i++) {
        icons.push_back(engine->resources()->rawIcon(fmt::format("isn-{:02}", i + 1)));
        sources.push_back({icons.back().image, BUFF_ICON_POSITIONS[i] + Pointi(0, INFO_PANEL_TOP)});
    }

    RgbaImageView panel = game_ui_rightframe->rgba();
    Color lineColor = buffIconLineColor(game_ui_rightframe.get());
    result.panel = game_ui_rightframe.get();
    result.erasedPanel = GraphicsImage::Create(eraseBuffIconOutlines(panel, sources, lineColor));
    for (int i = 0; i < 14; i++) {
        RedrawnBuffIcon icon = redrawBuffIcon(i, sources[i], panel, lineColor);
        result.rects[i] = Recti(icon.rect.topLeft() - Pointi(0, INFO_PANEL_TOP * 3 / 2), icon.rect.size());
        result.atlases[i] = GraphicsImage::Create(buffIconAtlas(icon, icons[i].palette));
        result.offImages[i] = GraphicsImage::Create(buffIconOffImage(icon, lineColor));
    }
    return &result;
}

PartyBuffIcons::PartyBuffIcons() {
    setTransparentForMouseEvents(true);
}

GraphicsImage *PartyBuffIcons::rightPanelImage() {
    if (RedrawnBuffIcons *redrawn = redrawnBuffIcons())
        return redrawn->erasedPanel.get();
    return game_ui_rightframe.get();
}

//----- (0044162D) --------------------------------------------------------
void PartyBuffIcons::paint(Renderer *renderer) {
    Pointi infoOrigin = rect().topLeft();
    if (RedrawnBuffIcons *redrawn = redrawnBuffIcons()) {
        for (int i = 0; i < spellBuffsAtRightPanel.size(); ++i) {
            if (pParty->pPartyBuffs[spellBuffsAtRightPanel[i]].Active()) {
                AtlasLayout layout({16, 8}, redrawn->rects[i].size());
                int frame = (animTimer->time().realtimeMilliseconds() / 20 + 20 * pPartySpellbuffsUI_smthns[i]) % 126;
                renderer->DrawQuad2DScaled(redrawn->atlases[i], layout[frame], infoOrigin, redrawn->rects[i].topLeft());
            } else {
                Recti all(Pointi(0, 0), redrawn->offImages[i]->size());
                renderer->DrawQuad2DScaled(redrawn->offImages[i], all, infoOrigin, redrawn->rects[i].topLeft());
            }
        }
        return;
    }

    for (int i = 0; i < spellBuffsAtRightPanel.size(); ++i) {
        if (pParty->pPartyBuffs[spellBuffsAtRightPanel[i]].Active()) {
            std::shared_ptr<GraphicsImage> icon = party_buff_icons[i];
            AtlasLayout layout({16, 8}, {icon->width() / 16, icon->height() / 8});
            int frame = (animTimer->time().realtimeMilliseconds() / 20 + 20 * pPartySpellbuffsUI_smthns[i]) % 126;
            renderer->DrawQuad2D(icon, layout[frame], infoOrigin + BUFF_ICON_POSITIONS[i]);
        }
    }
}
