#include "assembler.h"
#include "compiler.h"

int emit_bytecode_from_program(const char *filename,
                               FILE *input_file,
                               FILE *output_file) {
    SourceFile source = {filename, input_file};
    return compiler_run(&source, 1, output_file, false);
}

int emit_gm2_from_program(const SourceFile *sources, size_t count, FILE *output_file) {
    return compiler_run(sources, count, output_file, true);
}
