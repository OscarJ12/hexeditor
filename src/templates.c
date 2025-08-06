#include "../include/hexed.h"
#include <string.h>
#include <stdio.h>

// Minimal PNG header template
static const hexed_template_t png_template = {
    .name = "PNG Header",
    .field_count = 3,
    .fields = {
        {"Signature", HEXED_FIELD_BYTES, 0, 8, .value.bytes = {0}},
        {"IHDR Length", HEXED_FIELD_UINT32, 8, 4, .value.u32 = 0},
        {"IHDR Type", HEXED_FIELD_STRING, 12, 4, .value.str = ""}
    }
};

// Helper to read big-endian 32-bit
static uint32_t read_be32(FILE *f, size_t offset) {
    unsigned char buf[4];
    fseek(f, offset, SEEK_SET);
    fread(buf, 1, 4, f);
    return (buf[0]<<24) | (buf[1]<<16) | (buf[2]<<8) | buf[3];
}

// Helper to read bytes
static void read_bytes(FILE *f, size_t offset, unsigned char *out, size_t len) {
    fseek(f, offset, SEEK_SET);
    fread(out, 1, len, f);
}

// Helper to read string
static void read_str(FILE *f, size_t offset, char *out, size_t len) {
    fseek(f, offset, SEEK_SET);
    fread(out, 1, len, f);
    out[len] = 0;
}

// Apply a hardcoded PNG template for demonstration
int hexed_apply_template(hexed_t *hex, const char *template_file) {
    (void)template_file; // Not used yet
    if (!hex->file || hex->filesize < 16) return -1;
    
    hexed_template_t parsed = png_template;
    // Parse fields from file
    read_bytes(hex->file, parsed.fields[0].offset, parsed.fields[0].value.bytes, 8);
    parsed.fields[1].value.u32 = read_be32(hex->file, parsed.fields[1].offset);
    read_str(hex->file, parsed.fields[2].offset, parsed.fields[2].value.str, 4);
    
    printf("\n--- Template: %s ---\n", parsed.name);
    hexed_display_template(hex, &parsed);
    printf("--------------------------\n");
    return 0;
}

void hexed_display_template(hexed_t *hex, const hexed_template_t *tmpl) {
    (void)hex;
    for (int i = 0; i < tmpl->field_count; i++) {
        const hexed_template_field_t *f = &tmpl->fields[i];
        printf("%-16s @ 0x%04zx : ", f->name, f->offset);
        switch (f->type) {
            case HEXED_FIELD_UINT8:
                printf("uint8  = %u\n", f->value.u8);
                break;
            case HEXED_FIELD_UINT16:
                printf("uint16 = %u\n", f->value.u16);
                break;
            case HEXED_FIELD_UINT32:
                printf("uint32 = %u\n", f->value.u32);
                break;
            case HEXED_FIELD_STRING:
                printf("str    = '%s'\n", f->value.str);
                break;
            case HEXED_FIELD_BYTES:
                printf("bytes  = ");
                for (size_t j = 0; j < f->size; j++) {
                    printf("%02X ", f->value.bytes[j]);
                }
                printf("\n");
                break;
            default:
                printf("unknown\n");
        }
    }
}