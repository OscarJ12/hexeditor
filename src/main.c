#include "../include/hexed.h"
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <termios.h>

// Global pointer for scripting
hexed_t *g_hexed_instance = NULL;

static void print_usage(const char *prog) {
    printf("Usage: %s [options] filename\n", prog);
    printf("  -r, --readonly     Open in read-only mode\n");
    printf("  -o, --offset N     Start at specific offset\n");
    printf("  -t, --template F   Apply template file\n");
    printf("  -s, --script F     Run script file\n");
    printf("  -a, --analyze      Run file analysis\n");
    printf("  -h, --help         Show this help\n");
}

// Set terminal to raw mode for interactive input
static void set_terminal_raw() {
    struct termios term;
    tcgetattr(STDIN_FILENO, &term);
    term.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &term);
}

// Restore terminal to normal mode
static void restore_terminal(struct termios *original) {
    tcsetattr(STDIN_FILENO, TCSANOW, original);
}

// Simple interactive mode
static void interactive_mode(hexed_t *hex) {
    struct termios original_term;
    tcgetattr(STDIN_FILENO, &original_term);
    set_terminal_raw();
    
    printf("Interactive mode - Press 'q' to quit, 'h' for help\n");
    
    while (1) {
        // Clear screen and redisplay
        printf("\033[2J\033[H");
        hexed_display(hex);
        fflush(stdout);
        
        // Get user input
        int ch = getchar();
        
        switch (ch) {
            case 'q':
            case 'Q':
                restore_terminal(&original_term);
                printf("\nExiting...\n");
                fflush(stdout);
                exit(0);
                break;
                
            case 'h':
            case 'H':
                printf("\nHelp:\n");
                printf("  Arrow keys: Navigate\n");
                printf("  Page Up/Down: Scroll\n");
                printf("  e: Edit byte at cursor\n");
                printf("  i: Inspect data at cursor\n");
                printf("  s: Start/end selection\n");
                printf("  c: Copy selection\n");
                printf("  v: Paste\n");
                printf("  d: Delete selection/byte\n");
                printf("  f: Find next\n");
                printf("  b: Add bookmark\n");
                printf("  l: List bookmarks\n");
                printf("  r: Remove bookmark\n");
                printf("  z: Undo\n");
                printf("  y: Redo\n");
                printf("  /pattern: Search\n");
                printf("  a: Analyze file\n");
                printf("  t: Detect file type\n");
                printf("  q: Quit\n");
                printf("  Press any key to continue...\n");
                getchar();
                break;
                
            case 'a':
            case 'A':
                hexed_analyze(hex);
                printf("Press any key to continue...\n");
                getchar();
                break;
                
            case 't':
            case 'T':
                // File type detection
                printf("File type: %s\n", hexed_detect_file_format(hex));
                printf("Press any key to continue...\n");
                getchar();
                break;
                
            case 'i':
            case 'I':
                // Data inspector
                hexed_display_inspector(hex);
                printf("Press any key to continue...\n");
                getchar();
                break;
                
            case 'b':
            case 'B':
                // Add bookmark
                printf("Enter bookmark description: ");
                restore_terminal(&original_term);
                char desc[256];
                if (fgets(desc, sizeof(desc), stdin)) {
                    desc[strcspn(desc, "\n")] = 0;
                    hexed_add_bookmark(hex, hex->cursor_pos, 1, desc);
                }
                set_terminal_raw();
                break;
                
            case 'l':
            case 'L':
                // List bookmarks
                hexed_list_bookmarks(hex);
                printf("Press any key to continue...\n");
                getchar();
                break;
                
            case 'r':
            case 'R':
                // Remove bookmark
                printf("Enter bookmark index to remove: ");
                restore_terminal(&original_term);
                char index_str[8];
                if (fgets(index_str, sizeof(index_str), stdin)) {
                    index_str[strcspn(index_str, "\n")] = 0;
                    int index = atoi(index_str);
                    hexed_remove_bookmark(hex, index);
                }
                set_terminal_raw();
                break;
                
            case 'e':
            case 'E':
                // Edit mode - allow typing hex values
                printf("Edit mode - Type hex values (e.g., 41 for 'A'). Press Enter when done.\n");
                restore_terminal(&original_term);
                char hex_input[8];
                if (fgets(hex_input, sizeof(hex_input), stdin)) {
                    hex_input[strcspn(hex_input, "\n")] = 0;
                    unsigned int value;
                    if (sscanf(hex_input, "%x", &value) == 1 && value <= 0xFF) {
                        unsigned char old_value = hexed_read_byte(hex, hex->cursor_pos);
                        if (hexed_write_byte_safe(hex, hex->cursor_pos, (unsigned char)value) == 0) {
                            printf("Changed byte at %08zx from 0x%02X to 0x%02X\n", 
                                   hex->cursor_pos, old_value, (unsigned char)value);
                        } else {
                            printf("Failed to write byte\n");
                        }
                    } else {
                        printf("Invalid hex value\n");
                    }
                }
                set_terminal_raw();
                break;
                
            case 'z':
            case 'Z':
                // Undo
                hexed_undo(hex);
                break;
                
            case 'y':
            case 'Y':
                // Redo
                hexed_redo(hex);
                break;
                
            case 27: // ESC sequence
                ch = getchar();
                if (ch == '[') {
                    ch = getchar();
                    switch (ch) {
                        case 'A': // Up arrow
                            hexed_prev_offset(hex);
                            break;
                        case 'B': // Down arrow
                            hexed_next_offset(hex);
                            break;
                        case 'C': // Right arrow
                            hexed_next_offset(hex);
                            break;
                        case 'D': // Left arrow
                            hexed_prev_offset(hex);
                            break;
                        case '5': // Page Up
                            ch = getchar();
                            if (ch == '~') {
                                hexed_page_up(hex);
                            }
                            break;
                        case '6': // Page Down
                            ch = getchar();
                            if (ch == '~') {
                                hexed_page_down(hex);
                            }
                            break;
                    }
                }
                break;
                
            case '/':
                printf("Enter search pattern: ");
                restore_terminal(&original_term);
                char pattern[256];
                if (fgets(pattern, sizeof(pattern), stdin)) {
                    pattern[strcspn(pattern, "\n")] = 0;
                    hexed_search(hex, pattern);
                }
                set_terminal_raw();
                break;
                
            case 's':
            case 'S':
                // Selection mode
                if (!hex->selection_mode) {
                    hexed_start_selection(hex);
                    printf("Selection started. Move cursor and press 's' again to end.\n");
                } else {
                    hexed_end_selection(hex);
                    printf("Selection ended. %zu bytes selected.\n", 
                           hex->has_selection ? 
                           ((hex->selection_start < hex->selection_end) ? 
                            hex->selection_end - hex->selection_start : 
                            hex->selection_start - hex->selection_end) : 0);
                }
                break;
                
            case 'c':
            case 'C':
                // Copy selection
                hexed_copy_selection(hex);
                break;
                
            case 'v':
            case 'V':
                // Paste
                hexed_paste_clipboard(hex);
                break;
                
            case 'd':
            case 'D':
                // Delete selection or byte at cursor
                if (hex->has_selection) {
                    hexed_delete_selection(hex);
                } else {
                    hexed_delete_bytes(hex, hex->cursor_pos, 1);
                }
                break;
                
            case 'f':
            case 'F':
                // Find next
                printf("Enter pattern to find: ");
                restore_terminal(&original_term);
                char find_pattern[256];
                if (fgets(find_pattern, sizeof(find_pattern), stdin)) {
                    find_pattern[strcspn(find_pattern, "\n")] = 0;
                    hexed_find_next(hex, find_pattern);
                }
                set_terminal_raw();
                break;
        }
    }
    // Failsafe: restore terminal if loop ever exits
    restore_terminal(&original_term);
}

int main(int argc, char *argv[]) {
    hexed_t hex = {0};
    bool readonly = false;
    size_t offset = 0;
    const char *template_file = NULL;
    const char *script_file = NULL;
    const char *filename = NULL;
    bool analyze_mode = false;
    bool interactive = true;

    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "-r") || !strcmp(argv[i], "--readonly")) {
            readonly = true;
        } else if ((!strcmp(argv[i], "-o") || !strcmp(argv[i], "--offset")) && i+1 < argc) {
            offset = strtoull(argv[++i], NULL, 0);
        } else if ((!strcmp(argv[i], "-t") || !strcmp(argv[i], "--template")) && i+1 < argc) {
            template_file = argv[++i];
        } else if ((!strcmp(argv[i], "-s") || !strcmp(argv[i], "--script")) && i+1 < argc) {
            script_file = argv[++i];
        } else if (!strcmp(argv[i], "-a") || !strcmp(argv[i], "--analyze")) {
            analyze_mode = true;
            interactive = false;
        } else if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) {
            print_usage(argv[0]);
            return 0;
        } else if (argv[i][0] != '-') {
            filename = argv[i];
        } else {
            print_usage(argv[0]);
            return 1;
        }
    }

    if (!filename) {
        print_usage(argv[0]);
        return 1;
    }

    // Initialize hex editor
    hexed_init(&hex);
    
    if (hexed_open(&hex, filename, readonly) != 0) {
        fprintf(stderr, "Failed to open file: %s\n", filename);
        return 1;
    }
    
    hex.offset = offset;
    hex.cursor_pos = offset;

    if (template_file) {
        hexed_apply_template(&hex, template_file);
    }
    if (script_file) {
        script_execute(script_file);
    }

    if (analyze_mode) {
        hexed_analyze(&hex);
    } else if (interactive) {
        interactive_mode(&hex);
    } else {
        hexed_display(&hex);
    }
    
    hexed_close(&hex);
    g_hexed_instance = NULL;
    return 0;
}