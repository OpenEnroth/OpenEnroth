#pragma once

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "Core/Time/Duration.h"

#include "Engine/Objects/CharacterEnums.h"

#include "GUI/UI/ParchmentBox.h"
#include "GUI/UI/ScrollingSky.h"
#include "GUI/UI/UIPopup.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/ListPanel.h"
#include "GUI/Widgets/Picture.h"

class GraphicsImage;
class GUIFont;
class GUIWindow_PartyCreation;

/**
 * Tree of party creation: the screen's art with the four characters, their stats and skills, the classes and the
 * skills to pick from, laid out where vanilla has them. The selected character and row of stats are the ones of the
 * current item in the list of the stats, which has a column for each character.
 */
class PartyCreationGui : public Gui, public PopupHost {
 public:
    /**
     * @param window                    The party creation window, whose name input and outcome the buttons set.
     */
    explicit PartyCreationGui(GUIWindow_PartyCreation *window);
    virtual ~PartyCreationGui() override;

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

    /**
     * Brings the widgets up to date with the party, the selection and the name being typed.
     */
    void updateScreen();

    /**
     * @param name                      Name for the character whose name was being typed. A blank one changes nothing.
     */
    void setTypedName(std::string_view name);

    /**
     * @param point                     Mouse position in the window.
     * @return                          Title and text of the popup for the point. The text is empty where there's
     *                                  none.
     */
    [[nodiscard]] std::pair<std::string, std::string> popupAt(Pointi point) const;

    /**
     * @param anchor                    Makes no difference, party creation keeps vanilla's layout on its screen.
     * @return                          The top left corner of the 640x480 screen, which vanilla has at the origin.
     */
    [[nodiscard]] virtual Pointi popupOffset(PopupAnchor anchor) const override {
        return _screen.rect().topLeft();
    }

 private:
    /**
     * @return                          The selected row of stats, see `statsInRows`.
     */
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

 private:
    struct Column {
        Picture portrait;
        Picture classIcon;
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
        std::array<Button, 7> stats;
    };

    GUIWindow_PartyCreation *_window = nullptr;
    Duration _errorExpireTime;
    int _nameEditCharacter = 0;

    std::shared_ptr<GraphicsImage> _backgroundImage;
    std::array<std::shared_ptr<GraphicsImage>, 9> _classIcons;
    std::array<std::shared_ptr<GraphicsImage>, 22> _portraits;
    std::array<std::shared_ptr<GraphicsImage>, 19> _arrowlFrames;
    std::array<std::shared_ptr<GraphicsImage>, 19> _arrowrFrames;
    std::unique_ptr<GUIFont> _titleFont;

    Picture _background;
    ScrollingSky _sky;
    CanvasPanel _screen;
    Picture _top;
    Label _title;
    ListPanel _stats; // Seven of each character.
    std::array<Column, 4> _columns;
    Picture _frame;
    Picture _arrowLeft;
    Picture _arrowRight;
    Label _availableSkillsHeader;
    std::array<Label, 9> _availableSkills;
    std::array<Button, 9> _availableSkillButtons;
    Label _classHeader;
    std::array<Label, 9> _classNames;
    std::array<Button, 9> _classButtons;
    Label _bonusHeader;
    Label _bonus;
    Button _ok;
    Button _clear;
    Button _minus;
    Button _plus;
    ParchmentBox _error;
};
