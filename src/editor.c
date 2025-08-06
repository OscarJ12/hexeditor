#include "../include/hexed.h"
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

// Navigation functions
void hexed_goto_offset(hexed_t *hex, size_t offset) {
    if (offset < hex->filesize) {
        hex->offset = offset;
        hex->cursor_pos = offset;
    }
}

void hexed_next_offset(hexed_t *hex) {
    if (hex->cursor_pos < hex->filesize - 1) {
        hex->cursor_pos++;
        // Adjust view if cursor goes beyond current page
        if (hex->cursor_pos >= hex->offset + hex->display.visible_lines * hex->display.bytes_per_row) {
            hex->offset += hex->display.bytes_per_row;
        }
    }
}

void hexed_prev_offset(hexed_t *hex) {
    if (hex->cursor_pos > 0) {
        hex->cursor_pos--;
        // Adjust view if cursor goes before current page
        if (hex->cursor_pos < hex->offset) {
            if (hex->offset >= hex->display.bytes_per_row) {
                hex->offset -= hex->display.bytes_per_row;
            } else {
                hex->offset = 0;
            }
        }
    }
}

void hexed_page_up(hexed_t *hex) {
    if (hex->offset >= hex->display.visible_lines * hex->display.bytes_per_row) {
        hex->offset -= hex->display.visible_lines * hex->display.bytes_per_row;
    } else {
        hex->offset = 0;
    }
    if (hex->cursor_pos < hex->offset) {
        hex->cursor_pos = hex->offset;
    }
}

void hexed_page_down(hexed_t *hex) {
    size_t max_offset = hex->filesize - (hex->display.visible_lines * hex->display.bytes_per_row);
    if (hex->offset < max_offset) {
        hex->offset += hex->display.visible_lines * hex->display.bytes_per_row;
    } else {
        hex->offset = max_offset;
    }
    if (hex->cursor_pos >= hex->offset + hex->display.visible_lines * hex->display.bytes_per_row) {
        hex->cursor_pos = hex->offset;
    }
}

// Editing functions
int hexed_write_byte(hexed_t *hex, size_t offset, unsigned char value) {
    return hexed_write_byte_safe(hex, offset, value);
}

int hexed_insert_bytes(hexed_t *hex, size_t offset, const unsigned char *data, size_t length) {
    if (!hex->file || hex->readonly || offset > hex->filesize) {
        return -1;
    }
    
    // Read the part after insertion point for undo
    size_t remaining_size = hex->filesize - offset;
    unsigned char *remaining_data = NULL;
    if (remaining_size > 0) {
        remaining_data = malloc(remaining_size);
        if (!remaining_data) return -1;
        
        fseek(hex->file, offset, SEEK_SET);
        if (fread(remaining_data, 1, remaining_size, hex->file) != remaining_size) {
            free(remaining_data);
            return -1;
        }
    }
    
    // Write new data
    fseek(hex->file, offset, SEEK_SET);
    if (fwrite(data, 1, length, hex->file) != length) {
        free(remaining_data);
        return -1;
    }
    
    // Write remaining data back
    if (remaining_data) {
        if (fwrite(remaining_data, 1, remaining_size, hex->file) != remaining_size) {
            free(remaining_data);
            return -1;
        }
        free(remaining_data);
    }
    
    // Update file size
    hex->filesize += length;
    hex->modified = true;
    
    // Add to undo stack
    hexed_add_multi_undo_entry(hex, HEXED_OP_INSERT, offset, length, NULL, data, "Insert bytes");
    
    return 0;
}

int hexed_delete_bytes(hexed_t *hex, size_t offset, size_t length) {
    if (!hex->file || hex->readonly || offset >= hex->filesize) {
        return -1;
    }
    
    if (offset + length > hex->filesize) {
        length = hex->filesize - offset;
    }
    
    if (length == 0) return 0;
    
    // Read the data to be deleted for undo
    unsigned char *deleted_data = malloc(length);
    if (!deleted_data) return -1;
    
    fseek(hex->file, offset, SEEK_SET);
    if (fread(deleted_data, 1, length, hex->file) != length) {
        free(deleted_data);
        return -1;
    }
    
    // Read the part after deletion
    size_t remaining_offset = offset + length;
    size_t remaining_size = hex->filesize - remaining_offset;
    unsigned char *remaining_data = NULL;
    if (remaining_size > 0) {
        remaining_data = malloc(remaining_size);
        if (!remaining_data) {
            free(deleted_data);
            return -1;
        }
        
        fseek(hex->file, remaining_offset, SEEK_SET);
        if (fread(remaining_data, 1, remaining_size, hex->file) != remaining_size) {
            free(remaining_data);
            free(deleted_data);
            return -1;
        }
    }
    
    // Truncate file at deletion point
    fseek(hex->file, offset, SEEK_SET);
    if (ftruncate(fileno(hex->file), offset) != 0) {
        free(remaining_data);
        free(deleted_data);
        return -1;
    }
    
    // Write remaining data back
    if (remaining_data) {
        if (fwrite(remaining_data, 1, remaining_size, hex->file) != remaining_size) {
            free(remaining_data);
            free(deleted_data);
            return -1;
        }
        free(remaining_data);
    }
    
    // Update file size
    hex->filesize -= length;
    hex->modified = true;
    
    // Add to undo stack
    hexed_add_multi_undo_entry(hex, HEXED_OP_DELETE, offset, length, deleted_data, NULL, "Delete bytes");
    free(deleted_data);
    
    return 0;
}

int hexed_fill_range(hexed_t *hex, size_t start, size_t end, unsigned char value) {
    if (!hex->file || hex->readonly || start >= hex->filesize) {
        return -1;
    }
    
    if (end > hex->filesize) {
        end = hex->filesize;
    }
    
    if (start >= end) return 0;
    
    size_t length = end - start;
    
    // Read old data for undo
    unsigned char *old_data = malloc(length);
    if (!old_data) return -1;
    
    fseek(hex->file, start, SEEK_SET);
    if (fread(old_data, 1, length, hex->file) != length) {
        free(old_data);
        return -1;
    }
    
    // Create new data
    unsigned char *new_data = malloc(length);
    if (!new_data) {
        free(old_data);
        return -1;
    }
    memset(new_data, value, length);
    
    // Fill the range
    fseek(hex->file, start, SEEK_SET);
    if (fwrite(new_data, 1, length, hex->file) != length) {
        free(old_data);
        free(new_data);
        return -1;
    }
    
    hex->modified = true;
    
    // Add to undo stack
    hexed_add_multi_undo_entry(hex, HEXED_OP_FILL, start, length, old_data, new_data, "Fill range");
    free(old_data);
    free(new_data);
    
    return 0;
}

// Enhanced Undo/Redo functions
void hexed_add_undo_entry(hexed_t *hex, size_t offset, unsigned char old_value, unsigned char new_value) {
    if (hex->undo_count >= HEXED_UNDO_DEPTH) {
        // Shift all entries down
        for (int i = 0; i < HEXED_UNDO_DEPTH - 1; i++) {
            hex->undo_stack[i] = hex->undo_stack[i + 1];
        }
        hex->undo_count = HEXED_UNDO_DEPTH - 1;
    }
    
    hex->undo_stack[hex->undo_count].type = HEXED_OP_BYTE_EDIT;
    hex->undo_stack[hex->undo_count].offset = offset;
    hex->undo_stack[hex->undo_count].length = 1;
    hex->undo_stack[hex->undo_count].old_data[0] = old_value;
    hex->undo_stack[hex->undo_count].new_data[0] = new_value;
    strcpy(hex->undo_stack[hex->undo_count].description, "Byte edit");
    hex->undo_count++;
    
    // Clear redo stack when new edit is made
    hex->redo_count = 0;
}

void hexed_add_multi_undo_entry(hexed_t *hex, hexed_op_type_t type, size_t offset, size_t length, 
                                const unsigned char *old_data, const unsigned char *new_data, 
                                const char *description) {
    if (hex->undo_count >= HEXED_UNDO_DEPTH) {
        // Shift all entries down
        for (int i = 0; i < HEXED_UNDO_DEPTH - 1; i++) {
            hex->undo_stack[i] = hex->undo_stack[i + 1];
        }
        hex->undo_count = HEXED_UNDO_DEPTH - 1;
    }
    
    hex->undo_stack[hex->undo_count].type = type;
    hex->undo_stack[hex->undo_count].offset = offset;
    hex->undo_stack[hex->undo_count].length = length;
    
    if (old_data && length <= HEXED_MAX_UNDO_DATA) {
        memcpy(hex->undo_stack[hex->undo_count].old_data, old_data, length);
    }
    if (new_data && length <= HEXED_MAX_UNDO_DATA) {
        memcpy(hex->undo_stack[hex->undo_count].new_data, new_data, length);
    }
    
    strncpy(hex->undo_stack[hex->undo_count].description, description, 63);
    hex->undo_stack[hex->undo_count].description[63] = '\0';
    hex->undo_count++;
    
    // Clear redo stack when new edit is made
    hex->redo_count = 0;
}

void hexed_undo(hexed_t *hex) {
    if (hex->undo_count > 0) {
        hex->undo_count--;
        undo_entry_t *entry = &hex->undo_stack[hex->undo_count];
        
        switch (entry->type) {
            case HEXED_OP_BYTE_EDIT:
                // Restore old value
                fseek(hex->file, entry->offset, SEEK_SET);
                fwrite(entry->old_data, 1, 1, hex->file);
                break;
                
            case HEXED_OP_INSERT:
                // Delete the inserted data
                hexed_delete_bytes(hex, entry->offset, entry->length);
                break;
                
            case HEXED_OP_DELETE:
                // Re-insert the deleted data
                hexed_insert_bytes(hex, entry->offset, entry->old_data, entry->length);
                break;
                
            case HEXED_OP_FILL:
                // Restore old data
                fseek(hex->file, entry->offset, SEEK_SET);
                fwrite(entry->old_data, 1, entry->length, hex->file);
                break;
                
            case HEXED_OP_MULTI_EDIT:
                // Restore old data
                fseek(hex->file, entry->offset, SEEK_SET);
                fwrite(entry->old_data, 1, entry->length, hex->file);
                break;
        }
        
        // Add to redo stack
        if (hex->redo_count < HEXED_UNDO_DEPTH) {
            hex->undo_stack[HEXED_UNDO_DEPTH - 1 - hex->redo_count] = *entry;
            hex->redo_count++;
        }
    }
}

void hexed_redo(hexed_t *hex) {
    if (hex->redo_count > 0) {
        hex->redo_count--;
        undo_entry_t *entry = &hex->undo_stack[HEXED_UNDO_DEPTH - 1 - hex->redo_count];
        
        switch (entry->type) {
            case HEXED_OP_BYTE_EDIT:
                // Apply new value
                fseek(hex->file, entry->offset, SEEK_SET);
                fwrite(entry->new_data, 1, 1, hex->file);
                break;
                
            case HEXED_OP_INSERT:
                // Re-insert the data
                hexed_insert_bytes(hex, entry->offset, entry->new_data, entry->length);
                break;
                
            case HEXED_OP_DELETE:
                // Re-delete the data
                hexed_delete_bytes(hex, entry->offset, entry->length);
                break;
                
            case HEXED_OP_FILL:
                // Apply new data
                fseek(hex->file, entry->offset, SEEK_SET);
                fwrite(entry->new_data, 1, entry->length, hex->file);
                break;
                
            case HEXED_OP_MULTI_EDIT:
                // Apply new data
                fseek(hex->file, entry->offset, SEEK_SET);
                fwrite(entry->new_data, 1, entry->length, hex->file);
                break;
        }
        
        // Add back to undo stack
        if (hex->undo_count < HEXED_UNDO_DEPTH) {
            hex->undo_stack[hex->undo_count] = *entry;
            hex->undo_count++;
        }
    }
}

int hexed_edit(hexed_t *hex) {
    // This function will be called from main for interactive editing
    // For now, it's a placeholder that will be enhanced with ncurses
    return 0;
}