#include "NormalPathView.h"

#include <string_view>

bool NormalPathView::isAccessible() const {
    if (!_path.root().empty())
        return false;

#ifdef _WINDOWS
    for (std::string_view segment : split())
        if (!PathView(segment).root().empty())
            return false;
#endif

    return true;
}
