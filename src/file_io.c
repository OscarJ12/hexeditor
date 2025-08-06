#include "../include/hexed.h"
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

int hexed_open(hexed_t *hex, const char *filename, bool readonly) {
    strncpy(hex->filename, filename, HEXED_MAX_PATH-1);
    hex->filename[HEXED_MAX_PATH-1] = '\0';
    hex->readonly = readonly;
    
    // Open file
    hex->file = fopen(filename, readonly ? "rb" : "rb+");
    if (!hex->file) {
        return -1;
    }
    
    // Get file size
    fseek(hex->file, 0, SEEK_END);
    hex->filesize = ftell(hex->file);
    fseek(hex->file, 0, SEEK_SET);
    
    // Initialize display settings
    hex->display.bytes_per_row = HEXED_DEFAULT_BYTES_PER_ROW;
    hex->display.show_ascii = true;
    hex->display.show_address = true;
    hex->display.color_enabled = false;
    hex->display.visible_lines = 16;
    hex->display.start_offset = 0;
    
    // Initialize other fields
    hex->cursor_pos = 0;
    hex->modified = false;
    hex->undo_count = 0;
    hex->redo_count = 0;
    hex->search_result_count = 0;
    hex->current_search_result = -1;
    hex->has_selection = false;
    
    // Initialize memory management
    if (hexed_init_memory(hex) != 0) {
        printf("Warning: Failed to initialize optimized memory management, using standard I/O\n");
    }
    
    // Create backup for writable files
    if (!readonly) {
        hexed_backup_file(hex);
    }
    
    return 0;
}

void hexed_close(hexed_t *hex) {
    if (hex->file) {
        fclose(hex->file);
        hex->file = NULL;
    }
}