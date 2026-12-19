add_library(linker STATIC
			gmld_toolset.c)
add_executable(gmld gmld.c)
add_executable(gm2dump gm2dump.c)
target_link_libraries(linker PUBLIC gm)
target_link_libraries(gmld PRIVATE linker)
target_link_libraries(gm2dump PRIVATE linker)
