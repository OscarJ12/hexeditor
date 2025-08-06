#include "../include/hexed.h"
#include <string.h>

int hexed_open(hexed_t *hex, const char *filename, bool readonly) {
    strncpy(hex->filename, filename, HEXED_MAX_PATH-1);
    hex->readonly = readonly;
    hex->file = fopen(filename, readonly ? "rb" : "rb+");
    if (!hex->file) return -1;
    fseek(hex->file, 0, SEEK_END);
    hex->filesize = ftell(hex->file);
    fseek(hex->file, 0, SEEK_SET);
    // TODO: Use memory mapping for large files
    // TODO: File locking, backup, undo stack
    return 0;
}

void hexed_close(hexed_t *hex) {
    if (hex->file) fclose(hex->file);
    hex->file = NULL;
}