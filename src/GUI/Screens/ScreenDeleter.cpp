#include "ScreenDeleter.h"

#include <cassert>

#include "Screen.h"

void ScreenDeleter::operator()(Screen *screen) const {
    screen->close();
}
