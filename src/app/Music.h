#pragma once

#include <mge/synth/Music.h>

// The game's music, synthesized by the engine's mixer (no audio files): a slow, dark loop for exploring
// each act and a driving one for boss fights. All in minor keys, transposed per act.
namespace hd::music {

    // act 0..2: the same piece a step lower each act (D, C, A# minor)
    mge::Song explore(int act);
    mge::Song boss(int act);

} // namespace hd::music
