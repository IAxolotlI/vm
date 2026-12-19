add_library(gm STATIC
    gm.c
    gminit.c
    gm2.c
    heap.c
    memory.c
)
target_include_directories(gm PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gm PUBLIC common logger interface PRIVATE linker)
