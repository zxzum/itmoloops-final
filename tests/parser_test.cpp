#include <cstdio>
#include <fstream>
#include <string>

#include "dsl/parser.h"
#include "gtest/gtest.h"

namespace {

    std::string WriteTempFile(const std::string& path, const std::string& text) {
        std::ofstream f(path);
        f << text;
        return path;
    }

    TEST(ParserTest, ParsesBpmInstrumentsPatternsAndCalls) {
    const std::string score = R"(
# comment
bpm 100

instrument inst sine
  attack=0.1
  release=0.2
  effect gain gain=0.5
end

pattern p2 resolution 8
  00 inst C5 2 50
end

pattern main resolution 8
  02 @p2
  00 inst A4 4 80
end
)";

    const std::string path = WriteTempFile("test_score_tmp.txt", score);

    ScoreData s;
    ASSERT_TRUE(dsl::ParseScore(path, &s));
    EXPECT_DOUBLE_EQ(s.bpm, 100.0);

    ASSERT_EQ(s.instruments.size(), 1u);
    ASSERT_TRUE(s.instruments.count("inst"));
    EXPECT_EQ(s.instruments["inst"].type, "sine");
    EXPECT_DOUBLE_EQ(s.instruments["inst"].attack, 0.1);
    EXPECT_DOUBLE_EQ(s.instruments["inst"].release, 0.2);

    ASSERT_EQ(s.instruments["inst"].effects.size(), 1u);
    EXPECT_EQ(s.instruments["inst"].effects[0].type, "gain");
    EXPECT_DOUBLE_EQ(s.instruments["inst"].effects[0].a, 0.5);

    ASSERT_TRUE(s.patterns.count("main"));
    ASSERT_TRUE(s.patterns.count("p2"));

    EXPECT_EQ(s.patterns["main"].res, 8);
    ASSERT_EQ(s.patterns["main"].acts.size(), 2u);

    EXPECT_TRUE(s.patterns["main"].acts[0].is_call);
    EXPECT_EQ(s.patterns["main"].acts[0].call, "p2");

    std::remove(path.c_str());
}

TEST(ParserTest, ComputesPatternLengthWithCalls) {
const std::string score = R"(
bpm 60

instrument inst sine
end

pattern p2 resolution 4
  00 inst C4 4 50
end

pattern main resolution 4
  00 @p2
  04 inst C4 4 50
end
)";

const std::string path = WriteTempFile("test_score_len_tmp.txt", score);

ScoreData s;
ASSERT_TRUE(dsl::ParseScore(path, &s));

const double len = dsl::ComputePatternLen("main", &s.patterns);
EXPECT_NEAR(len, 2.0, 1e-9);

std::remove(path.c_str());
}

}  // namespace