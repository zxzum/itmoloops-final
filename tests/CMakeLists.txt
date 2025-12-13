include(FetchContent)

FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(itmoloops_tests
        parser_test.cpp
        pitch_table_test.cpp
        wav_test.cpp
)

target_link_libraries(itmoloops_tests
        PRIVATE
        itmoloops_lib
        GTest::gtest_main
)

target_compile_features(itmoloops_tests PRIVATE cxx_std_20)

include(GoogleTest)
gtest_discover_tests(itmoloops_tests)