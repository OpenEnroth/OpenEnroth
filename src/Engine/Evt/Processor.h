#pragma once

#include <string>

#include "Engine/Evt/EvtContext.h"

/**
 * @offset 0x4613C4
 */
void initDecorationEvents();

/**
 * @offset 0x46CC4B
 */
void checkDecorationEvents();

/**
 * @param context                       Event to run, and what it runs for.
 * @param startStep                     Step to start from.
 * @return                              Whether the event started a map transition. If it did, the map's leave
 *                                      events have already run.
 */
EvtTransition runEvent(EvtContext context, int startStep = 0);

/**
 * @param eventId                       Global event behind an NPC's scripted topic.
 * @return                              Whether the topic is listed in the NPC's dialogue.
 */
bool canShowTopic(int eventId);

/**
 * @param eventId                       Event of the current map.
 * @return                              Whether the event only shows a hint, see `EvtProgram::isHintOnly`.
 */
bool isHintOnlyEvent(int eventId);

std::string getEventHintString(int eventId);

void onMapLoad();
void onMapLeave();
void clearMapTimers();
void onTimer();
