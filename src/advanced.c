#include "../include/hexed.h"
#include <string.h>
#include <stdlib.h>

// Find and replace functions
int hexed_find_next(hexed_t *hex, const char *pattern) {
    // Use existing search functionality but only find next occurrence
    int old_count = hex->search_result_count;
    int result = hexed_search(hex, pattern);
    
    if (result > 0) {
        // Find the next result after current cursor position
        for (int i = 0; i < hex->search_result_count; i++) {
            if (hex->search_results[i].offset > hex->cursor_pos) {
                hex->cursor_pos = hex->search_results[i].offset;
                hex->current_search_result = i;
                printf("Found at offset 0x%08zx\n", hex->cursor_pos);
                return 1;
            }
        }
        
        // If no result after cursor, wrap to first result
        if (hex->search_result_count > 0) {
            hex->cursor_pos = hex->search_results[0].offset;
            hex->current_search_result = 0;
            printf("Found at offset 0x%08zx (wrapped)\n", hex->cursor_pos);
            return 1;
        }
    }
    
    printf("Pattern not found\n");
    return 0;
}

int hexed_replace(hexed_t *hex, const char *find_pattern, const char *replace_pattern) {
    if (hex->readonly) {
        printf("Cannot replace in read-only mode\n");
        return -1;
    }
    
    // Find the pattern
    if (hexed_find_next(hex, find_pattern) == 0) {
        return 0; // Not found
    }
    
    // Get current search result
    if (hex->current_search_result < 0 || hex->current_search_result >= hex->search_result_count) {
        return 0;
    }
    
    search_result_t *result = &hex->search_results[hex->current_search_result];
    
    // Simple replacement: assume hex patterns for now
    unsigned char replace_data[256];
    int replace_len = 0;
    
    // Parse replace pattern as hex
    for (size_t i = 0; i < strlen(replace_pattern) && replace_len < 256; i += 2) {
        if (i + 1 < strlen(replace_pattern)) {
            char hex_byte[3] = {replace_pattern[i], replace_pattern[i+1], 0};
            unsigned int value;
            if (sscanf(hex_byte, "%x", &value) == 1) {
                replace_data[replace_len++] = (unsigned char)value;
            }
        }
    }
    
    if (replace_len == 0) {
        printf("Invalid replace pattern\n");
        return -1;
    }
    
    // Delete original data
    hexed_delete_bytes(hex, result->offset, result->length);
    
    // Insert replacement data
    hexed_insert_bytes(hex, result->offset, replace_data, replace_len);
    
    printf("Replaced %zu bytes with %d bytes at offset 0x%08zx\n", 
           result->length, replace_len, result->offset);
    
    return 1;
}

int hexed_replace_all(hexed_t *hex, const char *find_pattern, const char *replace_pattern) {
    if (hex->readonly) {
        printf("Cannot replace in read-only mode\n");
        return -1;
    }
    
    int replacements = 0;
    
    // Find all occurrences first
    int result = hexed_search(hex, find_pattern);
    if (result <= 0) {
        printf("Pattern not found\n");
        return 0;
    }
    
    printf("Found %d occurrences. Replacing all...\n", hex->search_result_count);
    
    // Replace from end to beginning to avoid offset changes
    for (int i = hex->search_result_count - 1; i >= 0; i--) {
        hex->current_search_result = i;
        if (hexed_replace(hex, find_pattern, replace_pattern) > 0) {
            replacements++;
        }
    }
    
    printf("Made %d replacements\n", replacements);
    return replacements;
}

// File format detection
const char *hexed_detect_file_format(hexed_t *hex) {
    if (hex->filesize < 16) {
        return "Unknown (too small)";
    }
    
    unsigned char header[16];
    
    // Read first 16 bytes
    unsigned char *data_ptr = hexed_get_data_ptr(hex, 0, 16);
    if (data_ptr) {
        memcpy(header, data_ptr, 16);
    } else {
        // Fallback to file reading
        fseek(hex->file, 0, SEEK_SET);
        fread(header, 1, 16, hex->file);
    }
    
    // Check common file signatures
    if (header[0] == 0x7F && header[1] == 'E' && header[2] == 'L' && header[3] == 'F') {
        return "ELF Executable";
    }
    
    if (header[0] == 'M' && header[1] == 'Z') {
        return "PE/DOS Executable";
    }
    
    if (header[0] == 0x89 && header[1] == 'P' && header[2] == 'N' && header[3] == 'G') {
        return "PNG Image";
    }
    
    if (header[0] == 0xFF && header[1] == 0xD8 && header[2] == 0xFF) {
        return "JPEG Image";
    }
    
    if (header[0] == 'G' && header[1] == 'I' && header[2] == 'F' && header[3] == '8') {
        return "GIF Image";
    }
    
    if (header[0] == 'P' && header[1] == 'K' && header[2] == 0x03 && header[3] == 0x04) {
        return "ZIP Archive";
    }
    
    if (header[0] == 0x1F && header[1] == 0x8B) {
        return "GZIP Archive";
    }
    
    if (header[0] == 'B' && header[1] == 'M') {
        return "BMP Image";
    }
    
    if (memcmp(header, "RIFF", 4) == 0) {
        if (memcmp(header + 8, "WAVE", 4) == 0) {
            return "WAV Audio";
        } else if (memcmp(header + 8, "AVI ", 4) == 0) {
            return "AVI Video";
        }
        return "RIFF File";
    }
    
    if (memcmp(header, "%PDF", 4) == 0) {
        return "PDF Document";
    }
    
    if (header[0] == 0xCA && header[1] == 0xFE && header[2] == 0xBA && header[3] == 0xBE) {
        return "Java Class File";
    }
    
    // Check for text files
    bool is_text = true;
    for (int i = 0; i < 16; i++) {
        if (header[i] < 0x20 && header[i] != 0x09 && header[i] != 0x0A && header[i] != 0x0D) {
            is_text = false;
            break;
        }
    }
    
    if (is_text) {
        return "Text File";
    }
    
    return "Binary File";
}