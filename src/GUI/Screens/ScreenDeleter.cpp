#include "ScreenDeleter.h"

#include "Screen.h"

void ScreenDeleter::operator()(Screen *screen) const {
    screen->close();
}
