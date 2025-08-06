#include "../include/hexed.h"
#include <string.h>
#include <ctype.h>

// Convert hex string to bytes
static int hex_to_bytes(const char *hex_str, unsigned char *bytes, size_t max_len) {
    size_t len = strlen(hex_str);
    size_t byte_count = 0;
    
    for (size_t i = 0; i < len && byte_count < max_len; i += 2) {
        char hex_byte[3] = {0};
        if (i + 1 < len) {
            hex_byte[0] = hex_str[i];
            hex_byte[1] = hex_str[i + 1];
        } else {
            hex_byte[0] = hex_str[i];
        }
        
        // Skip spaces
        if (hex_byte[0] == ' ') {
            i--;
            continue;
        }
        
        // Convert hex to byte
        unsigned int value;
        if (sscanf(hex_byte, "%x", &value) == 1) {
            bytes[byte_count++] = (unsigned char)value;
        }
    }
    
    return byte_count;
}

// Search for hex pattern
int hexed_search_hex(hexed_t *hex, const char *hex_pattern) {
    unsigned char pattern[256];
    int pattern_len = hex_to_bytes(hex_pattern, pattern, sizeof(pattern));
    
    if (pattern_len == 0) return -1;
    
    hex->search_result_count = 0;
    
    // Search through the file
    for (size_t offset = 0; offset <= hex->filesize - pattern_len; offset++) {
        bool match = true;
        
        for (int i = 0; i < pattern_len; i++) {
            unsigned char file_byte = hexed_read_byte(hex, offset + i);
            if (file_byte != pattern[i]) {
                match = false;
                break;
            }
        }
        
        if (match && hex->search_result_count < HEXED_MAX_SEARCH_RESULTS) {
            hex->search_results[hex->search_result_count].offset = offset;
            hex->search_results[hex->search_result_count].length = pattern_len;
            hex->search_result_count++;
        }
    }
    
    return hex->search_result_count;
}

// Search for ASCII pattern
int hexed_search_ascii(hexed_t *hex, const char *ascii_pattern) {
    size_t pattern_len = strlen(ascii_pattern);
    
    if (pattern_len == 0) return -1;
    
    hex->search_result_count = 0;
    
    // Search through the file
    for (size_t offset = 0; offset <= hex->filesize - pattern_len; offset++) {
        bool match = true;
        
        for (size_t i = 0; i < pattern_len; i++) {
            unsigned char file_byte = hexed_read_byte(hex, offset + i);
            if (file_byte != (unsigned char)ascii_pattern[i]) {
                match = false;
                break;
            }
        }
        
        if (match && hex->search_result_count < HEXED_MAX_SEARCH_RESULTS) {
            hex->search_results[hex->search_result_count].offset = offset;
            hex->search_results[hex->search_result_count].length = pattern_len;
            hex->search_result_count++;
        }
    }
    
    return hex->search_result_count;
}

#ifdef HAVE_PCRE
// Search using regex pattern
int hexed_search_regex(hexed_t *hex, const char *regex_pattern) {
    pcre *re;
    pcre_extra *extra;
    const char *error;
    int erroffset;
    int ovector[30];
    int rc;
    
    re = pcre_compile(regex_pattern, 0, &error, &erroffset, NULL);
    if (!re) {
        return -1;
    }
    
    extra = pcre_study(re, 0, &error);
    
    hex->search_result_count = 0;
    
    // Read file in chunks and search
    unsigned char buffer[4096];
    size_t buffer_size;
    size_t file_offset = 0;
    
    while (file_offset < hex->filesize && hex->search_result_count < HEXED_MAX_SEARCH_RESULTS) {
        fseek(hex->file, file_offset, SEEK_SET);
        buffer_size = fread(buffer, 1, sizeof(buffer), hex->file);
        
        if (buffer_size == 0) break;
        
        int offset = 0;
        while (offset < buffer_size) {
            rc = pcre_exec(re, extra, (const char*)buffer, buffer_size, offset, 0, ovector, 30);
            
            if (rc < 0) break;
            
            if (rc > 0 && hex->search_result_count < HEXED_MAX_SEARCH_RESULTS) {
                hex->search_results[hex->search_result_count].offset = file_offset + ovector[0];
                hex->search_results[hex->search_result_count].length = ovector[1] - ovector[0];
                hex->search_result_count++;
            }
            
            offset = ovector[1];
        }
        
        file_offset += buffer_size;
    }
    
    pcre_free(re);
    if (extra) pcre_free(extra);
    
    return hex->search_result_count;
}
#endif

// Main search function
int hexed_search(hexed_t *hex, const char *pattern) {
    if (!pattern || strlen(pattern) == 0) {
        return -1;
    }
    
    // Determine search type based on pattern
    bool is_hex = false;
    bool is_regex = false;
    
    // Check if it's a hex pattern (contains hex digits and spaces)
    for (size_t i = 0; pattern[i]; i++) {
        if (isxdigit(pattern[i]) || pattern[i] == ' ') {
            is_hex = true;
        } else {
            is_hex = false;
            break;
        }
    }
    
    // Check if it's a regex pattern (starts with / and ends with /)
    if (pattern[0] == '/' && pattern[strlen(pattern) - 1] == '/') {
        is_regex = true;
        pattern++; // Skip leading /
        char *end = strrchr(pattern, '/');
        if (end) *end = '\0'; // Remove trailing /
    }
    
    int result = -1;
    
    if (is_regex) {
#ifdef HAVE_PCRE
        result = hexed_search_regex(hex, pattern);
#else
        printf("Regex search not available (PCRE not found)\n");
        return -1;
#endif
    } else if (is_hex) {
        result = hexed_search_hex(hex, pattern);
    } else {
        result = hexed_search_ascii(hex, pattern);
    }
    
    if (result > 0) {
        printf("Found %d matches\n", result);
        // Move cursor to first match
        hex->cursor_pos = hex->search_results[0].offset;
        hex->current_search_result = 0;
    } else {
        printf("No matches found\n");
    }
    
    return result;
}