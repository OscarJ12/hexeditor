#include "../include/hexed.h"
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>

void hexed_init(hexed_t *hex) {
    memset(hex, 0, sizeof(hexed_t));
    hex->display.bytes_per_row = HEXED_DEFAULT_BYTES_PER_ROW;
    hex->display.show_ascii = true;
    hex->display.show_address = true;
    hex->display.color_enabled = false;
    hex->display.visible_lines = 16;
    hex->cursor_pos = 0;
    hex->undo_count = 0;
    hex->redo_count = 0;
    hex->search_result_count = 0;
    hex->current_search_result = -1;
    hex->has_selection = false;
    hex->selection_mode = false;
    hex->mem_mode = HEXED_MEM_BUFFER;
    hex->buffer = NULL;
    hex->buffer_size = 0;
    hex->clipboard = NULL;
    hex->clipboard_size = 0;
}

void hexed_cleanup(hexed_t *hex) {
    if (hex->file) {
        fclose(hex->file);
        hex->file = NULL;
    }
    hexed_cleanup_memory(hex);
    if (hex->clipboard) {
        free(hex->clipboard);
        hex->clipboard = NULL;
        hex->clipboard_size = 0;
    }
}

unsigned char hexed_read_byte(hexed_t *hex, size_t offset) {
    if (!hex->file || offset >= hex->filesize) {
        return 0;
    }
    
    unsigned char value;
    fseek(hex->file, offset, SEEK_SET);
    if (fread(&value, 1, 1, hex->file) != 1) {
        return 0;
    }
    return value;
}

int hexed_write_byte_safe(hexed_t *hex, size_t offset, unsigned char value) {
    if (!hex->file || hex->readonly || offset >= hex->filesize) {
        return -1;
    }
    
    // Read current value for undo
    unsigned char old_value = hexed_read_byte(hex, offset);
    
    // Write new value
    fseek(hex->file, offset, SEEK_SET);
    if (fwrite(&value, 1, 1, hex->file) != 1) {
        return -1;
    }
    
    // Add to undo stack if value changed
    if (old_value != value) {
        hexed_add_undo_entry(hex, offset, old_value, value);
        hex->modified = true;
    }
    
    return 0;
}

void hexed_backup_file(hexed_t *hex) {
    if (!hex->file || hex->readonly) return;
    
    char backup_name[HEXED_MAX_PATH + 8];
    snprintf(backup_name, sizeof(backup_name), "%s.backup", hex->filename);
    
    FILE *backup = fopen(backup_name, "wb");
    if (!backup) return;
    
    // Copy file contents
    fseek(hex->file, 0, SEEK_SET);
    unsigned char buffer[4096];
    size_t bytes_read;
    while ((bytes_read = fread(buffer, 1, sizeof(buffer), hex->file)) > 0) {
        fwrite(buffer, 1, bytes_read, backup);
    }
    
    fclose(backup);
}

void hexed_restore_file(hexed_t *hex) {
    char backup_name[HEXED_MAX_PATH + 8];
    snprintf(backup_name, sizeof(backup_name), "%s.backup", hex->filename);
    
    if (access(backup_name, F_OK) != 0) return;
    
    // Close current file
    if (hex->file) {
        fclose(hex->file);
        hex->file = NULL;
    }
    
    // Restore from backup
    hex->file = fopen(hex->filename, "wb");
    if (!hex->file) return;
    
    FILE *backup = fopen(backup_name, "rb");
    if (!backup) {
        fclose(hex->file);
        hex->file = NULL;
        return;
    }
    
    // Copy backup contents
    unsigned char buffer[4096];
    size_t bytes_read;
    while ((bytes_read = fread(buffer, 1, sizeof(buffer), backup)) > 0) {
        fwrite(buffer, 1, bytes_read, hex->file);
    }
    
    fclose(backup);
    fclose(hex->file);
    
    // Reopen in read/write mode
    hex->file = fopen(hex->filename, "rb+");
    if (hex->file) {
        fseek(hex->file, 0, SEEK_END);
        hex->filesize = ftell(hex->file);
        fseek(hex->file, 0, SEEK_SET);
    }
}

// Bookmark functions
void hexed_add_bookmark(hexed_t *hex, size_t offset, size_t length, const char *description) {
    if (hex->bookmark_count >= HEXED_MAX_BOOKMARKS) {
        printf("Bookmark limit reached\n");
        return;
    }
    
    hexed_bookmark_t *bookmark = &hex->bookmarks[hex->bookmark_count];
    bookmark->offset = offset;
    bookmark->length = length;
    strncpy(bookmark->description, description, 255);
    bookmark->description[255] = '\0';
    strcpy(bookmark->color, "\033[32m"); // Green color
    
    hex->bookmark_count++;
    printf("Added bookmark at offset 0x%08zx: %s\n", offset, description);
}

void hexed_remove_bookmark(hexed_t *hex, int index) {
    if (index < 0 || index >= hex->bookmark_count) {
        printf("Invalid bookmark index\n");
        return;
    }
    
    // Shift remaining bookmarks down
    for (int i = index; i < hex->bookmark_count - 1; i++) {
        hex->bookmarks[i] = hex->bookmarks[i + 1];
    }
    
    hex->bookmark_count--;
    printf("Removed bookmark %d\n", index);
}

void hexed_list_bookmarks(hexed_t *hex) {
    printf("\n=== Bookmarks ===\n");
    if (hex->bookmark_count == 0) {
        printf("No bookmarks\n");
    } else {
        for (int i = 0; i < hex->bookmark_count; i++) {
            hexed_bookmark_t *bookmark = &hex->bookmarks[i];
            printf("%2d: 0x%08zx (%zu bytes) - %s\n", 
                   i, bookmark->offset, bookmark->length, bookmark->description);
        }
    }
    printf("================\n");
}

bool hexed_is_bookmarked(hexed_t *hex, size_t offset) {
    for (int i = 0; i < hex->bookmark_count; i++) {
        hexed_bookmark_t *bookmark = &hex->bookmarks[i];
        if (offset >= bookmark->offset && offset < bookmark->offset + bookmark->length) {
            return true;
        }
    }
    return false;
}

// Memory management functions
int hexed_init_memory(hexed_t *hex) {
    if (hex->filesize <= HEXED_MMAP_THRESHOLD) {
        // Small files: load into memory buffer
        hex->mem_mode = HEXED_MEM_BUFFER;
        hex->buffer = malloc(hex->filesize);
        if (!hex->buffer) return -1;
        
        fseek(hex->file, 0, SEEK_SET);
        if (fread(hex->buffer, 1, hex->filesize, hex->file) != hex->filesize) {
            free(hex->buffer);
            hex->buffer = NULL;
            return -1;
        }
        hex->buffer_size = hex->filesize;
        
    } else if (hex->filesize <= HEXED_MAX_BUFFER_SIZE) {
        // Medium files: use memory mapping
        hex->mem_mode = HEXED_MEM_MMAP;
        
        hex->mmap.fd = fileno(hex->file);
        hex->mmap.size = hex->filesize;
        hex->mmap.writable = !hex->readonly;
        
        int prot = PROT_READ;
        if (!hex->readonly) prot |= PROT_WRITE;
        
        hex->mmap.data = mmap(NULL, hex->filesize, prot, MAP_SHARED, hex->mmap.fd, 0);
        if (hex->mmap.data == MAP_FAILED) {
            hex->mmap.data = NULL;
            return -1;
        }
        
    } else {
        // Very large files: streaming mode
        hex->mem_mode = HEXED_MEM_STREAM;
        // Keep using FILE* for streaming
    }
    
    return 0;
}

void hexed_cleanup_memory(hexed_t *hex) {
    switch (hex->mem_mode) {
        case HEXED_MEM_BUFFER:
            if (hex->buffer) {
                free(hex->buffer);
                hex->buffer = NULL;
                hex->buffer_size = 0;
            }
            break;
            
        case HEXED_MEM_MMAP:
            if (hex->mmap.data) {
                munmap(hex->mmap.data, hex->mmap.size);
                hex->mmap.data = NULL;
            }
            break;
            
        case HEXED_MEM_STREAM:
            // Nothing to clean up for streaming mode
            break;
    }
}

unsigned char *hexed_get_data_ptr(hexed_t *hex, size_t offset, size_t length) {
    if (offset >= hex->filesize) return NULL;
    
    switch (hex->mem_mode) {
        case HEXED_MEM_BUFFER:
            if (offset + length <= hex->buffer_size) {
                return hex->buffer + offset;
            }
            break;
            
        case HEXED_MEM_MMAP:
            if (offset + length <= hex->mmap.size) {
                return (unsigned char*)hex->mmap.data + offset;
            }
            break;
            
        case HEXED_MEM_STREAM:
            // For streaming, we'll need to read into a temporary buffer
            // This is a simplified implementation
            break;
    }
    
    return NULL;
}

// Selection and clipboard functions
void hexed_start_selection(hexed_t *hex) {
    hex->selection_mode = true;
    hex->selection_start = hex->cursor_pos;
    hex->selection_end = hex->cursor_pos;
    hex->has_selection = false;
}

void hexed_end_selection(hexed_t *hex) {
    if (hex->selection_mode) {
        hex->selection_end = hex->cursor_pos;
        hex->has_selection = (hex->selection_start != hex->selection_end);
        hex->selection_mode = false;
    }
}

void hexed_copy_selection(hexed_t *hex) {
    if (!hex->has_selection) return;
    
    size_t start = (hex->selection_start < hex->selection_end) ? hex->selection_start : hex->selection_end;
    size_t end = (hex->selection_start > hex->selection_end) ? hex->selection_start : hex->selection_end;
    size_t length = end - start;
    
    if (hex->clipboard) {
        free(hex->clipboard);
    }
    
    hex->clipboard = malloc(length);
    if (!hex->clipboard) return;
    
    hex->clipboard_size = length;
    
    // Copy data based on memory mode
    unsigned char *data_ptr = hexed_get_data_ptr(hex, start, length);
    if (data_ptr) {
        memcpy(hex->clipboard, data_ptr, length);
    } else {
        // Fallback: read from file
        fseek(hex->file, start, SEEK_SET);
        fread(hex->clipboard, 1, length, hex->file);
    }
    
    printf("Copied %zu bytes to clipboard\n", length);
}

void hexed_paste_clipboard(hexed_t *hex) {
    if (!hex->clipboard || hex->clipboard_size == 0) {
        printf("Clipboard is empty\n");
        return;
    }
    
    if (hex->readonly) {
        printf("Cannot paste in read-only mode\n");
        return;
    }
    
    // Insert clipboard data at cursor position
    hexed_insert_bytes(hex, hex->cursor_pos, hex->clipboard, hex->clipboard_size);
    printf("Pasted %zu bytes from clipboard\n", hex->clipboard_size);
}

void hexed_delete_selection(hexed_t *hex) {
    if (!hex->has_selection) return;
    
    size_t start = (hex->selection_start < hex->selection_end) ? hex->selection_start : hex->selection_end;
    size_t end = (hex->selection_start > hex->selection_end) ? hex->selection_start : hex->selection_end;
    size_t length = end - start;
    
    hexed_delete_bytes(hex, start, length);
    hex->has_selection = false;
    hex->cursor_pos = start;
    printf("Deleted %zu bytes\n", length);
}