#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "audio/wav.h"
#include "gtest/gtest.h"

namespace {

    std::string Read4(const std::string& path, int offset) {
        std::ifstream f(path, std::ios::binary);
        f.seekg(offset, std::ios::beg);
        char buf[4] = {0, 0, 0, 0};
        f.read(buf, 4);
        return std::string(buf, 4);
    }

    TEST(WavTest, WritesValidHeaderChunks) {
    const std::string path = "test_out_tmp.wav";
    std::vector<float> mono(441, 0.0f);

    ASSERT_TRUE(audio::WriteWavMono16(path, mono, 44100));

    EXPECT_EQ(Read4(path, 0), "RIFF");
    EXPECT_EQ(Read4(path, 8), "WAVE");
    EXPECT_EQ(Read4(path, 12), "fmt ");
    EXPECT_EQ(Read4(path, 36), "data");

    std::remove(path.c_str());
}

}  // namespace