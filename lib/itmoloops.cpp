#include "itmoloops.h"

#include "filesystem"
#include <iostream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "audio/wav.h"
#include "core/constants.h"
#include "core/types.h"
#include "dsl/parser.h"
#include "synth/instrument.h"

namespace itmoloops {
    namespace {

        bool IsAbsPath(const std::string& p) {
            return !p.empty() && (p[0] == '/' || p[0] == '\\');
        }

        std::string DirName(std::string path) {
            for (char& c : path) {
                if (c == '\\') c = '/';
            }
            const std::size_t p = path.find_last_of('/');
            if (p == std::string::npos) return ".";
            if (p == 0) return "/";
            return path.substr(0, p);
        }

        std::string JoinPath(std::string a, std::string b) {
            if (a.empty()) return b;
            if (b.empty()) return a;
            for (char& c : a) {
                if (c == '\\') c = '/';
            }
            for (char& c : b) {
                if (c == '\\') c = '/';
            }
            if (!a.empty() && a.back() == '/') return a + b;
            return a + "/" + b;
        }

        std::string NormalizeRel(std::string p) {
            for (char& c : p) {
                if (c == '\\') c = '/';
            }
            if (p.rfind("./", 0) == 0) p = p.substr(2);
            return p;
        }

        bool StartsWith(const std::string& s, const std::string& pref) {
            return s.size() >= pref.size() && s.compare(0, pref.size(), pref) == 0;
        }

        void ResolveSamplerPaths(const std::string& score_path,
                                 const std::string& samples_dir,
                                 ScoreData* score) {
            if (score == nullptr) return;

            const std::string score_dir = DirName(score_path);

            std::string eff_samples_dir = samples_dir;
            if (eff_samples_dir.empty()) {
                namespace fs = std::filesystem;
                std::error_code ec;
                if (fs::exists("samples", ec) && fs::is_directory("samples", ec)) {
                    eff_samples_dir = "samples";
                }
            }

            for (auto& kv : score->instruments) {
                InstrumentCfg& inst = kv.second;
                if (inst.type != "sampler") continue;
                if (inst.sample.empty()) continue;
                if (IsAbsPath(inst.sample)) continue;

                std::string rel = NormalizeRel(inst.sample);

                if (StartsWith(rel, "samples/")) {
                    rel = rel.substr(std::string("samples/").size());
                }

                if (!eff_samples_dir.empty()) {
                    inst.sample = JoinPath(eff_samples_dir, rel);
                } else {
                    inst.sample = JoinPath(score_dir, rel);
                }
            }
        }

        std::map<std::string, std::vector<NoteEvent>> ExpandMainNotes(const ScoreData& score) {
            std::map<std::string, std::vector<NoteEvent>> per_inst;

            std::function<void(const std::string&, double)> expand =
                    [&](const std::string& pname, double off) {
                        auto it = score.patterns.find(pname);
                        if (it == score.patterns.end()) return;

                        const Pattern& p = it->second;
                        for (const PatternAction& a : p.acts) {
                            if (a.is_call) {
                                expand(a.call, off + a.note.start_sec);
                            } else {
                                NoteEvent n = a.note;
                                n.start_sec += off;
                                per_inst[n.inst].push_back(std::move(n));
                            }
                        }
                    };

            expand("main", 0.0);
            return per_inst;
        }

        void MixAdd(const std::vector<float>& src, std::vector<float>* dst) {
            if (dst == nullptr) return;
            const std::size_t n = std::min(src.size(), dst->size());
            for (std::size_t i = 0; i < n; ++i) {
                (*dst)[i] += src[i];
            }
        }

        void ClampInPlace(std::vector<float>* buf) {
            if (buf == nullptr) return;
            for (float& v : *buf) {
                if (v > 1.0f) v = 1.0f;
                if (v < -1.0f) v = -1.0f;
            }
        }

    }  // namespace

    int RenderToFile(const std::string& score_path,
                     const std::string& out_wav_path,
                     const RenderConfig& config) {
        ScoreData score;
        if (!dsl::ParseScore(score_path, &score)) {
            std::cerr << "cant open input\n";
            return 1;
        }

        ResolveSamplerPaths(score_path, config.samples_dir, &score);

        if (score.patterns.find("main") == score.patterns.end()) {
            std::cerr << "no main pattern\n";
            return 1;
        }

        const double total_len = dsl::ComputePatternLen("main", &score.patterns);
        auto per_inst = ExpandMainNotes(score);

        const int total_samples = static_cast<int>(total_len * core::kSampleRate) + 1;
        std::vector<float> mix(static_cast<std::size_t>(total_samples), 0.0f);

        for (const auto& kv : per_inst) {
            const std::string& inst_name = kv.first;
            auto it = score.instruments.find(inst_name);
            if (it == score.instruments.end()) continue;

            std::unique_ptr<synth::Instrument> inst =
                    synth::MakeInstrument(it->second);
            if (!inst) continue;

            std::vector<float> buf = inst->Render(kv.second, total_len);
            MixAdd(buf, &mix);
        }

        ClampInPlace(&mix);

        if (!audio::WriteWavMono16(out_wav_path, mix, core::kSampleRate)) {
            std::cerr << "cant write wav: " << out_wav_path << "\n";
            return 1;
        }

        return 0;
    }

}  // namespace itmoloops