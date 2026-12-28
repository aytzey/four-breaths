#pragma once
#include "Town.h"

/** The order of the hour in the new game (docs/WINTER.md), and what every part writes into the save. Owner: sehir. */
namespace nefes
{
/** What a verb answers when nothing is behind it yet. */
extern const char* const NotYet;
void hoursStart(Town& t);
void hoursStep(Town& t, double days);
Json hoursWrite(const Town& t);
void hoursRead(Town& t, const Json& j);            // lists of buildings and people are there already
}
