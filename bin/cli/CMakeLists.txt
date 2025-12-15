add_executable(itmoloops main.cpp)

target_link_libraries(itmoloops PRIVATE itmoloops_lib)
target_compile_features(itmoloops PRIVATE cxx_std_20)