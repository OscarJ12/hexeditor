#include "../include/hexed.h"
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <termios.h>
#include <ctype.h>
#include <errno.h>
#include <poll.h>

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

static int read_raw_char(void) {
    unsigned char ch;
    ssize_t n;
    
    while (1) {
        n = read(STDIN_FILENO, &ch, 1);
        if (n == 1) {
            return ch;
        }
        if (n == 0) {
            continue;
        }
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
    }
}

static int read_char_with_timeout(int timeout_ms) {
    struct pollfd pfd = {
        .fd = STDIN_FILENO,
        .events = POLLIN
    };
    
    int ret = poll(&pfd, 1, timeout_ms);
    if (ret > 0 && (pfd.revents & POLLIN)) {
        return read_raw_char();
    }
    return -1;
}

static int read_key(int *pending_char) {
    if (pending_char && *pending_char != -1) {
        int ch = *pending_char;
        *pending_char = -1;
        return ch;
    }
    return read_raw_char();
}

static bool handle_edit_mode_input(
    int ch,
    hexed_t *hex,
    char *buffer,
    size_t *len,
    char *status,
    size_t status_len
) {
    if (!hex || !buffer || !len || !status) {
        return true;
    }
    
    if (ch == '\r' || ch == '\n') {
        if (*len == 0) {
            return true;
        }
        buffer[*len] = '\0';
        unsigned int value = 0;
        if (sscanf(buffer, "%x", &value) == 1 && value <= 0xFF) {
            size_t target_offset = hex->cursor_pos;
            unsigned char old_value = hexed_read_byte(hex, target_offset);
            if (hexed_write_byte_safe(hex, target_offset, (unsigned char)value) == 0) {
                snprintf(status, status_len,
                         "0x%02X -> 0x%02X at %08zx",
                         old_value,
                         (unsigned char)value,
                         target_offset);
                hexed_next_offset(hex);
            } else {
                snprintf(status, status_len, "Failed to write byte at %08zx", target_offset);
            }
        } else {
            snprintf(status, status_len, "Invalid hex: %s", buffer);
        }
        *len = 0;
        buffer[0] = '\0';
        return true;
    }
    
    if (ch == 127 || ch == '\b') {
        if (*len > 0) {
            (*len)--;
            buffer[*len] = '\0';
        }
        status[0] = '\0';
        return true;
    }
    
    if (isxdigit(ch)) {
        if (*len < 2) {
            buffer[*len] = (char)toupper(ch);
            (*len)++;
            buffer[*len] = '\0';
        } else {
            snprintf(status, status_len, "Only two hex digits per byte");
        }
        return true;
    }
    
    // Ignore spaces silently, consume everything else to keep mode sticky
    if (ch == ' ') {
        return true;
    }
    
    snprintf(status, status_len, "Edit mode: type hex, Enter to apply, ESC to exit");
    return true;
}

// Simple interactive mode
static void interactive_mode(hexed_t *hex) {
    struct termios original_term;
    tcgetattr(STDIN_FILENO, &original_term);
    set_terminal_raw();
    
    printf("Interactive mode - Press 'q' to quit, 'h' for help\n");
    
    bool edit_mode = false;
    char edit_buffer[3] = {0};
    size_t edit_len = 0;
    char edit_status[128] = "";
    int pending_char = -1;
    
    while (1) {
        // Clear screen and redisplay
        printf("\033[2J\033[H");
        hexed_display(hex);
        if (edit_mode) {
            printf("\n[Edit mode] Buffer: ");
            if (edit_len == 0) {
                printf("__");
            } else if (edit_len == 1) {
                printf("%s_", edit_buffer);
            } else {
                printf("%s", edit_buffer);
            }
            printf("\nType hex (00-FF). Enter writes byte. ESC exits.\n");
        }
        if (edit_status[0]) {
            printf("%s\n", edit_status);
        }
        fflush(stdout);
        
        // Get user input
        int ch = read_key(&pending_char);
        if (ch < 0) {
            continue;
        }
        
        if (ch == 27) { // ESC-based sequences
            int next = read_char_with_timeout(25);
            if (next == '[') {
                int seq = read_raw_char();
                switch (seq) {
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
                    case '5': { // Page Up
                        int tilde = read_raw_char();
                        if (tilde == '~') {
                            hexed_page_up(hex);
                        } else if (tilde != -1) {
                            pending_char = tilde;
                        }
                        break;
                    }
                    case '6': { // Page Down
                        int tilde = read_raw_char();
                        if (tilde == '~') {
                            hexed_page_down(hex);
                        } else if (tilde != -1) {
                            pending_char = tilde;
                        }
                        break;
                    }
                }
            } else {
                if (edit_mode) {
                    edit_mode = false;
                    edit_len = 0;
                    edit_buffer[0] = '\0';
                    snprintf(edit_status, sizeof(edit_status), "Exited edit mode");
                }
                if (next >= 0) {
                    pending_char = next;
                }
            }
            continue;
        }
        
        if (edit_mode) {
            handle_edit_mode_input(
                ch,
                hex,
                edit_buffer,
                &edit_len,
                edit_status,
                sizeof(edit_status)
            );
            continue;
        }
        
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
                read_key(&pending_char);
                break;
                
            case 'a':
            case 'A':
                hexed_analyze(hex);
                printf("Press any key to continue...\n");
                read_key(&pending_char);
                break;
                
            case 't':
            case 'T':
                // File type detection
                printf("File type: %s\n", hexed_detect_file_format(hex));
                printf("Press any key to continue...\n");
                read_key(&pending_char);
                break;
                
            case 'i':
            case 'I':
                // Data inspector
                hexed_display_inspector(hex);
                printf("Press any key to continue...\n");
                read_key(&pending_char);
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
                read_key(&pending_char);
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
                if (hex->readonly) {
                    snprintf(edit_status, sizeof(edit_status), "Read-only mode: editing disabled");
                    break;
                }
                edit_mode = true;
                edit_len = 0;
                edit_buffer[0] = '\0';
                snprintf(edit_status, sizeof(edit_status),
                         "Edit mode active. Type hex digits, Enter writes byte, ESC exits.");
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