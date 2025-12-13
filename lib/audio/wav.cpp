#include "audio/wav.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace audio {
    namespace {

        uint32_t ReadU32Le(const unsigned char* p) {
            return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
                   (static_cast<uint32_t>(p[2]) << 16) |
                   (static_cast<uint32_t>(p[3]) << 24);
        }

        uint16_t ReadU16Le(const unsigned char* p) {
            return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
        }

    }  // namespace

    bool LoadWavMono16(const std::string& path, int* sample_rate, std::vector<float>* mono) {
        if (sample_rate == nullptr || mono == nullptr) return false;

        std::ifstream f(path, std::ios::binary);
        if (!f) return false;

        std::vector<unsigned char> data;
        f.seekg(0, std::ios::end);
        std::streamoff size = f.tellg();
        if (size <= 0) return false;
        data.resize(static_cast<std::size_t>(size));
        f.seekg(0, std::ios::beg);
        f.read(reinterpret_cast<char*>(data.data()), size);

        if (data.size() < 44) return false;
        if (std::string(reinterpret_cast<char*>(&data[0]), 4) != "RIFF") return false;
        if (std::string(reinterpret_cast<char*>(&data[8]), 4) != "WAVE") return false;

        std::size_t pos = 12;
        int channels = 1;
        int bits_per_sample = 16;
        int sr = 44100;
        std::size_t data_pos = 0;
        std::size_t data_size = 0;

        while (pos + 8 <= data.size()) {
            const std::string id(reinterpret_cast<char*>(&data[pos]), 4);
            const uint32_t sz = ReadU32Le(&data[pos + 4]);
            pos += 8;

            if (pos + sz > data.size()) break;

            if (id == "fmt ") {
                if (sz < 16) return false;
                channels = ReadU16Le(&data[pos + 2]);
                sr = static_cast<int>(ReadU32Le(&data[pos + 4]));
                bits_per_sample = ReadU16Le(&data[pos + 14]);
            } else if (id == "data") {
                data_pos = pos;
                data_size = sz;
            }
            pos += sz;
        }

        if (data_pos == 0) return false;
        if (bits_per_sample != 16) return false;
        if (channels <= 0) return false;

        const int16_t* pcm = reinterpret_cast<const int16_t*>(&data[data_pos]);
        const std::size_t total_i16 = data_size / 2;
        const std::size_t frames = total_i16 / static_cast<std::size_t>(channels);

        *sample_rate = sr;
        mono->clear();
        mono->reserve(frames);

        for (std::size_t i = 0; i < frames; ++i) {
            const int16_t v = pcm[i * static_cast<std::size_t>(channels)];
            mono->push_back(static_cast<float>(v) / 32768.0f);
        }
        return true;
    }

    bool WriteWavMono16(const std::string& path, const std::vector<float>& mono, int sample_rate) {
        std::ofstream f(path, std::ios::binary);
        if (!f) return false;

        const uint32_t data_size = static_cast<uint32_t>(mono.size() * 2);
        const uint32_t riff_size = 36 + data_size;

        f.write("RIFF", 4);
        f.write(reinterpret_cast<const char*>(&riff_size), 4);
        f.write("WAVE", 4);

        f.write("fmt ", 4);
        const uint32_t fmt_size = 16;
        f.write(reinterpret_cast<const char*>(&fmt_size), 4);
        const uint16_t audio_fmt = 1;
        f.write(reinterpret_cast<const char*>(&audio_fmt), 2);
        const uint16_t channels = 1;
        f.write(reinterpret_cast<const char*>(&channels), 2);

        const uint32_t sr = static_cast<uint32_t>(sample_rate);
        f.write(reinterpret_cast<const char*>(&sr), 4);

        const uint32_t byte_rate = sr * 2;
        f.write(reinterpret_cast<const char*>(&byte_rate), 4);

        const uint16_t block_align = 2;
        f.write(reinterpret_cast<const char*>(&block_align), 2);

        const uint16_t bits = 16;
        f.write(reinterpret_cast<const char*>(&bits), 2);

        f.write("data", 4);
        f.write(reinterpret_cast<const char*>(&data_size), 4);

        for (float v : mono) {
            const float c = std::clamp(v, -1.0f, 1.0f);
            const int16_t s = static_cast<int16_t>(std::lround(c * 32767.0f));
            f.write(reinterpret_cast<const char*>(&s), 2);
        }
        return true;
    }

}  // namespace audio