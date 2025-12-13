#include <map>
#include <string>

#include "gtest/gtest.h"
#include "music/pitch_table.h"

TEST(PitchTableTest, NoteFreqReturnsValueOrA4) {
std::map<std::string, double> t;
t["A4"] = 440.0;
t["C4"] = 261.63;

EXPECT_DOUBLE_EQ(music::NoteFreq("A4", t), 440.0);
EXPECT_NEAR(music::NoteFreq("C4", t), 261.63, 1e-2);
EXPECT_DOUBLE_EQ(music::NoteFreq("NOPE", t), 440.0);
}