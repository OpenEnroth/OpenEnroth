#pragma once

#include <functional>

/**
 * Resumes an event that is paused on a dialogue.
 */
using EvtContinuation = std::function<void()>;
