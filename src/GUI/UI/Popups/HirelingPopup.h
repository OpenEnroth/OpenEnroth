#pragma once

#include <optional>

#include "GUI/Screen/PopupSource.h"

/**
 * @param slot                          0 or 1, counted from the hireling scroll position.
 * @return                              Subject with what the hireling or follower does for the party, or nothing for an
 *                                      empty slot.
 */
[[nodiscard]] std::optional<PopupSubject> hirelingSubject(int slot);
