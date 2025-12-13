#include "synth/instrument.h"

#include <cmath>
#include <cstddef>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "audio/wav.h"
#include "core/constants.h"
#include "music/pitch_table.h"
#include "synth/effects.h"

namespace synth {
    namespace {

        double EnvelopeGain(int i, int total, int attack, int release) {
            if (total <= 0) return 0.0;
            if (attack > 0 && i < attack) return static_cast<double>(i) / attack;
            if (release > 0 && i > total - release) return static_cast<double>(total - i) / release;
            return 1.0;
        }

        class BaseInstrument : public Instrument {
        public:
            explicit BaseInstrument(const InstrumentCfg& cfg) : cfg_(cfg) {
                for (const EffectCfg& e : cfg_.effects) {
                    std::unique_ptr<Effect> fx = MakeEffect(e, core::kSampleRate);
                    if (fx) effects_.push_back(std::move(fx));
                }
            }

        protected:
            double PitchFreq(const std::string& pitch) const {
                return music::NoteFreq(pitch);
            }

            void ApplyEffects(std::vector<float>* buf) {
                for (const auto& fx : effects_) fx->Apply(buf, core::kSampleRate);
            }

            InstrumentCfg cfg_;
            std::vector<std::unique_ptr<Effect>> effects_;
        };

        class SamplerInstrument : public BaseInstrument {
        public:
            explicit SamplerInstrument(const InstrumentCfg& cfg) : BaseInstrument(cfg) {
                if (!audio::LoadWavMono16(cfg_.sample, &wav_sr_, &wav_mono_)) {
                    std::cerr << "error: failed to load sample wav: " << cfg_.sample << "\n";
                }
            }

            std::vector<float> Render(const std::vector<NoteEvent>& notes, double total_sec) override {
                const int total_samples = static_cast<int>(total_sec * core::kSampleRate) + 1;
                std::vector<float> out(static_cast<std::size_t>(total_samples), 0.0f);
                if (wav_mono_.empty()) return out;

                const double root_f = PitchFreq(cfg_.root_note);

                for (const NoteEvent& n : notes) {
                    const double target_f = PitchFreq(n.pitch);
                    const double speed = target_f / root_f;
                    const double step = speed * (static_cast<double>(wav_sr_) / core::kSampleRate);

                    const int start = static_cast<int>(n.start_sec * core::kSampleRate);
                    const int len = static_cast<int>(n.dur_sec * core::kSampleRate);

                    const int atk = static_cast<int>(cfg_.attack * core::kSampleRate);
                    const int rel = static_cast<int>(cfg_.release * core::kSampleRate);

                    const int loop_a = cfg_.loop_a;
                    const int loop_b = cfg_.loop_b;
                    const bool loop_ok = (loop_a >= 0 && loop_b > loop_a);

                    for (int i = 0; i < len && start + i < static_cast<int>(out.size()); ++i) {
                        double pos = i * step;

                        if (loop_ok) {
                            if (pos >= loop_b) {
                                const double span = loop_b - loop_a;
                                if (span > 0.0) pos = loop_a + std::fmod(pos - loop_a, span);
                            }
                        } else {
                            if (pos >= static_cast<double>(wav_mono_.size())) break;
                        }

                        const int p0 = static_cast<int>(pos);
                        const double frac = pos - p0;

                        const float s0 = (p0 >= 0 && p0 < static_cast<int>(wav_mono_.size()))
                                         ? wav_mono_[static_cast<std::size_t>(p0)]
                                         : 0.0f;
                        const float s1 = (p0 + 1 >= 0 && p0 + 1 < static_cast<int>(wav_mono_.size()))
                                         ? wav_mono_[static_cast<std::size_t>(p0 + 1)]
                                         : s0;

                        const float smp = static_cast<float>(s0 * (1.0 - frac) + s1 * frac);
                        const double env = EnvelopeGain(i, len, atk, rel);
                        const float vel = static_cast<float>(n.vel / 100.0);

                        out[static_cast<std::size_t>(start + i)] += smp * vel * static_cast<float>(env);
                    }
                }

                ApplyEffects(&out);
                return out;
            }

        private:
            int wav_sr_ = core::kSampleRate;
            std::vector<float> wav_mono_;
        };

        class OscInstrument : public BaseInstrument {
        public:
            explicit OscInstrument(const InstrumentCfg& cfg) : BaseInstrument(cfg) {}

            std::vector<float> Render(const std::vector<NoteEvent>& notes, double total_sec) override {
                const int total_samples = static_cast<int>(total_sec * core::kSampleRate) + 1;
                std::vector<float> out(static_cast<std::size_t>(total_samples), 0.0f);

                const int atk = static_cast<int>(cfg_.attack * core::kSampleRate);
                const int rel = static_cast<int>(cfg_.release * core::kSampleRate);

                for (const NoteEvent& n : notes) {
                    const double f = PitchFreq(n.pitch);
                    const int start = static_cast<int>(n.start_sec * core::kSampleRate);
                    const int len = static_cast<int>(n.dur_sec * core::kSampleRate);
                    const float vel = static_cast<float>(n.vel / 100.0);

                    for (int i = 0; i < len && start + i < static_cast<int>(out.size()); ++i) {
                        const double t = static_cast<double>(i) / core::kSampleRate;
                        const double env = EnvelopeGain(i, len, atk, rel);
                        out[static_cast<std::size_t>(start + i)] +=
                                static_cast<float>(Wave(t, f) * env) * vel;
                    }
                }

                ApplyEffects(&out);
                return out;
            }

        protected:
            virtual double Wave(double t, double f) const = 0;
        };

        class SineInstrument : public OscInstrument {
        public:
            explicit SineInstrument(const InstrumentCfg& cfg) : OscInstrument(cfg) {}
        private:
            double Wave(double t, double f) const override {
                return std::sin(2.0 * core::kPi * f * t);
            }
        };

        class TriangleInstrument : public OscInstrument {
        public:
            explicit TriangleInstrument(const InstrumentCfg& cfg) : OscInstrument(cfg) {}
        private:
            double Wave(double t, double f) const override {
                const double x = std::fmod(t * f, 1.0);
                return x < 0.5 ? (4.0 * x - 1.0) : (-4.0 * x + 3.0);
            }
        };

        class SquareInstrument : public OscInstrument {
        public:
            explicit SquareInstrument(const InstrumentCfg& cfg) : OscInstrument(cfg) {}
        private:
            double Wave(double t, double f) const override {
                const double x = std::fmod(t * f, 1.0);
                const double d = cfg_.duty / 100.0;
                return x < d ? 1.0 : -1.0;
            }
        };

    }  // namespace

    std::unique_ptr<Instrument> MakeInstrument(const InstrumentCfg& cfg) {
        if (cfg.type == "sampler") return std::make_unique<SamplerInstrument>(cfg);
        if (cfg.type == "sine") return std::make_unique<SineInstrument>(cfg);
        if (cfg.type == "triangle") return std::make_unique<TriangleInstrument>(cfg);
        if (cfg.type == "square") return std::make_unique<SquareInstrument>(cfg);
        return nullptr;
    }

}  // namespace synth