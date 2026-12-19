#ifndef EMIT_H
#define EMIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "compiler.h"
#include "format.h"
#include "operand.h"
#include "instr.h"

static inline bool write_u8(ByteBuffer *out, uint8_t value) {
    if (out->count >= out->capacity) return false;
    out->items[out->count++] = value;
    return true;
}

static inline bool write_u64(ByteBuffer *out, uint64_t value) {
    if (out->count > out->capacity || out->capacity - out->count < sizeof(value))
        return false;

    gm_put_u64(out->items + out->count, value);
    out->count += sizeof(value);
    return true;
}

static inline bool emit_operand(ByteBuffer *out, char sig, const Operand *op) {
    switch (sig) {
        case 'r':
            if (op->kind != OPERAND_REG) return false;
            return write_u8(out, op->as.reg);

        case 'f': {
            if (op->kind != OPERAND_FLOAT) return false;
            uint64_t bits;
            memcpy(&bits, &op->as.f, sizeof(bits));
            return write_u64(out, bits);
        }

        case 'i':
        case 'l':
        case 'a':
            if (op->kind != OPERAND_INT) return false;
            return write_u64(out, (uint64_t)op->as.i);

        default:
            return false;
    }
}

static inline bool emit_instr(ByteBuffer *out, const Instr *ins) {
    if (!ins->info) return false;

    const char *sig = ins->info->sig;
    if (ins->count != strlen(sig)) return false;

    if (!write_u8(out, (uint8_t)ins->info->op)) return false;

    for (size_t i = 0; i < ins->count; i++) {
        if (!emit_operand(out, sig[i], &ins->items[i])) return false;
    }

    return true;
}

#endif // EMIT_H
