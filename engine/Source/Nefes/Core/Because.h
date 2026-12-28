#pragma once
#include "Town.h"

/** Why things are as they are. Whoever makes a state turn bad writes the cause down in the same moment; nobody guesses afterwards. */
namespace nefes
{
/**
 * Writes down a cause and answers its id, for Body::why, FireAt::why, Yard::why, Grave::why or the next cause:
 *
 *     f.why = because(t, { .key = "fire_out", .building = f.building, .because = why });
 *
 * `key` is an entry of data/causes.json, `because` one of the keys in its "from". Id, day and `ours` are filled in, the place too when a person, a building or a yard is named. The same trouble at the same place on the same day is one cause: it only grows.
 */
int because(Town& t, Cause c);
const Cause* causeAt(const Town& t, int id);
/** The sentence of one cause: `says` of its entry, or `then` when the sentence before was about the same person. */
std::string causeSays(const Town& t, const Cause& c, bool same = false);
/** The sentences behind a trouble, from the trouble itself back to where it began. */
std::vector<Part> chainOf(const Town& t, int cause);
/** Forgets the causes nothing points to any more, once a day. Whoever keeps the id of a cause in a new place has to name that place there. */
void causesKeep(Town& t);
Json causesWrite(const Town& t);
void causesRead(Town& t, const Json& j);
}
