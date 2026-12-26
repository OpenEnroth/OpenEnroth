#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "Core/Time/Duration.h"

#include "Engine/Objects/CharacterEnums.h"

#include "GUI/Screen.h"
#include "GUI/UI/Popups/MessagePopup.h"
#include "GUI/UI/ScrollingSkyWidget.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasWidget.h"
#include "GUI/Widgets/GridWidget.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/LineEdit.h"
#include "GUI/Widgets/ListEntryButton.h"
#include "GUI/Widgets/ListWidget.h"
#include "GUI/Widgets/ImageWidget.h"

#include "Library/Signals/Signal.h"
#include "Library/Geometry/Point.h"

class GraphicsImage;
class GUIFont;

bool PlayerCreation_Choose4Skills();

/**
 * Party creation: the 640x480 screen at the interface scale in the middle of the window, with the four characters,
 * their stats and skills, the classes and the skills to pick from where vanilla has them. The selected character and
 * row of stats are the ones of the current item in the list of the stats, which has a column for each character.
 */
class PartyCreationScreen : public Screen {
 public:
    PartyCreationScreen();
    virtual ~PartyCreationScreen() override;

    virtual void updateWidgets() override;

    /**
     * Emits `cancelled()`.
     */
    virtual void escape() override;

    /**
     * @return                          Signal emitted when the player accepts the party, which has every bonus point
     *                                  spent and four skills for each character then.
     */
    [[nodiscard]] SignalView<> &accepted() {
        return _accepted;
    }

    /**
     * @return                          Signal emitted when the player leaves without a party.
     */
    [[nodiscard]] SignalView<> &cancelled() {
        return _cancelled;
    }

    /**
     * @return                          Index of the selected character, whose stat the plus and minus buttons change.
     */
    [[nodiscard]] int selectedCharacter() const {
        return _stats.currentIndex() / 7;
    }

    /**
     * Selects a character, and keeps the selected row.
     *
     * @param characterIndex            The character.
     */
    void setSelectedCharacter(int characterIndex);

    /**
     * @return                          The stat of the selected row.
     */
    [[nodiscard]] Attribute selectedAttribute() const;

    [[nodiscard]] virtual std::optional<PopupSubject> popupSubjectAt(Pointi point) override;

 private:
    [[nodiscard]] int selectedRow() const {
        return _stats.currentIndex() % 7;
    }
    void updateColumn(int i);
    void selectCharacter(int characterIndex);
    void stepFace(int characterIndex, int step);
    void stepVoice(int characterIndex, int step);
    void increaseAttribute();
    void decreaseAttribute();
    void chooseAvailableSkill(int index);
    void changeClass(Class classType);
    void tryAcceptParty();
    void resetParty();
    void removeSkill(int characterIndex, int order);
    void editName(int characterIndex);

    /**
     * Gives the character the name that the player typed, unless it's blank.
     */
    void acceptName();

 private:
    /**
     * The stats of the characters side by side. Left and right select another character with the sound of a click on
     * it.
     */
    class StatList : public ListWidget {
     protected:
        virtual bool keyPressEvent(const PlatformKeyEvent *event) override;
    };

    struct Column {
        ImageWidget portrait;
        ImageWidget classIcon;
        Label className;
        Label race;
        Label name;
        Label skillsHeader;
        std::array<Label, 7> statNames;
        std::array<Label, 7> statValues;
        std::array<Label, 4> skills;
        Button nameButton;
        Button faceLeft;
        Button faceRight;
        Button voiceLeft;
        Button voiceRight;
        std::array<Button, 4> skillButtons;
        Button select;
        std::array<ListEntryButton, 7> stats;
    };

    Signal<> _accepted;
    Signal<> _cancelled;
    Duration _errorExpireTime;
    LineEdit _nameEdit; // Over the name in the column of the character that is being named.
    int _nameEditCharacter = 0;

    std::shared_ptr<GraphicsImage> _backgroundImage;
    std::array<std::shared_ptr<GraphicsImage>, 9> _classIcons;
    std::array<std::shared_ptr<GraphicsImage>, 22> _portraits;
    std::array<std::shared_ptr<GraphicsImage>, 19> _arrowlFrames;
    std::array<std::shared_ptr<GraphicsImage>, 19> _arrowrFrames;
    std::unique_ptr<GUIFont> _titleFont;

    ImageWidget _background;
    ScrollingSkyWidget _sky;
    CanvasWidget _canvas;
    ImageWidget _top;
    Label _title;
    StatList _stats; // Seven of each character.
    std::array<Column, 4> _columns;
    ImageWidget _frame;
    ImageWidget _arrowLeft;
    ImageWidget _arrowRight;
    GridWidget _skillsTable; // A column for each character.
    GridWidget _availableSkillsTable;
    Label _availableSkillsHeader;
    std::array<Label, 9> _availableSkills;
    std::array<Button, 9> _availableSkillButtons;
    GridWidget _classTable;
    Label _classHeader;
    std::array<Label, 9> _classNames;
    std::array<Button, 9> _classButtons;
    Label _bonusHeader;
    Label _bonus;
    Button _ok;
    Button _clear;
    Button _minus;
    Button _plus;
    MessagePopup _error;
};
