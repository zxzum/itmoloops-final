#include "dsl/parser.h"

#include <fstream>
#include <set>
#include <string>
#include <vector>

namespace dsl {
    namespace {

        std::string CutComment(const std::string& s) {
            const std::size_t p = s.find('#');
            if (p == std::string::npos) return s;
            return s.substr(0, p);
        }

        bool IsBlank(const std::string& s) {
            return s.find_first_not_of(" \t\r\n") == std::string::npos;
        }

        std::vector<std::string> Tokenize(const std::string& s) {
            std::vector<std::string> out;
            std::string cur;
            for (char c : s) {
                const bool ws = (c == ' ' || c == '\t' || c == '\n' || c == '\r');
                if (ws) {
                    if (!cur.empty()) {
                        out.push_back(cur);
                        cur.clear();
                    }
                } else {
                    cur.push_back(c);
                }
            }
            if (!cur.empty()) out.push_back(cur);
            return out;
        }

        double ComputeLenDfs(const std::string& name,
                             std::map<std::string, Pattern>* patterns,
                             std::set<std::string>* visiting) {
            if (patterns == nullptr || visiting == nullptr) return 0.0;
            if (visiting->count(name) != 0) return 0.0;

            auto it = patterns->find(name);
            if (it == patterns->end()) return 0.0;

            visiting->insert(name);
            Pattern& p = it->second;

            double best = 0.0;
            for (const PatternAction& a : p.acts) {
                const double off = a.note.start_sec;
                double end = 0.0;
                if (a.is_call) {
                    end = off + ComputeLenDfs(a.call, patterns, visiting);
                } else {
                    end = off + a.note.dur_sec;
                }
                if (end > best) best = end;
            }

            p.len_sec = best;
            visiting->erase(name);
            return best;
        }

    }  // namespace

    double ComputePatternLen(const std::string& name,
                             std::map<std::string, Pattern>* patterns) {
        std::set<std::string> visiting;
        return ComputeLenDfs(name, patterns, &visiting);
    }

    bool ParseScore(const std::string& path, ScoreData* score) {
        if (score == nullptr) return false;

        std::ifstream f(path);
        if (!f) return false;

        std::string line;
        InstrumentCfg cur_inst;
        Pattern cur_pat;

        enum class Mode { kNone, kInst, kPat };
        Mode mode = Mode::kNone;

        while (std::getline(f, line)) {
            line = CutComment(line);
            if (IsBlank(line)) continue;

            const std::vector<std::string> t = Tokenize(line);
            if (t.empty()) continue;

            if (mode == Mode::kNone) {
                if (t[0] == "bpm" && t.size() >= 2) {
                    score->bpm = std::stod(t[1]);
                    continue;
                }
                if (t[0] == "instrument" && t.size() >= 3) {
                    mode = Mode::kInst;
                    cur_inst = InstrumentCfg();
                    cur_inst.name = t[1];
                    cur_inst.type = t[2];
                    continue;
                }
                if (t[0] == "pattern" && t.size() >= 3) {
                    mode = Mode::kPat;
                    cur_pat = Pattern();
                    cur_pat.name = t[1];
                    if (t.size() >= 4 && t[2] == "resolution") {
                        cur_pat.res = std::stoi(t[3]);
                    } else {
                        cur_pat.res = std::stoi(t[2]);
                    }
                    continue;
                }
                continue;
            }

            if (mode == Mode::kInst) {
                if (t[0] == "end") {
                    score->instruments[cur_inst.name] = cur_inst;
                    mode = Mode::kNone;
                    continue;
                }

                if (t[0] == "effect" && t.size() >= 2) {
                    EffectCfg e;
                    e.type = t[1];
                    for (std::size_t i = 2; i < t.size(); ++i) {
                        const std::size_t p = t[i].find('=');
                        if (p == std::string::npos) continue;
                        const std::string k = t[i].substr(0, p);
                        const std::string v = t[i].substr(p + 1);
                        if (k == "gain" || k == "delay" || k == "freq") e.a = std::stod(v);
                        if (k == "decay" || k == "depth") e.b = std::stod(v);
                    }
                    cur_inst.effects.push_back(e);
                    continue;
                }

                for (const std::string& kv : t) {
                    const std::size_t p = kv.find('=');
                    if (p == std::string::npos) continue;
                    const std::string k = kv.substr(0, p);
                    const std::string v = kv.substr(p + 1);

                    if (k == "sample") cur_inst.sample = v;
                    if (k == "root") cur_inst.root_note = v;
                    if (k == "attack") cur_inst.attack = std::stod(v);
                    if (k == "release") cur_inst.release = std::stod(v);
                    if (k == "duty") cur_inst.duty = std::stod(v);
                    if (k == "loop") {
                        const std::size_t c = v.find(',');
                        if (c != std::string::npos) {
                            cur_inst.loop_a = std::stoi(v.substr(0, c));
                            cur_inst.loop_b = std::stoi(v.substr(c + 1));
                        }
                    }
                }
                continue;
            }

            if (mode == Mode::kPat) {
                if (t[0] == "end") {
                    score->patterns[cur_pat.name] = cur_pat;
                    mode = Mode::kNone;
                    continue;
                }

                const double unit = (60.0 / score->bpm) / cur_pat.res;

                if (t.size() >= 2 && !t[1].empty() && t[1][0] == '@') {
                    PatternAction a;
                    a.is_call = true;
                    a.call = t[1].substr(1);
                    a.note.start_sec = std::stoi(t[0]) * unit;
                    cur_pat.acts.push_back(a);
                    continue;
                }

                if (t.size() >= 5) {
                    PatternAction a;
                    a.is_call = false;
                    a.note.start_sec = std::stoi(t[0]) * unit;
                    a.note.inst = t[1];
                    a.note.pitch = t[2];
                    a.note.dur_sec = std::stoi(t[3]) * unit;
                    a.note.vel = std::stoi(t[4]);
                    cur_pat.acts.push_back(a);
                    continue;
                }
            }
        }

        return true;
    }

}  // namespace dsl