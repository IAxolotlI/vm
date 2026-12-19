add_library(gasm_backend STATIC src/code_gen.cpp)
target_include_directories(gasm_backend PUBLIC include)
target_link_libraries(gasm_backend PUBLIC parser)
target_compile_features(gasm_backend PUBLIC cxx_std_23)
