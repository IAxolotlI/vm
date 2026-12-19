find_package(Catch2 CONFIG REQUIRED)

include(CTest)
include(Catch)

add_subdirectory(lexer)
add_subdirectory(parser)

add_subdirectory(sema)

add_subdirectory(codegen)
