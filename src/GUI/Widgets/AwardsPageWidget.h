#pragma once

#include <memory>
#include <vector>

#include "GUI/Toolkit/GridWidget.h"
#include "GUI/Toolkit/Label.h"
#include "GUI/Toolkit/ScrollArea.h"

#include "CharacterPageWidget.h"

class Character;

/**
 * Page of the character screen with a character's awards, which scroll when they don't fit.
 */
class AwardsPageWidget : public CharacterPageWidget {
 public:
    AwardsPageWidget();
    virtual ~AwardsPageWidget() override;

    /**
     * @param character                 Character whose awards the page shows. Another one's start at the first award.
     * @offset 0x419100
     */
    void setCharacter(const Character *character);

    /**
     * @return                          Scroll bar of the awards.
     */
    [[nodiscard]] ScrollBar *scrollBar() {
        return _area.scrollBar();
    }

 private:
    const Character *_character = nullptr;
    Label _title;
    ScrollArea _area;
    GridWidget _list;
    std::vector<std::unique_ptr<Label>> _awards;
};
