#include <assert.h>
#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "compiler.h"
#include "gmld_defs.h"
#include "parser.h"
#include "container.h"
#include "emit.h"
#include "errors.h"
#include "format.h"
#include "instr.h"
#include "label.h"
#include "logger.h"
#include "opcodes.h"
#include "string_lit.h"
#include "sv.h"

static size_t operand_width(char sig) {
    switch (sig) {
        case 'r': return REG_SIZE;
        case 'i': return INT_SIZE;
        case 'f': return FLOAT_SIZE;
        case 'l': return INT_SIZE;
        case 'a': return INT_SIZE;
        default:  return 0;
    }
}

static size_t instruction_size(const InstrInfo *info) {
    size_t size = OPCODE_SIZE;
    for (const char *p = info->sig; *p; p++) {
        size += operand_width(*p);
    }
    return size;
}

static ParseError resolve_labels(Instr *ins, const LabelTable *labels,
                                 size_t addr, size_t text_len) {
    size_t next_addr = addr + instruction_size(ins->info);
    const char *sig = ins->info->sig;

    for (size_t i = 0; i < ins->count; i++) {
        Operand *op = &ins->items[i];
        if (op->kind != OPERAND_LABEL) continue;

        Label found;
        if (!label_lookup(labels, op->as.label, &found)) {
            return parse_error(PARSE_MISSING_LABEL, op->col);
        }

        switch (sig[i]) {
            case 'l':
                if (found.section != SECTION_TEXT) {
                    return parse_error(PARSE_LABEL_NOT_TEXT, op->col);
                }
                op->as.i = (int64_t)found.offset - (int64_t)next_addr;
                break;

            case 'a':
                op->as.i = found.section == SECTION_DATA
                         ? (int64_t)(text_len + found.offset)
                         : (int64_t)found.offset;
                break;

            default:
                return parse_error(PARSE_BAD_LABEL, op->col);
        }

        op->kind = OPERAND_INT;
    }

    return parse_error(PARSE_OK, 1);
}

static char *symbol_name(const Compiler *c, String_View name) {
    if (name.data[0] != '_') return strndup(name.data, name.count);

    // gmld resolves addresses again after merging and reindexing sections.
    size_t size = name.count + 32;
    char *result = malloc(size);
    if (result) snprintf(result, size, "%zu:%.*s", c->module, (int)name.count, name.data);
    return result;
}

static ParseError create_relocations(Compiler *c, Instr *ins, size_t addr) {
    const char *sig = ins->info->sig;
    Opcode opcode = ins->info->op;
    bool jump = opcode == OP_JMP || opcode == OP_JMP_IF || opcode == OP_JMP_IF_NOT;

    size_t offset = addr + OPCODE_SIZE;
    for (size_t i = 0; i < ins->count; i++) {
        Operand *op = &ins->items[i];
        if (op->kind == OPERAND_LABEL && jump) {
            Label found;
            if (!label_lookup(&c->labels, op->as.label, &found))
                return parse_error(PARSE_MISSING_LABEL, op->col);
            if (found.section != SECTION_TEXT)
                return parse_error(PARSE_LABEL_NOT_TEXT, op->col);
            if (found.offset >= c->text_len)
                return parse_error(PARSE_BAD_LABEL, op->col);

            size_t next_addr = addr + instruction_size(ins->info);
            op->as.i = (int64_t)found.offset - (int64_t)next_addr;
            op->kind = OPERAND_INT;
        } else if (op->kind == OPERAND_LABEL) {
            Label found;
            bool local = label_lookup(&c->labels, op->as.label, &found);
            if (local || label_lookup(c->exports, op->as.label, &found)) {
                if (opcode == OP_CALL && found.section != SECTION_TEXT)
                    return parse_error(PARSE_LABEL_NOT_TEXT, op->col);
                if (opcode == OP_CALL && (local ? found.offset >= c->text_len : found.offset == SIZE_MAX))
                    return parse_error(PARSE_BAD_LABEL, op->col);
                if (opcode == OP_LOAD_ADDR && found.section != SECTION_DATA)
                    return parse_error(PARSE_BAD_LABEL, op->col);
            }

            char *name = symbol_name(c, op->as.label);
            if (!name) return parse_error(PARSE_ERROR_EMIT, op->col);
            GmRelocation sym = {
                .reqs = GMLD_FUNCTION,
                .requested_symbol = name,
                .offset = offset,
            };
            if (!gmld_mark_relocation(c->reloctab, c->code, &sym)) {
                free(name);
                return parse_error(PARSE_ERROR_EMIT, op->col);
            }
            op->as.i = 0;
            op->kind = OPERAND_INT;
        }
        offset += operand_width(sig[i]);
    }

    return parse_error(PARSE_OK, 1);
}

static size_t align_to_8(size_t value) {
    return (value + 7) & ~(size_t)7;
}

static ParseError collect_string(Compiler *c, const LineHeader *header) {
    if (!header->has_label) {
        return parse_error(PARSE_STRING_WITHOUT_LABEL, header->string_col);
    }

    size_t len = string_lit_decode(header->string_arg, NULL);
    if (len == SIZE_MAX) {
        return parse_error(PARSE_BAD_STRING, header->string_col);
    }

    uint8_t *bytes = malloc(len + 1);
    if (!bytes) {
        LOG_ERROR("Malloc failed");
        exit(EXIT_FAILURE);
    }
    memset(bytes, 0, len + 1);
    if (string_lit_decode(header->string_arg, bytes) != len) {
        free(bytes);
        return parse_error(PARSE_BAD_STRING, header->string_col);
    }

    size_t offset = SIZE_MAX;
    for (size_t i = 0; i < c->consts.count; i++) {
        const ConstEntry *entry = &c->consts.items[i];
        if (entry->len == len && memcmp(c->data.items + entry->offset, bytes, len) == 0) {
            offset = entry->offset;
            break;
        }
    }

    if (offset == SIZE_MAX) {
        offset = align_to_8(c->data.count);
        while (c->data.count < offset) {
            da_append(&c->data, (uint8_t)0);
        }
        for (size_t i = 0; i < len + 1; i++) {
            da_append(&c->data, bytes[i]);
        }
        ConstEntry entry = { .offset = offset, .len = len };
        da_append(&c->consts, entry);
    }

    bool defined = label_define(&c->labels, header->label,
                                SECTION_DATA, offset);
    free(bytes);
    if (!defined) {
        return parse_error(PARSE_LABEL_REDEF, header->label_col);
    }

    return parse_error(PARSE_OK, 1);
}

static int collect_labels(Compiler *c, FILE *input_file) {
    int result = 0;
    char *line = NULL;
    size_t line_capacity = 0;
    size_t lineno = 0;
    size_t pc = 0;

    while (getline(&line, &line_capacity, input_file) != -1) {
        lineno++;

        LineHeader header = {0};
        ParseError err = parse_line_header(line, &header);

        if (err.status == PARSE_OK && header.has_string) {
            err = collect_string(c, &header);
        } else if (err.status == PARSE_OK && header.has_label) {
            if (!label_define(&c->labels, header.label, SECTION_TEXT, pc)) {
                err = parse_error(PARSE_LABEL_REDEF, header.label_col);
            }
        }

        if (err.status == PARSE_OK && header.has_instr) {
            pc += instruction_size(header.info);
        }

        if (err.status != PARSE_OK) {
            result = report_error(err, lineno, c->filename);
            break;
        }
    }

    if (result == 0 && ferror(input_file)) {
        LOG_ERROR("Couldn't read file `%s`: %s",
                  c->filename, strerror(errno));
        result = 1;
    }

    c->text_len = pc;
    free(line);
    return result;
}

static bool create_symtab(Compiler *c) {
    for (size_t i = 0; i < c->labels.count; i++) {
        const Label *label = &c->labels.items[i];
        bool is_code = label->section == SECTION_TEXT;
        GmSection *target = is_code ? c->code : c->rodata;
        char *name = symbol_name(c, sv_from_cstr(label->name));
        if (!name) return false;

        GmSymbol sym = {
            // GMLD_FUNCTION writes a packed address. GMLD_DATA_RELOC copies the bytes.
            .ssem = GMLD_FUNCTION,
            .stype = GMLD_GLOBAL,
            .name = name,
            .offset = label->offset,
        };

        if (!gmld_mark_symbol(c->symtab, target, &sym)) {
            free(name);
            return false;
        }
    }
    return true;
}

static int find_entry(const Compiler *c, size_t *entry) {
    if (!c->text_len && !(c->code && c->data.count)) {
        LOG_ERROR("Program is empty");
        return 1;
    }

    Label start;
    *entry = 0;
    if (label_lookup(&c->labels, sv_from_cstr("start"), &start)) {
        if (start.section != SECTION_TEXT) {
            LOG_ERROR("Entry label `start` is not in .text");
            return 1;
        }
        if (start.offset >= c->text_len) {
            LOG_ERROR("Entry label `start` is outside the code");
            return 1;
        }
        if (c->code) c->code->sflags |= GMLD_ENTRY;
        *entry = start.offset;
    }

    return 0;
}

static int write_file_v1(const Compiler *c, const ByteBuffer *code, size_t entry, FILE *out) {
    if (!gm_write_header(out, entry, code->count, c->data.count) ||
        fwrite(code->items, 1, code->count, out) != code->count ||
        (c->data.count && fwrite(c->data.items, 1, c->data.count, out) != c->data.count) ||
        fflush(out) != 0) {
        LOG_ERROR("Couldn't write .gm file");
        return 1;
    }
    return 0;
}

static bool ready_to_run(const GmFile *file) {
    bool entry = false;
    bool resolved = true;
    for (size_t i = 0; i < file->seccount; i++) {
        const GmSection *section = &file->sections[i];
        if (section->sflags & GMLD_ENTRY) entry = true;
        if (section->stype != GMLD_RELOCTAB || (section->sflags & GMLD_INTERNAL))
            continue;
        for (size_t j = 0; j < section->entries_count; j++) {
            fprintf(stderr, "Unresolved symbol: %s\n", section->data.relocations[j].requested_symbol);
            resolved = false;
        }
    }
    if (!entry) fprintf(stderr, "No entry point. Define the start label.\n");
    return entry && resolved;
}

static bool prepare_sections(Compiler *c) {
    c->code->data.raw = c->text.items;
    c->code->length = c->text.count;
    c->rodata->data.raw = c->data.items;
    c->rodata->length = c->data.count;

    GmFile *file = &c->gf;
    memcpy(file->header, GM_MAGIC, sizeof(GM_MAGIC));
    gm_put_u32(file->header + 4, GM_ABI_VERSION_OVERRIDE);
    gm_put_u64(file->header + 8, c->entry);

    for (size_t i = file->seccount; i > 0; i--) {
        const GmSection *section = &file->sections[i - 1];
        if (!section->length && !section->entries_count &&
            !gmld_strip_section(file, i - 1)) return false;
    }
    return gmld_resolve_from_self(file);
}

static int write_file_v2(GmFile *file, FILE *output_file) {
    if (!ready_to_run(file)) return 1;
    GmSection *records = gmld_find_section(file, GMLD_RELRECORDS_NAME);
    if (records && !records->entries_count &&
        !gmld_strip_section(file, records->infile_index)) return 1;

    size_t size = 0;
    uint8_t *buffer = gmld_collect_file(file, &size);
    if (!buffer) {
        LOG_ERROR("Couldn't serialize GM2 file");
        return 1;
    }

    int result = 0;
    if (!gmld_check_format(buffer, size)) {
        LOG_ERROR("Invalid GM2 file");
        result = 1;
    } else if (fwrite(buffer, 1, size, output_file) != size || fflush(output_file) != 0) {
        LOG_ERROR("Couldn't write GM2 file");
        result = 1;
    }

    free(buffer);
    return result;
}

static int emit_instructions(Compiler *c, FILE *input_file, ByteBuffer *out, bool gm2) {
    int result = 0;
    char *line = NULL;
    size_t line_capacity = 0;
    size_t lineno = 0;

    while (getline(&line, &line_capacity, input_file) != -1) {
        lineno++;

        ParsedLine parsed = {0};
        ParseError err = parse_line(line, &parsed);

        if (err.status == PARSE_OK && parsed.header.has_instr) {
            if (gm2) {
                err = create_relocations(c, &parsed.instr, out->count);
            } else {
                err = resolve_labels(&parsed.instr, &c->labels, out->count, c->text_len);
            }
            if (err.status == PARSE_OK && !emit_instr(out, &parsed.instr)) {
                err = parse_error(PARSE_ERROR_EMIT, parsed.instr.col);
            }
        }

        instr_free(&parsed.instr);

        if (err.status != PARSE_OK) {
            result = report_error(err, lineno, c->filename);
            break;
        }
    }

    if (result == 0 && ferror(input_file)) {
        LOG_ERROR("Couldn't read file `%s`: %s",
                  c->filename, strerror(errno));
        result = 1;
    }

    if (result == 0 && out->count != c->text_len) {
        LOG_ERROR("Expected %zu bytes of code, emitted %zu", c->text_len, out->count);
        result = 1;
    }

    free(line);
    return result;
}

static char*strcatconst(const char*s1, const char*s2)
{
    char*ret=strmkdyn(s1);
    ret=realloc(ret, strlen(s1)+strlen(s2)+2);
    strcat(ret, s2);
    return ret;
}

static bool add_section(GmFile *gf, const char *name, SectionType type, SectionFlags flags) {
    GmSection section = {
        .stype = type,
        .sflags = flags,
        .sname = strmkdyn(name)
    };
    if (!section.sname) return false;
    if (!gmld_add_section(gf, &section)) {
        free(section.sname);
        return false;
    }
    return true;
}

static bool init_sections(Compiler *c) {
    LOG_DEBUG("attempting to init sections");
    char *textname=strcatconst(".text", c->filename),
        *rodataname=strcatconst(".rodata", c->filename),
        *symtabname=strcatconst(".symtab", c->filename),
        *reloctabname=strcatconst(".reloctab", c->filename);
    if (!add_section(&c->gf, textname,        GMLD_TEXT, GMLD_READ | GMLD_EXECUTE) ||
        !add_section(&c->gf, rodataname,      GMLD_RODATA, GMLD_READ) ||
        !add_section(&c->gf, symtabname,      GMLD_SYMTAB, GMLD_READ) ||
        !add_section(&c->gf, reloctabname,    GMLD_RELOCTAB, GMLD_READ)) ///wergweroiugwheoriuhwerotiuwherotiwutrowieurthwoeirrearealname
    {
        LOG_ERROR("couldn't add one of the sections");
        return false;
    }

    c->code = gmld_find_section(&c->gf, textname);
    c->rodata = gmld_find_section(&c->gf, rodataname);
    c->symtab = gmld_find_section(&c->gf, symtabname);
    c->reloctab = gmld_find_section(&c->gf, reloctabname);
    free(textname); free(rodataname); free(symtabname); free(reloctabname);
    return c->code && c->rodata && c->symtab && c->reloctab;
}

static bool collect_exports(Compiler *c, LabelTable *exports) {
    for (size_t i = 0; i < c->labels.count; i++) {
        Label *label = &c->labels.items[i];
        if (label->name[0] == '_') continue;
        size_t offset = label->offset;
        if (label->section == SECTION_TEXT && offset >= c->text_len) offset = SIZE_MAX;
        if (!label_define(exports, sv_from_cstr(label->name), label->section, offset)) {
            LOG_ERROR("%s: Duplicate symbol `%s`", c->filename, label->name);
            return false;
        }
    }
    return true;
}

static int link_modules(Compiler *modules, size_t count, FILE *out) {
    // gmld keeps the first file's header, including the entry offset.
    size_t first = 0;
    for (size_t i = 0; i < count; i++) {
        if (label_lookup(&modules[i].labels, sv_from_cstr("start"), NULL)) first = i;
    }
    GmFile *program = &modules[first].gf;
    for (size_t i = 0; i < count; i++) {
        if (i == first) continue;
        GmFile merged = {0};
        if (!gmld_resolve_merge(program, &modules[i].gf, &merged)) {
            LOG_ERROR("Couldn't link %s", modules[i].filename);
            return 1;
        }
        gmld_dealloc_gmfile(program);
        *program = merged;
    }
    return write_file_v2(program, out);
}

int compiler_run(const SourceFile *sources, size_t count, FILE *out, bool gm2) {
    if (!count || (!gm2 && count != 1)) { LOG_ERROR("invalid arguments"); return 1;};
    Compiler *modules = calloc(count, sizeof(*modules)); //????
    if (!modules) { LOG_ERROR("couldn't allocate modules"); return 1;}
    LabelTable exports = {0};
    int result = 1;

    for (size_t i = 0; i < count; i++) {
        Compiler *c = &modules[i];
        c->filename = sources[i].filename;
        c->module = i;
        c->exports = &exports;
        if (collect_labels(c, sources[i].input)) goto done;
        LOG_DEBUG("got to initting sections");
        if (gm2 && (!collect_exports(c, &exports) || !init_sections(c) || !create_symtab(c)))
            goto done;
        if (find_entry(c, &c->entry)) goto done;
    }

    for (size_t i = 0; i < count; i++) {
        Compiler *c = &modules[i];
        if (c->text_len) {
            c->text.capacity = c->text_len;
            c->text.items = malloc(c->text_len);
            if (!c->text.items) goto done;
        }
        rewind(sources[i].input);
        if (emit_instructions(c, sources[i].input, &c->text, gm2)) goto done;
        if (gm2 && !prepare_sections(c)) goto done;
    }

    if (gm2) {result = link_modules(modules, count, out);
    LOG_DEBUG("linked gm2 modules with result %d", result);}
    else result = write_file_v1(modules, &modules->text, modules->entry, out);

done:
    for (size_t i = 0; i < count; i++) {
        Compiler *c = &modules[i];
        gmld_dealloc_gmfile(&c->gf);
        label_table_free(&c->labels);
        free(c->text.items);
        free(c->data.items);
        free(c->consts.items);
    }
    label_table_free(&exports);
    free(modules);
    LOG_DEBUG("done compiling with result %d", result);
    return result;
}
