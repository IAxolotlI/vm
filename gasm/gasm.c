#include "assembler.h"
#include "logger.h"
#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void usage(FILE *stream, const char *program) {
    fprintf(stream, "Usage: %s [--gm1 | --gm2] <input.gasm>... [-o output.gm]\n", program);
    fprintf(stream, "    --gm1           Assemble one input file (default)\n");
    fprintf(stream, "    --gm2           Assemble and link one or more input files\n");
    fprintf(stream, "    -o <output.gm>  Provide output path. Default: a.gm\n");
    fprintf(stream, "    -h              Print this help.\n");
}

static bool same_file(FILE *input, const char *output) {
    struct stat src, dst;
    return fstat(fileno(input), &src) == 0 && stat(output, &dst) == 0 &&
           src.st_dev == dst.st_dev && src.st_ino == dst.st_ino;
}

int main(int argc, char **argv) {
    //LOGGER_STATE_MODIFY(LOGGER_ENABLE_WARNINGS|LOGGER_ENABLE_ERRORS|LOGGER_ENABLE_DEBUG|LOGGER_ENABLE_INFO);
    if (argc == 1) {
        usage(stdout, argv[0]);
        return 0;
    }
    const char *output_file_path = "a.gm";
    bool gm1 = false, gm2 = false;
    SourceFile *sources = calloc(argc, sizeof(*sources));
    if (!sources) return 1;
    size_t count = 0;
    int result = 1;

    for (int i = 1; i < argc; i++) {
        const char *flag = argv[i];
        if (strcmp(flag, "-o") == 0) {
            if (++i == argc) {
                LOG_ERROR("Missing output path");
                goto done;
            }
            output_file_path = argv[i];
        } else if (strcmp(flag, "--gm1") == 0) {
            gm1 = true;
        } else if (strcmp(flag, "--gm2") == 0) {
            gm2 = true;
        } else if (strcmp(flag, "-h") == 0) {
            usage(stdout, argv[0]);
            result = 0;
            goto done;
        } else if (flag[0] == '-') {
            LOG_ERROR("Unknown option: %s", flag);
            goto done;
        } else {
            sources[count++].filename = flag;
        }
    }
    LOG_DEBUG("parsed options");

    if (!count || (gm1 && gm2) || (!gm2 && count != 1)) {
        usage(stderr, argv[0]);
        goto done;
    }
    for (size_t i = 0; i < count; i++) {
        sources[i].input = fopen(sources[i].filename, "r");
        if (!sources[i].input) {
            LOG_ERROR("Couldn't open file `%s`: %s", sources[i].filename, strerror(errno));
            goto done;
        }
        if (same_file(sources[i].input, output_file_path)) {
            LOG_ERROR("Output would overwrite input `%s`", sources[i].filename);
            goto done;
        }
    }
    FILE *output = fopen(output_file_path, "wb");
    if (!output) {
        LOG_ERROR("Couldn't open file `%s`: %s", output_file_path, strerror(errno));
        goto done;
    }
    LOG_DEBUG("attempting to emit");
    result = gm2 ? emit_gm2_from_program(sources, count, output)
                 : emit_bytecode_from_program(sources[0].filename, sources[0].input, output);
    LOG_DEBUG("emission done with result %d", result);
    if (fclose(output) != 0) result = 1;
    LOG_DEBUG("file closing attempted with result %d", result);

done:
    for (size_t i = 0; i < count; i++)
        if (sources[i].input) fclose(sources[i].input);
    free(sources);
    LOG_DEBUG("all done with return %d", result);
    return result;
}
