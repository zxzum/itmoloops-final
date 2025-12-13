add_library(itmoloops_lib
        itmoloops.h
        itmoloops.cpp

        core/constants.h
        core/types.h

        dsl/parser.h
        dsl/parser.cpp

        audio/wav.h
        audio/wav.cpp

        music/notes.h
        music/pitch_table.h
        music/pitch_table.cpp

        synth/instrument.h
        synth/instrument.cpp
        synth/effects.h
        synth/effects.cpp
)

target_include_directories(itmoloops_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(itmoloops_lib PUBLIC cxx_std_20)