#pragma once
#include "Engine.h"

namespace collider
{
enum Style { Garage, Electro, Techno, Broken, Halftime, Dub, kStyles };
inline float styleTempo (int s) { static constexpr float t[] = { 140, 128, 128, 138, 140, 122 }; return t[s]; }
inline const char* styleName (int s) { static const char* n[] = { "Garage", "Electro", "Techno", "Broken", "Halftime", "Dub" }; return n[s]; }

/** Builds a world whose collisions make a groove, by searching: nudge a drum, keep the nudge if the pattern got better. */
Scene generate (int style, uint32_t seed, int bars = 2);

/** A sibling of an existing world: same drums, new angles and tweaked sounds. */
Scene vary (const Scene&, uint32_t seed);

/** New sounds for the same pattern: thumping kick, snares and hats, and percussion that isn't a tune. No bar moves. */
void dress (Scene&, uint32_t seed);

/** Default settings for a freshly placed drum. */
Object makeObject (int sound, float x, float y, float angle);

struct World { const char* name; int style; uint32_t seed; Controls controls; };
constexpr int kWorlds = 16;
const World& world (int index);
}
