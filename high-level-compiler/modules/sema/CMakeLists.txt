add_library(sema STATIC)

target_sources(sema
	PRIVATE
        src/semantic.cpp
        src/expressions.cpp
        src/errors.cpp
        src/symbol_table.cpp
	PUBLIC
		FILE_SET HEADERS
		BASE_DIRS include
		FILES
			include/sema/symbol_table.hpp
			include/sema/semantic.hpp
            include/sema/errors.hpp
)

target_link_libraries(sema
    PUBLIC
        parser
        core  
)

target_compile_features(sema PUBLIC cxx_std_23)
