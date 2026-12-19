add_executable(parser_test)

target_sources(parser_test
	PRIVATE
        allocator_test.cpp
        parser_test.cpp
)

target_link_libraries(parser_test
    PRIVATE
        parser Catch2::Catch2WithMain
)

catch_discover_tests(parser_test ADD_TAGS_AS_LABELS)
