add_executable(codegen_test array_test.cpp)
target_link_libraries(codegen_test PRIVATE gasm_backend sema Catch2::Catch2WithMain)

catch_discover_tests(codegen_test ADD_TAGS_AS_LABELS)
