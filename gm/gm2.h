#ifndef GM2_H
#define GM2_H

#include "gm.h"
#include "gmld_toolset.h"

typedef struct Gm2Program {
    GmFile file;
    uint16_t current_section;
} Gm2Program;

bool gm2_load(Vm *vm, const uint8_t *bytes, size_t size);
void gm2_destroy(Gm2Program *program);
bool gm2_transfer(Vm *vm, uint64_t address, bool call);
bool gm2_data_address(const Vm *vm, uint64_t address, int64_t *out);
bool gm2_data_limit(const Vm *vm, size_t offset, size_t *end);

#endif
