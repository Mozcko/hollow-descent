#include "app/audio/Music.h"

#include <initializer_list>
#include <string_view>

namespace hd::music {
    namespace {

        struct Note {
            int step;
            std::string_view name; // "D3", "Bb2"…
            int length;
            float velocity = 1.0f;
        };

        // A pattern of `steps` steps from notes given by name, moved by `transpose` semitones
        // A melody: notes on a step grid (the engine's tracker synth plays them)
        mge::Pattern pattern(int steps, std::initializer_list<Note> notes, int transpose) {
            mge::Pattern p;
            p.steps = steps;
            for (const Note& n : notes)
                if (const auto midi = mge::noteFromName(n.name))
                    p.notes.push_back({n.step, *midi + float(transpose), n.velocity, n.length});
            return p;
        }

        // The same note on many steps (drums)
        // A drum-like part: the same note on the listed steps
        mge::Pattern hits(int steps, std::initializer_list<int> at, float note, int length, float velocity) {
            mge::Pattern p;
            p.steps = steps;
            for (const int s : at) p.notes.push_back({s, note, velocity, length});
            return p;
        }

        // Each stratum plays a little lower
        int transposeFor(int act) {
            constexpr int kShift[] = {0, -2, -4, -7}; // D minor, C minor, A# minor, G minor
            return kShift[act < 0 ? 0 : act > 3 ? 3 : act];
        }

    } // namespace

    // The music while exploring a stratum
    mge::Song explore(int act) {
        const int t = transposeFor(act);
        mge::Song song(66.0f, 4); // 16 steps a bar; every pattern is 4 bars (64 steps)

        mge::Instrument pad;
        pad.wave = mge::Waveform::Saw;
        pad.envelope = {1.6f, 0.5f, 0.8f, 2.2f};
        pad.filter = mge::FilterMode::LowPass;
        pad.cutoff = 700.0f;
        pad.gain = 0.07f;
        pad.vibratoDepth = 0.05f;
        pad.vibratoRate = 0.3f;
        pad.delaySend = 0.25f;

        mge::Instrument bass;
        bass.wave = mge::Waveform::Sine;
        bass.envelope = {0.05f, 0.6f, 0.5f, 1.2f};
        bass.gain = 0.2f;

        mge::Instrument bell;
        bell.wave = mge::Waveform::Triangle;
        bell.envelope = {0.002f, 1.4f, 0.0f, 1.2f};
        bell.gain = 0.1f;
        bell.delaySend = 0.55f;
        bell.pan = 0.2f;

        const int iPad = song.addInstrument(pad);
        const int iPad2 = song.addInstrument([&] {
            mge::Instrument p = pad;
            p.pan = -0.3f;
            p.gain = 0.05f;
            return p;
        }());
        const int iBass = song.addInstrument(bass);
        const int iBell = song.addInstrument(bell);

        // Dm | Bb | Gm | A: the A major chord's C# keeps it from resolving
        const int padRoot =
            song.addPattern(pattern(64, {{0, "D3", 15}, {16, "Bb2", 15}, {32, "G2", 15}, {48, "A2", 15}}, t));
        const int padTop = song.addPattern(
            pattern(64, {{0, "F3", 15}, {16, "D3", 15}, {32, "Bb2", 15}, {48, "C#3", 15}}, t));
        const int low = song.addPattern(pattern(64,
                                                {{0, "D2", 8},
                                                 {10, "D2", 4, 0.6f},
                                                 {16, "Bb1", 8},
                                                 {26, "Bb1", 4, 0.6f},
                                                 {32, "G1", 8},
                                                 {42, "G1", 4, 0.6f},
                                                 {48, "A1", 8},
                                                 {58, "A1", 4, 0.6f}},
                                                t));
        const int call = song.addPattern(pattern(64,
                                                 {{0, "A4", 4},
                                                  {6, "F4", 3, 0.7f},
                                                  {10, "E4", 4, 0.6f},
                                                  {16, "D4", 6},
                                                  {24, "F4", 4, 0.6f},
                                                  {32, "G4", 4},
                                                  {36, "Bb4", 4, 0.8f},
                                                  {40, "A4", 6, 0.7f},
                                                  {48, "C#5", 8},
                                                  {58, "A4", 4, 0.5f}},
                                                 t));
        const int answer = song.addPattern(pattern(
            64, {{8, "D5", 4, 0.6f}, {12, "C5", 4, 0.5f}, {16, "Bb4", 8, 0.6f}, {40, "E4", 8, 0.5f}}, t));

        song.addTrack(iPad, {padRoot, padRoot});
        song.addTrack(iPad2, {padTop, padTop});
        song.addTrack(iBass, {low, low});
        song.addTrack(iBell, {call, answer});
        return song;
    }

    // The music of a boss fight
    mge::Song boss(int act) {
        const int t = transposeFor(act);
        mge::Song song(126.0f, 4); // Patterns of 4 bars (64 steps)

        mge::Instrument bass;
        bass.wave = mge::Waveform::Saw;
        bass.envelope = {0.004f, 0.12f, 0.4f, 0.08f};
        bass.filter = mge::FilterMode::LowPass;
        bass.cutoff = 650.0f;
        bass.resonance = 0.35f;
        bass.gain = 0.16f;

        mge::Instrument kick;
        kick.wave = mge::Waveform::Sine;
        kick.envelope = {0.001f, 0.16f, 0.0f, 0.05f};
        kick.pitchSlide = -160.0f;
        kick.gain = 0.4f;

        mge::Instrument snare;
        snare.wave = mge::Waveform::Noise;
        snare.envelope = {0.001f, 0.14f, 0.0f, 0.05f};
        snare.filter = mge::FilterMode::LowPass;
        snare.cutoff = 3500.0f;
        snare.gain = 0.14f;

        mge::Instrument hat;
        hat.wave = mge::Waveform::Noise;
        hat.envelope = {0.001f, 0.03f, 0.0f, 0.02f};
        hat.gain = 0.045f;
        hat.pan = 0.25f;

        mge::Instrument lead;
        lead.wave = mge::Waveform::Square;
        lead.pulseWidth = 0.25f;
        lead.envelope = {0.01f, 0.2f, 0.55f, 0.2f};
        lead.filter = mge::FilterMode::LowPass;
        lead.cutoff = 2200.0f;
        lead.gain = 0.07f;
        lead.vibratoDepth = 0.15f;
        lead.vibratoRate = 5.5f;
        lead.delaySend = 0.3f;

        mge::Instrument choir;
        choir.wave = mge::Waveform::Saw;
        choir.envelope = {0.4f, 0.3f, 0.8f, 0.8f};
        choir.filter = mge::FilterMode::LowPass;
        choir.cutoff = 1100.0f;
        choir.gain = 0.05f;
        choir.vibratoDepth = 0.1f;
        choir.vibratoRate = 4.0f;

        const int iBass = song.addInstrument(bass);
        const int iKick = song.addInstrument(kick);
        const int iSnare = song.addInstrument(snare);
        const int iHat = song.addInstrument(hat);
        const int iLead = song.addInstrument(lead);
        const int iChoir = song.addInstrument(choir);

        // An eighth-note ostinato on D | Bb | C | A
        const int riff = song.addPattern(
            pattern(64, {{0, "D2", 2},   {2, "D2", 2},   {4, "D3", 2},   {6, "D2", 2},   {8, "F2", 2},
                         {10, "D2", 2},  {12, "C3", 2},  {14, "D2", 2},  {16, "Bb1", 2}, {18, "Bb1", 2},
                         {20, "Bb2", 2}, {22, "Bb1", 2}, {24, "D2", 2},  {26, "Bb1", 2}, {28, "A2", 2},
                         {30, "Bb1", 2}, {32, "C2", 2},  {34, "C2", 2},  {36, "C3", 2},  {38, "C2", 2},
                         {40, "Eb2", 2}, {42, "C2", 2},  {44, "Bb2", 2}, {46, "C2", 2},  {48, "A1", 2},
                         {50, "A1", 2},  {52, "A2", 2},  {54, "A1", 2},  {56, "C#2", 2}, {58, "A1", 2},
                         {60, "E2", 2},  {62, "A1", 2}},
                    t));
        const int kicks =
            song.addPattern(hits(64, {0, 8, 10, 16, 24, 26, 32, 40, 42, 48, 56, 58, 60}, 45.0f, 2, 1.0f));
        const int snares = song.addPattern(hits(64, {4, 12, 20, 28, 36, 44, 52, 60}, 60.0f, 1, 1.0f));
        const int hats = song.addPattern(
            hits(64, {2, 6, 10, 14, 18, 22, 26, 30, 34, 38, 42, 46, 50, 54, 58, 62}, 80.0f, 1, 1.0f));
        const int theme = song.addPattern(pattern(64,
                                                  {{0, "D4", 6},
                                                   {6, "F4", 2},
                                                   {8, "E4", 6},
                                                   {16, "D4", 4},
                                                   {20, "C4", 4},
                                                   {24, "Bb3", 8},
                                                   {32, "C4", 6},
                                                   {38, "Eb4", 2},
                                                   {40, "D4", 6},
                                                   {48, "C#4", 12, 0.9f}},
                                                  t));
        const int theme2 = song.addPattern(pattern(64,
                                                   {{0, "A4", 6},
                                                    {6, "Bb4", 2},
                                                    {8, "A4", 4},
                                                    {12, "F4", 4},
                                                    {16, "G4", 8},
                                                    {24, "F4", 8},
                                                    {32, "Eb4", 6},
                                                    {38, "F4", 2},
                                                    {40, "G4", 8},
                                                    {48, "A4", 8},
                                                    {56, "C#5", 8, 0.9f}},
                                                   t));
        const int rest = song.addPattern(mge::Pattern{64, {}});
        const int chords =
            song.addPattern(pattern(64, {{0, "A3", 15}, {16, "F3", 15}, {32, "G3", 15}, {48, "E3", 15}}, t));

        song.addTrack(iBass, {riff, riff, riff, riff});
        song.addTrack(iKick, {kicks, kicks, kicks, kicks});
        song.addTrack(iSnare, {rest, snares, snares, snares});
        song.addTrack(iHat, {hats, hats, hats, hats});
        song.addTrack(iLead, {rest, theme, theme2, theme});
        song.addTrack(iChoir, {chords, chords, chords, chords});
        return song;
    }

} // namespace hd::music
