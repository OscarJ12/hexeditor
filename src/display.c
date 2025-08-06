#include "../include/hexed.h"
#include <ctype.h>

void hexed_display(hexed_t *hex) {
    unsigned char buf[16];
    size_t offset = hex->offset;
    size_t n;
    fseek(hex->file, offset, SEEK_SET);
    printf("Offset   ");
    for (int i = 0; i < 16; ++i) printf("%02X ", i);
    printf(" ASCII\n");
    printf("-------- ");
    for (int i = 0; i < 16; ++i) printf("---");
    printf(" ");
    for (int i = 0; i < 16; ++i) printf(" ");
    printf("\n");
    for (int row = 0; row < 16 && offset < hex->filesize; ++row) {
        n = fread(buf, 1, 16, hex->file);
        printf("%08zx ", offset);
        for (size_t i = 0; i < 16; ++i) {
            if (i < n) printf("%02X ", buf[i]);
            else printf("   ");
        }
        printf(" ");
        for (size_t i = 0; i < n; ++i) {
            printf("%c", isprint(buf[i]) ? buf[i] : '.');
        }
        printf("\n");
        offset += n;
    }
    // TODO: ncurses/ANSI dual-pane, color coding, adjustable bytes per row
}