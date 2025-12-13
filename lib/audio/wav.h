#pragma once

#include <string>
#include <vector>

namespace audio {

    bool LoadWavMono16(const std::string& path, int* sample_rate, std::vector<float>* mono);
    bool WriteWavMono16(const std::string& path, const std::vector<float>& mono, int sample_rate);

}  // namespace audio