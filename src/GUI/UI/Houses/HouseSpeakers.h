#pragma once

#include <memory>
#include <vector>

#include "GUI/UI/NpcPortrait.h"
#include "GUI/Widgets/GridPanel.h"
#include "GUI/Widgets/Label.h"

#include "Library/Signals/Signal.h"

struct HouseNpcDesc;

/**
 * Portraits of whom the party can talk to in a house, up to three rows of them. Up to three have their names under
 * them, more go two in a row.
 */
class HouseSpeakers : public GridPanel {
 public:
    HouseSpeakers();
    virtual ~HouseSpeakers() override;

    /**
     * @param speakers                  Whom to show in place of the ones before, up to six.
     */
    void setSpeakers(const std::vector<HouseNpcDesc> &speakers);

    /**
     * @return                          Emitted when the player picks somebody, with the index.
     */
    [[nodiscard]] SignalView<int> speakerClicked() {
        return _speakerClicked.view();
    }

 private:
    struct Speaker {
        NpcPortrait portrait;
        Label name;
    };

    std::vector<std::unique_ptr<Speaker>> _speakers;
    Signal<int> _speakerClicked{this};
};
