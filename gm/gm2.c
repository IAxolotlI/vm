#include <stddef.h>
#include "gm2.h"
#include "logger.h"
#include "memory.h"

#define OFFSET_MASK UINT64_C(0x0000FFFFFFFFFFFF)

void gm2_destroy(Gm2Program *program) {
    if (!program) return;
    gmld_dealloc_gmfile(&program->file);
    free(program);
}

static bool executable(const GmSection *section, uint64_t offset) {
    return section->stype == GMLD_TEXT && (section->sflags & GMLD_EXECUTE)
        && offset < section->length;
}

static void select_code(Vm *vm, uint16_t index, size_t offset) {
    const GmSection *section = &vm->gm2->file.sections[index];
    vm->gm2->current_section = index;
    vm->code = section->data.raw;
    vm->code_len = section->length;
    vm->ip = offset;
}

static bool check_sections(const GmFile *file, size_t *entry) {
    *entry = file->seccount;
    for (size_t i = 0; i < file->seccount; i++) {
        const GmSection *section = &file->sections[i];
        if (section->stype == GMLD_RELOCTAB && !(section->sflags & GMLD_INTERNAL)
                && section->entries_count) {
            LOG_ERROR("GM2 file has unresolved relocations");
            return false;
        }
        // The GC scans return addresses on the stack as potential object references.
        if (section->stype == GMLD_TEXT && nb_is_obj((uint64_t)i << 48)) {
            LOG_ERROR("Code section index conflicts with the GC object tag");
            return false;
        }
        if (section->sflags & GMLD_ENTRY) {
            if (*entry != file->seccount) {
                LOG_ERROR("Multiple GM2 entry sections");
                return false;
            }
            *entry = i;
        }
    }
    if (*entry == file->seccount) {
        LOG_ERROR("Missing GM2 entry section");
        return false;
    }
    return true;
}

// gmld_parse_full assumes that each table contains all its records and names.
static bool valid_tables(const uint8_t *bytes, size_t size, const gm_sectable_header *header) {
    const uint8_t *table = bytes + header->sectable_offset;
    for (size_t i = 0; i < header->seccounter; i++) {
        gm_sectable_entry section;
        memcpy(&section, table + i * sizeof(section), sizeof(section));
        if (section.offset > size || section.length > size - section.offset) return false;

        size_t stride, index_offset;
        if (section.stype == GMLD_SYMTAB) {
            stride = sizeof(gm_symtab_entry);
            index_offset = offsetof(gm_symtab_entry, ssecindex);
        } else if (section.stype == GMLD_RELOCTAB) {
            stride = sizeof(gm_reltab_entry);
            index_offset = offsetof(gm_reltab_entry, target_secid);
        } else continue;

        if (section.entries > section.length / stride) return false;
        const uint8_t *records = bytes + section.offset;
        const uint8_t *name = records + section.entries * stride;
        const uint8_t *end = records + section.length;
        for (size_t j = 0; j < section.entries; j++) {
            size_t index;
            memcpy(&index, records + j * stride + index_offset, sizeof(index));
            if (index >= header->seccounter) return false;
            const uint8_t *zero = memchr(name, 0, end - name);
            if (!zero) return false;
            name = zero + 1;
        }
        if (name != end) return false;
    }
    return true;
}

bool gm2_load(Vm *vm, const uint8_t *bytes, size_t size) {
    if (size < GM_HEADER_SIZE + sizeof(gm_sectable_header) || size > (UINT64_C(1) << 47))
        return false;

    gm_sectable_header header;
    memcpy(&header, bytes + GM_HEADER_SIZE, sizeof(header));
    if (!header.seccounter || header.seccounter > UINT16_MAX + 1u ||
        header.strtable_offset > size || header.strtable_size > size - header.strtable_offset ||
        !gmld_check_format(bytes, size) || !valid_tables(bytes, size, &header)) {
        LOG_ERROR("Invalid GM2 section table");
        return false;
    }

    Gm2Program *program = calloc(1, sizeof(*program));
    if (!program) return false;
    GmFile *file = &program->file;
    if (!gmld_parse_full(bytes, file)) {
        // Unparsed empty tables still point into the input buffer.
        for (size_t i = 0; i < file->seccount; i++) {
            GmSection *section = &file->sections[i];
            if ((section->stype == GMLD_SYMTAB || section->stype == GMLD_RELOCTAB)
                    && !section->entries_count) {
                gm_sectable_entry entry;
                memcpy(&entry, bytes + header.sectable_offset + i * sizeof(entry), sizeof(entry));
                if (section->data.raw == bytes + entry.offset) section->data.raw = NULL;
            }
        }
        gm2_destroy(program);
        return false;
    }

    size_t entry;
    uint64_t offset = gm_get_u64(file->header + 8);
    if (!check_sections(file, &entry) || !executable(&file->sections[entry], offset)) {
        LOG_ERROR("Invalid GM2 entry point");
        gm2_destroy(program);
        return false;
    }

    vm->gm2 = program;
    vm->data = bytes;
    vm->data_len = size;
    select_code(vm, (uint16_t)entry, (size_t)offset);
    return true;
}

bool gm2_transfer(Vm *vm, uint64_t address, bool call) {
    const GmFile *file = &vm->gm2->file;
    uint16_t index = address >> 48;
    uint64_t offset = address & OFFSET_MASK;
    if (index >= file->seccount || !executable(&file->sections[index], offset)) {
        vm->status = VM_FAULT_BAD_IP;
        return false;
    }
    if (call) {
        uint64_t ret = ((uint64_t)vm->gm2->current_section << 48) | vm->ip;
        if (!stack_push(vm, ret)) return false;
    }
    select_code(vm, index, (size_t)offset);
    return true;
}

static bool readable_data(const GmSection *section) {
    return section->stype == GMLD_RODATA && (section->sflags & GMLD_READ);
}

bool gm2_data_address(const Vm *vm, uint64_t address, int64_t *out) {
    const GmFile *file = &vm->gm2->file;
    uint16_t index = address >> 48;
    uint64_t offset = address & OFFSET_MASK;
    if (index >= file->seccount) return false;
    const GmSection *section = &file->sections[index];
    if (!readable_data(section) || offset >= section->length) return false;

    // A file offset fits in a boxed integer and survives changes of code section.
    *out = (int64_t)(section->data.raw - vm->data) + (int64_t)offset;
    return true;
}

bool gm2_data_limit(const Vm *vm, size_t offset, size_t *end) {
    const GmFile *file = &vm->gm2->file;
    for (size_t i = 0; i < file->seccount; i++) {
        const GmSection *section = &file->sections[i];
        if (!readable_data(section)) continue;
        size_t start = section->data.raw - vm->data;
        if (offset >= start && offset - start < section->length) {
            *end = start + section->length;
            return true;
        }
    }
    return false;
}
