#pragma once

#include <string>

#include "core/types.h"

namespace dsl {

    bool ParseScore(const std::string& path, ScoreData* score);
    double ComputePatternLen(const std::string& name, std::map<std::string, Pattern>* patterns);

}  // namespace dsl