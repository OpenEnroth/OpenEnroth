#pragma once

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "Core/Time/Duration.h"

#include "Engine/Objects/CharacterEnums.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/ParchmentBox.h"
#include "GUI/UI/ScrollingSky.h"
#include "GUI/UI/UIPopup.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/ListItemButton.h"
#include "GUI/Widgets/ListPanel.h"
#include "GUI/Widgets/Picture.h"

class GraphicsImage;
class GUIFont;

bool PlayerCreation_Choose4Skills();

bool PartyCreationUI_Loop();

/**
 * Party creation: the 640x480 screen at the interface scale in the middle of the window, with the four characters,
 * their stats and skills, the classes and the skills to pick from where vanilla has them. The selected character and
 * row of stats are the ones of the current item in the list of the stats, which has a column for each character.
 */
class GUIWindow_PartyCreation : public GUIWindow, public PopupHost {
 public:
    GUIWindow_PartyCreation();
    virtual ~GUIWindow_PartyCreation() override;

    virtual void updateWidgets() override;

    /**
     * Cancels party creation, while Escape is enabled.
     */
    virtual void escape() override;

    /**
     * Gives the character the name that the player confirmed, unless it's blank.
     *
     * @param result                    Whether the player confirmed the text or cancelled it.
     */
    virtual void textInputFinishedEvent(TextInputResult result) override;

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

    /**
     * Makes party creation end with the party at the end of the frame, unless it's cancelled in the same frame.
     */
    void accept() {
        _accepted = true;
    }
    [[nodiscard]] bool isAccepted() const {
        return _accepted;
    }

    /**
     * Makes party creation end without a party at the end of the frame.
     */
    void cancel() {
        _cancelled = true;
    }
    [[nodiscard]] bool isCancelled() const {
        return _cancelled;
    }

    /**
     * @param point                     Mouse position in the window.
     * @return                          Title and text of the popup that a right click there shows. The text is empty
     *                                  where it shows none.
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
    /**
     * The stats of the characters side by side. Left and right select another character with the sound of a click on it.
     */
    class StatList : public ListPanel {
     protected:
        virtual bool keyPressEvent(const PlatformKeyEvent *event) override;
    };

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
        std::array<ListItemButton, 7> stats;
    };

    bool _accepted = false;
    bool _cancelled = false;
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
    StatList _stats; // Seven of each character.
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
