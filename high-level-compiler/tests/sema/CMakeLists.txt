add_executable(sema_test symbol_table_test.cpp semantic_test.cpp)
target_link_libraries(sema_test PRIVATE sema Catch2::Catch2WithMain)

catch_discover_tests(sema_test ADD_TAGS_AS_LABELS)
