#include "../include/hexed.h"
#include <ctype.h>
#include <string.h>

void hexed_display(hexed_t *hex) {
    unsigned char buf[HEXED_DEFAULT_BYTES_PER_ROW];
    size_t offset = hex->offset;
    size_t n;
    
    fseek(hex->file, offset, SEEK_SET);
    
    // Header
    printf("Offset   ");
    for (int i = 0; i < hex->display.bytes_per_row; ++i) {
        printf("%02X ", i);
    }
    if (hex->display.show_ascii) {
        printf(" ASCII\n");
    } else {
        printf("\n");
    }
    
    // Separator
    printf("-------- ");
    for (int i = 0; i < hex->display.bytes_per_row; ++i) {
        printf("---");
    }
    if (hex->display.show_ascii) {
        printf(" ");
        for (int i = 0; i < hex->display.bytes_per_row; ++i) {
            printf(" ");
        }
        printf("\n");
    } else {
        printf("\n");
    }
    
    // Data rows
    for (int row = 0; row < hex->display.visible_lines && offset < hex->filesize; ++row) {
        n = fread(buf, 1, hex->display.bytes_per_row, hex->file);
        
        // Address
        printf("%08zx ", offset);
        
        // Hex values
        for (size_t i = 0; i < hex->display.bytes_per_row; ++i) {
            size_t current_offset = offset + i;
            
            if (i < n) {
                // Check if this is the cursor position
                if (current_offset == hex->cursor_pos) {
                    printf("\033[7m%02X\033[0m ", buf[i]); // Reverse video for cursor
                }
                // Check if this is in search results
                else if (hex->search_result_count > 0) {
                    bool in_search = false;
                    for (int s = 0; s < hex->search_result_count; s++) {
                        if (current_offset >= hex->search_results[s].offset && 
                            current_offset < hex->search_results[s].offset + hex->search_results[s].length) {
                            printf("\033[33m%02X\033[0m ", buf[i]); // Yellow for search results
                            in_search = true;
                            break;
                        }
                    }
                    if (!in_search) {
                        printf("%02X ", buf[i]);
                    }
                } else {
                    printf("%02X ", buf[i]);
                }
            } else {
                printf("   ");
            }
        }
        
        // ASCII representation
        if (hex->display.show_ascii) {
            printf(" ");
            for (size_t i = 0; i < n; ++i) {
                size_t current_offset = offset + i;
                char c = isprint(buf[i]) ? buf[i] : '.';
                
                if (current_offset == hex->cursor_pos) {
                    printf("\033[7m%c\033[0m", c); // Reverse video for cursor
                } else if (hex->search_result_count > 0) {
                    bool in_search = false;
                    for (int s = 0; s < hex->search_result_count; s++) {
                        if (current_offset >= hex->search_results[s].offset && 
                            current_offset < hex->search_results[s].offset + hex->search_results[s].length) {
                            printf("\033[33m%c\033[0m", c); // Yellow for search results
                            in_search = true;
                            break;
                        }
                    }
                    if (!in_search) {
                        printf("%c", c);
                    }
                } else {
                    printf("%c", c);
                }
            }
        }
        printf("\n");
        offset += n;
    }
    
    // Status line
    printf("\n");
    printf("File: %s | Size: %zu bytes | Cursor: %08zx | ", 
           hex->filename, hex->filesize, hex->cursor_pos);
    if (hex->modified) {
        printf("MODIFIED | ");
    }
    if (hex->search_result_count > 0) {
        printf("Search: %d results | ", hex->search_result_count);
    }
    printf("Undo: %d | Redo: %d\n", hex->undo_count, hex->redo_count);
    
    // Help
    printf("Commands: Arrow keys (navigate) | Page Up/Down (scroll) | ");
    printf("e (edit) | i (inspect) | b (bookmark) | l (list) | r (remove) | ");
    printf("z (undo) | y (redo) | /pattern (search) | a (analyze) | h (help) | q (quit)\n");
}