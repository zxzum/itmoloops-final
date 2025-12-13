#pragma once

#include <memory>
#include <vector>

#include "core/types.h"

namespace synth {

    class Instrument {
    public:
        virtual ~Instrument() = default;
        virtual std::vector<float> Render(const std::vector<NoteEvent>& notes, double total_sec) = 0;
    };

    std::unique_ptr<Instrument> MakeInstrument(const InstrumentCfg& cfg);

}  // namespace synth