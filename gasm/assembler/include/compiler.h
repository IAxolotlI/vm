#ifndef COMPILER_H
#define COMPILER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "assembler.h"
#include "label.h"
#include "gmld_toolset.h"

typedef struct {
    uint8_t *items;
    size_t   count;
    size_t   capacity;
} ByteBuffer;

typedef struct {
    size_t offset;
    size_t len;
} ConstEntry;

typedef struct {
    ConstEntry *items;
    size_t      count;
    size_t      capacity;
} ConstPool;

typedef struct {
    const char *filename;
    size_t      module;
    size_t      entry;
    ByteBuffer  text;
    LabelTable  labels;
    const LabelTable *exports;
    size_t      text_len;
    ByteBuffer  data;
    ConstPool   consts;
    GmFile gf;
    GmSection* symtab;
    GmSection* reloctab;
    GmSection* code;
    GmSection* rodata;
} Compiler;

int compiler_run(const SourceFile *sources, size_t count, FILE *out, bool gm2);

#endif // COMPILER_H
