#ifndef ASSEMBLER_H
#define ASSEMBLER_H

#include <stddef.h>
#include <stdio.h>

typedef struct {
    const char *filename;
    FILE *input;
} SourceFile;

int emit_bytecode_from_program(const char *filename, FILE *input_file, FILE *output_file);
int emit_gm2_from_program(const SourceFile *sources, size_t count, FILE *output_file);

#endif // ASSEMBLER_H
