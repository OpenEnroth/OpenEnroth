#include "MessageScrollTable.h"

#include <string>

#include "Library/Tsv/TsvReader.h"

#include "Utility/Memory/Blob.h"

IndexedArray<std::string, ITEM_FIRST_MESSAGE_SCROLL, ITEM_LAST_MESSAGE_SCROLL> pMessageScrolls;

void initializeMessageScrolls(const Blob &scrolls) {
    // scroll.txt table structure: item index | message text (localized) | scroll title (localized, not used) | (empty).
    for (TsvLine cells : TsvReader(scrolls).drop(1).skip(&TsvLine::isBlank))
        pMessageScrolls[static_cast<ItemId>(cells[0].as<int>())] = cells[1];
}
