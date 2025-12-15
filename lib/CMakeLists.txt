add_library(itmoloops_lib
        itmoloops.cpp
        music/notes.cpp
        music/pitch_table.cpp
        synth/instrument.cpp
        synth/effects.cpp
        audio/wav.cpp
        dsl/parser.cpp
)

target_include_directories(itmoloops_lib PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

if(UNIX AND NOT APPLE)
  target_link_libraries(itmoloops_lib PUBLIC m)
endif()

target_compile_features(itmoloops_lib PUBLIC cxx_std_20)