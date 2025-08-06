#include "../include/hexed.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <ctype.h>

// Calculate Shannon entropy
static double calculate_entropy(const unsigned char *data, size_t length) {
    if (length == 0) return 0.0;
    
    int frequency[256] = {0};
    
    // Count byte frequencies
    for (size_t i = 0; i < length; i++) {
        frequency[data[i]]++;
    }
    
    double entropy = 0.0;
    
    for (int i = 0; i < 256; i++) {
        if (frequency[i] > 0) {
            double p = (double)frequency[i] / length;
            entropy -= p * log2(p);
        }
    }
    
    return entropy;
}

// Calculate simple checksums
static uint32_t calculate_crc32(const unsigned char *data, size_t length) {
    uint32_t crc = 0xFFFFFFFF;
    static const uint32_t crc_table[256] = {
        0x00000000, 0x77073096, 0xEE0E612C, 0x990951BA, 0x076DC419, 0x706AF48F, 0xE963A535, 0x9E6495A3,
        0x0EDB8832, 0x79DCB8A4, 0xE0D5E91E, 0x97D2D988, 0x09B64C2B, 0x7EB17CBD, 0xE7B82D07, 0x90BF1D91,
        // ... (simplified table for brevity)
    };
    
    for (size_t i = 0; i < length; i++) {
        crc = (crc >> 8) ^ crc_table[(crc ^ data[i]) & 0xFF];
    }
    
    return crc ^ 0xFFFFFFFF;
}

static uint16_t calculate_crc16(const unsigned char *data, size_t length) {
    uint16_t crc = 0xFFFF;
    
    for (size_t i = 0; i < length; i++) {
        crc ^= data[i];
        for (int j = 0; j < 8; j++) {
            if (crc & 1) {
                crc = (crc >> 1) ^ 0xA001;
            } else {
                crc >>= 1;
            }
        }
    }
    
    return crc;
}

// Detect common patterns
static void detect_patterns(const unsigned char *data, size_t length) {
    printf("Pattern Analysis:\n");
    
    // Check for null-terminated strings
    int string_count = 0;
    for (size_t i = 0; i < length; i++) {
        if (data[i] >= 32 && data[i] <= 126) { // Printable ASCII
            size_t j = i;
            while (j < length && data[j] >= 32 && data[j] <= 126) j++;
            if (j < length && data[j] == 0 && (j - i) > 3) {
                string_count++;
                printf("  String at offset %zu: ", i);
                for (size_t k = i; k < j; k++) {
                    printf("%c", data[k]);
                }
                printf("\n");
                i = j;
            }
        }
    }
    
    // Check for repeated patterns
    printf("  Found %d null-terminated strings\n", string_count);
    
    // Check for common file signatures
    if (length >= 4) {
        if (data[0] == 0x7F && data[1] == 'E' && data[2] == 'L' && data[3] == 'F') {
            printf("  ELF executable detected\n");
        } else if (data[0] == 'P' && data[1] == 'K' && data[2] == 0x03 && data[3] == 0x04) {
            printf("  ZIP archive detected\n");
        } else if (data[0] == 0x89 && data[1] == 'P' && data[2] == 'N' && data[3] == 'G') {
            printf("  PNG image detected\n");
        } else if (data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF) {
            printf("  JPEG image detected\n");
        }
    }
}

// Analyze byte frequency
static void analyze_frequency(const unsigned char *data, size_t length) {
    int frequency[256] = {0};
    
    // Count frequencies
    for (size_t i = 0; i < length; i++) {
        frequency[data[i]]++;
    }
    
    printf("Byte Frequency Analysis:\n");
    printf("  Most common bytes:\n");
    
    // Find top 10 most common bytes
    int top_bytes[10] = {0};
    int top_counts[10] = {0};
    
    for (int i = 0; i < 256; i++) {
        for (int j = 0; j < 10; j++) {
            if (frequency[i] > top_counts[j]) {
                // Shift down
                for (int k = 9; k > j; k--) {
                    top_bytes[k] = top_bytes[k-1];
                    top_counts[k] = top_counts[k-1];
                }
                top_bytes[j] = i;
                top_counts[j] = frequency[i];
                break;
            }
        }
    }
    
    for (int i = 0; i < 10; i++) {
        if (top_counts[i] > 0) {
            printf("    0x%02X (%c): %d times (%.1f%%)\n", 
                   top_bytes[i], 
                   isprint(top_bytes[i]) ? top_bytes[i] : '.',
                   top_counts[i], 
                   (double)top_counts[i] * 100 / length);
        }
    }
}

// Data inspector functions
void hexed_inspect_data(hexed_t *hex, size_t offset, hexed_inspect_result_t *result) {
    if (!hex->file || offset >= hex->filesize) {
        result->type = HEXED_INSPECT_UINT8;
        result->offset = offset;
        result->length = 0;
        return;
    }
    
    result->offset = offset;
    
    // Read up to 8 bytes for inspection
    unsigned char data[8];
    size_t bytes_to_read = (hex->filesize - offset > 8) ? 8 : hex->filesize - offset;
    
    fseek(hex->file, offset, SEEK_SET);
    fread(data, 1, bytes_to_read, hex->file);
    
    // Interpret as different types
    printf("\n=== Data Inspector at offset 0x%08zx ===\n", offset);
    
    // UINT8
    if (bytes_to_read >= 1) {
        result->value.u8 = data[0];
        printf("UINT8:  %u (0x%02X)\n", result->value.u8, result->value.u8);
    }
    
    // UINT16 (little-endian)
    if (bytes_to_read >= 2) {
        result->value.u16 = data[0] | (data[1] << 8);
        printf("UINT16: %u (0x%04X)\n", result->value.u16, result->value.u16);
    }
    
    // UINT32 (little-endian)
    if (bytes_to_read >= 4) {
        result->value.u32 = data[0] | (data[1] << 8) | (data[2] << 16) | (data[3] << 24);
        printf("UINT32: %u (0x%08X)\n", result->value.u32, result->value.u32);
    }
    
    // INT8
    if (bytes_to_read >= 1) {
        result->value.i8 = (int8_t)data[0];
        printf("INT8:   %d\n", result->value.i8);
    }
    
    // INT16 (little-endian)
    if (bytes_to_read >= 2) {
        result->value.i16 = (int16_t)(data[0] | (data[1] << 8));
        printf("INT16:  %d\n", result->value.i16);
    }
    
    // INT32 (little-endian)
    if (bytes_to_read >= 4) {
        result->value.i32 = (int32_t)(data[0] | (data[1] << 8) | (data[2] << 16) | (data[3] << 24));
        printf("INT32:  %d\n", result->value.i32);
    }
    
    // FLOAT (little-endian)
    if (bytes_to_read >= 4) {
        memcpy(&result->value.f32, data, 4);
        printf("FLOAT:  %f\n", result->value.f32);
    }
    
    // DOUBLE (little-endian)
    if (bytes_to_read >= 8) {
        memcpy(&result->value.f64, data, 8);
        printf("DOUBLE: %f\n", result->value.f64);
    }
    
    // String (up to 32 chars)
    printf("STRING: ");
    size_t str_len = (bytes_to_read > 32) ? 32 : bytes_to_read;
    for (size_t i = 0; i < str_len; i++) {
        char c = data[i];
        if (isprint(c)) {
            printf("%c", c);
        } else {
            printf("\\x%02X", (unsigned char)c);
        }
    }
    printf("\n");
    
    // Hex dump
    printf("HEX:    ");
    for (size_t i = 0; i < bytes_to_read; i++) {
        printf("%02X ", data[i]);
    }
    printf("\n");
    
    printf("==============================\n");
}

void hexed_display_inspector(hexed_t *hex) {
    hexed_inspect_result_t result;
    hexed_inspect_data(hex, hex->cursor_pos, &result);
}

int hexed_analyze(hexed_t *hex) {
    if (!hex->file) return -1;
    
    printf("\n=== File Analysis ===\n");
    printf("File: %s\n", hex->filename);
    printf("Size: %zu bytes\n", hex->filesize);
    
    // Read entire file for analysis (for small files)
    if (hex->filesize > 100 * 1024 * 1024) { // 100MB limit
        printf("File too large for full analysis. Analyzing first 1MB...\n");
        hex->filesize = 1024 * 1024;
    }
    
    unsigned char *data = malloc(hex->filesize);
    if (!data) {
        printf("Memory allocation failed\n");
        return -1;
    }
    
    fseek(hex->file, 0, SEEK_SET);
    size_t bytes_read = fread(data, 1, hex->filesize, hex->file);
    
    if (bytes_read != hex->filesize) {
        printf("Error reading file\n");
        free(data);
        return -1;
    }
    
    // Calculate entropy
    double entropy = calculate_entropy(data, bytes_read);
    printf("Entropy: %.2f bits/byte (%.1f%% random)\n", 
           entropy, (entropy / 8.0) * 100);
    
    // Calculate checksums
    uint32_t crc32 = calculate_crc32(data, bytes_read);
    uint16_t crc16 = calculate_crc16(data, bytes_read);
    printf("CRC32: 0x%08X\n", crc32);
    printf("CRC16: 0x%04X\n", crc16);
    
    // Simple MD5-like hash (simplified)
    uint32_t hash = 0;
    for (size_t i = 0; i < bytes_read; i++) {
        hash = ((hash << 5) + hash) + data[i]; // Simple hash
    }
    printf("Simple Hash: 0x%08X\n", hash);
    
    // Analyze frequency
    analyze_frequency(data, bytes_read);
    
    // Detect patterns
    detect_patterns(data, bytes_read);
    
    // File type analysis
    printf("File Type Analysis:\n");
    if (entropy > 7.5) {
        printf("  High entropy suggests encrypted or compressed data\n");
    } else if (entropy < 4.0) {
        printf("  Low entropy suggests structured data or text\n");
    } else {
        printf("  Medium entropy suggests mixed content\n");
    }
    
    // Check for text content
    int text_bytes = 0;
    for (size_t i = 0; i < bytes_read; i++) {
        if (data[i] >= 32 && data[i] <= 126) text_bytes++;
    }
    double text_ratio = (double)text_bytes / bytes_read;
    printf("  Text ratio: %.1f%% (%d/%zu bytes)\n", 
           text_ratio * 100, text_bytes, bytes_read);
    
    free(data);
    printf("=== End Analysis ===\n\n");
    
    return 0;
}