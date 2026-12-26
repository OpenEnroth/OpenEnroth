#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Engine/MapEnums.h"

#include "GUI/Toolkit/GridWidget.h"
#include "GUI/Toolkit/Label.h"

#include "Library/Signals/Signal.h"

#include "NpcPortraitWidget.h"

class GraphicsImage;
struct NPCData;

/**
 * Type of NPC you can have dialogue with inside house.
 */
enum class HouseNpcType {
    HOUSE_PROPRIETOR, // default resident in non-simple houses (shop owner, temple priest etc.).
    HOUSE_NPC,        // regular NPC, have description in NPCs table, @npc field is points to it.
    HOUSE_TRANSITION  // transition point to different map, @targetMapID contains ID of target map.
};
using enum HouseNpcType;

struct HouseNpcDesc {
    HouseNpcType type = HOUSE_PROPRIETOR;
    std::string label = ""; // Status bar text over the portrait.
    std::string name = ""; // Text under the portrait.
    std::shared_ptr<GraphicsImage> icon;
    MapId targetMapID = MAP_INVALID;
    NPCData *npc = nullptr;
};

/**
 * Portraits of whom the party can talk to in a house, up to three rows of them. Up to three have their names under
 * them, more go two in a row.
 */
class HouseSpeakersWidget : public GridWidget {
 public:
    HouseSpeakersWidget();
    virtual ~HouseSpeakersWidget() override;

    /**
     * @param speakers                  Whom to show in place of the ones before, up to six.
     */
    void setSpeakers(const std::vector<HouseNpcDesc> &speakers);

    /**
     * @return                          Emitted when the player picks somebody, with the index.
     */
    [[nodiscard]] SignalView<int> &speakerClicked() {
        return _speakerClicked;
    }

 private:
    struct Speaker {
        NpcPortraitWidget portrait;
        Label name;
    };

    std::vector<std::unique_ptr<Speaker>> _speakers;
    Signal<int> _speakerClicked;
};
