#include "music/pitch_table.h"

#include "music/notes.h"

namespace music {

    double NoteFreq(const std::string& pitch, const std::map<std::string, double>& table) {
        auto it = table.find(pitch);
        if (it == table.end()) return 440.0;
        return it->second;
    }

    double NoteFreq(const std::string& pitch) {
        return NoteFreq(pitch, NotesTable());
    }

}  // namespace music