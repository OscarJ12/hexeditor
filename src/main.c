#include "../include/hexed.h"
#include <string.h>
#include <stdlib.h>

static void print_usage(const char *prog) {
    printf("Usage: %s [options] filename\n", prog);
    printf("  -r, --readonly     Open in read-only mode\n");
    printf("  -o, --offset N     Start at specific offset\n");
    printf("  -t, --template F   Apply template file\n");
    printf("  -s, --script F     Run script file\n");
}

int main(int argc, char *argv[]) {
    hexed_t hex = {0};
    bool readonly = false;
    size_t offset = 0;
    const char *template_file = NULL;
    const char *script_file = NULL;
    const char *filename = NULL;

    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "-r") || !strcmp(argv[i], "--readonly")) {
            readonly = true;
        } else if ((!strcmp(argv[i], "-o") || !strcmp(argv[i], "--offset")) && i+1 < argc) {
            offset = strtoull(argv[++i], NULL, 0);
        } else if ((!strcmp(argv[i], "-t") || !strcmp(argv[i], "--template")) && i+1 < argc) {
            template_file = argv[++i];
        } else if ((!strcmp(argv[i], "-s") || !strcmp(argv[i], "--script")) && i+1 < argc) {
            script_file = argv[++i];
        } else if (argv[i][0] != '-') {
            filename = argv[i];
        } else {
            print_usage(argv[0]);
            return 1;
        }
    }

    if (!filename) {
        print_usage(argv[0]);
        return 1;
    }

    if (hexed_open(&hex, filename, readonly) != 0) {
        fprintf(stderr, "Failed to open file: %s\n", filename);
        return 1;
    }
    hex.offset = offset;

    if (template_file) {
        hexed_apply_template(&hex, template_file);
    }
    if (script_file) {
        script_execute(script_file);
    }

    hexed_display(&hex);
    hexed_close(&hex);
    return 0;
}