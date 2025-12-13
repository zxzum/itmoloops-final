#pragma once

#include <map>
#include <string>

namespace music {

    double NoteFreq(const std::string& pitch, const std::map<std::string, double>& table);
    double NoteFreq(const std::string& pitch);

}  // namespace music