#pragma once

#include <map>
#include <string>
#include <vector>

struct NoteEvent {
    double start_sec = 0.0;
    double dur_sec = 0.0;
    int vel = 0;
    std::string inst;
    std::string pitch;
};

struct EffectCfg {
    std::string type;
    double a = 1.0;
    double b = 0.0;
};

struct InstrumentCfg {
    std::string name;
    std::string type;
    std::string sample;
    std::string root_note = "C4";
    int loop_a = -1;
    int loop_b = -1;
    double attack = 0.0;
    double release = 0.0;
    double duty = 50.0;
    std::vector<EffectCfg> effects;
};

struct PatternAction {
    bool is_call = false;
    std::string call;
    NoteEvent note;
};

struct Pattern {
    std::string name;
    int res = 1;
    std::vector<PatternAction> acts;
    double len_sec = 0.0;
};

struct ScoreData {
    double bpm = 120.0;
    std::map<std::string, InstrumentCfg> instruments;
    std::map<std::string, Pattern> patterns;
};

struct WavData {
    int sr = 44100;
    std::vector<float> mono;
};