#pragma once

#include <string>

namespace itmoloops {

    struct RenderConfig {
        std::string samples_dir;
    };

    int RenderToFile(const std::string& score_path,
                     const std::string& out_wav_path,
                     const RenderConfig& config);

}  // namespace itmoloops