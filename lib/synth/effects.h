#pragma once

#include <memory>
#include <vector>

#include "core/types.h"

namespace synth {

    class Effect {
    public:
        virtual ~Effect() = default;
        virtual void Apply(std::vector<float>* buf, int sample_rate) = 0;
    };

    std::unique_ptr<Effect> MakeEffect(const EffectCfg& cfg, int sample_rate);

}  // namespace synth