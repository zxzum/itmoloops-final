#include "synth/effects.h"

#include <cmath>
#include <cstddef>
#include <memory>
#include <vector>

#include "core/constants.h"

namespace synth {
    namespace {

        class GainEffect : public Effect {
        public:
            explicit GainEffect(double gain) : gain_(gain) {}
            void Apply(std::vector<float>* buf, int) override {
                if (buf == nullptr) return;
                for (float& x : *buf) x = static_cast<float>(x * gain_);
            }

        private:
            double gain_ = 1.0;
        };

        class EchoEffect : public Effect {
        public:
            EchoEffect(double delay_sec, double decay, int sample_rate)
                    : delay_samples_(static_cast<int>(delay_sec * sample_rate)), decay_(decay) {}

            void Apply(std::vector<float>* buf, int) override {
                if (buf == nullptr) return;
                if (delay_samples_ <= 0) return;
                std::vector<float>& b = *buf;
                for (std::size_t i = static_cast<std::size_t>(delay_samples_); i < b.size(); ++i) {
                    b[i] += static_cast<float>(decay_ * b[i - delay_samples_]);
                }
            }

        private:
            int delay_samples_ = 0;
            double decay_ = 0.0;
        };

        class TremoloEffect : public Effect {
        public:
            TremoloEffect(double freq, double depth) : freq_(freq), depth_(depth) {}

            void Apply(std::vector<float>* buf, int sample_rate) override {
                if (buf == nullptr) return;
                if (sample_rate <= 0) return;
                std::vector<float>& b = *buf;
                for (std::size_t i = 0; i < b.size(); ++i) {
                    const double t = static_cast<double>(i) / sample_rate;
                    const double m = 1.0 - depth_ + depth_ * std::sin(2.0 * core::kPi * freq_ * t);
                    b[i] = static_cast<float>(b[i] * m);
                }
            }

        private:
            double freq_ = 0.0;
            double depth_ = 0.0;
        };

    }  // namespace

    std::unique_ptr<Effect> MakeEffect(const EffectCfg& cfg, int sample_rate) {
        if (cfg.type == "gain") return std::make_unique<GainEffect>(cfg.a);
        if (cfg.type == "echo") return std::make_unique<EchoEffect>(cfg.a, cfg.b, sample_rate);
        if (cfg.type == "tremolo") return std::make_unique<TremoloEffect>(cfg.a, cfg.b);
        return nullptr;
    }

}  // namespace synth