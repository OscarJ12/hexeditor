#ifndef HEXED_H
#define HEXED_H

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef HAVE_NCURSES
#include <ncurses.h>
#endif
#ifdef HAVE_PCRE
#include <pcre.h>
#endif

#define HEXED_MAX_PATH 4096
#define HEXED_UNDO_DEPTH 64

// Editor state
typedef struct {
    FILE *file;
    char filename[HEXED_MAX_PATH];
    size_t filesize;
    size_t offset;
    bool readonly;
    // ... more fields as needed
} hexed_t;

// Function prototypes
int hexed_open(hexed_t *hex, const char *filename, bool readonly);
void hexed_close(hexed_t *hex);
void hexed_display(hexed_t *hex);
int hexed_edit(hexed_t *hex);
int hexed_search(hexed_t *hex, const char *pattern);
int hexed_analyze(hexed_t *hex);
int hexed_apply_template(hexed_t *hex, const char *template_file);
int script_execute(const char *script);

#endif // HEXED_H