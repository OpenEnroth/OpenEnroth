#include "QuestBookScreen.h"

#include <string>
#include <utility>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"
#include "Engine/Tables/QuestTable.h"

QuestBookScreen::QuestBookScreen() :
    BookScreen(BOOK_QUESTS, assets->getIcon("sbquiknot")) {
    bFlashQuestBook = false;

    addPageTabs("QuestBook", assets->getIcon("tab-an-6b")->size());
    setTitle(std::string(localization->str(LSTR_CURRENT_QUESTS)), Recti(BOOK_PARCHMENT.x, 22, BOOK_PARCHMENT.w, 0));

    std::vector<std::string> quests;
    for (QuestBit i : pQuestTable.indices())
        if (pParty->_questBits[i] && !pQuestTable[i].empty())
            quests.push_back(pQuestTable[i]);
    setEntries(std::move(quests));
}
