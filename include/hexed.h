#ifndef HEXED_H
#define HEXED_H

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <sys/mman.h>
#include <sys/stat.h>

#ifdef HAVE_NCURSES
#include <ncurses.h>
#endif
#ifdef HAVE_PCRE
#include <pcre.h>
#endif

#define HEXED_MAX_PATH 4096
#define HEXED_UNDO_DEPTH 64
#define HEXED_MAX_SEARCH_RESULTS 1000
#define HEXED_DEFAULT_BYTES_PER_ROW 16
#define HEXED_MAX_UNDO_DATA 1024
#define HEXED_MAX_BOOKMARKS 100
#define HEXED_MMAP_THRESHOLD (1024 * 1024) // Use mmap for files > 1MB
#define HEXED_MAX_BUFFER_SIZE (64 * 1024 * 1024) // 64MB max buffer

// Memory management mode
typedef enum {
    HEXED_MEM_BUFFER,  // Small files in memory buffer
    HEXED_MEM_MMAP,    // Large files with memory mapping
    HEXED_MEM_STREAM   // Very large files with streaming
} hexed_mem_mode_t;

// Memory-mapped file data
typedef struct {
    void *data;
    size_t size;
    int fd;
    bool writable;
} hexed_mmap_t;

// Operation types for undo/redo
typedef enum {
    HEXED_OP_BYTE_EDIT,
    HEXED_OP_INSERT,
    HEXED_OP_DELETE,
    HEXED_OP_FILL,
    HEXED_OP_MULTI_EDIT
} hexed_op_type_t;

// Enhanced undo/redo entry
typedef struct {
    hexed_op_type_t type;
    size_t offset;
    size_t length;
    unsigned char old_data[HEXED_MAX_UNDO_DATA];
    unsigned char new_data[HEXED_MAX_UNDO_DATA];
    char description[64];
} undo_entry_t;

// Search result
typedef struct {
    size_t offset;
    size_t length;
} search_result_t;

// Display settings
typedef struct {
    int bytes_per_row;
    bool show_ascii;
    bool show_address;
    bool color_enabled;
    size_t start_offset;
    size_t visible_lines;
} display_settings_t;

// Bookmark/Annotation
typedef struct {
    size_t offset;
    size_t length;
    char description[256];
    char color[16];
} hexed_bookmark_t;

// Editor state
typedef struct {
    FILE *file;
    char filename[HEXED_MAX_PATH];
    size_t filesize;
    size_t offset;
    size_t cursor_pos;
    bool readonly;
    bool modified;
    
    // Memory management
    hexed_mem_mode_t mem_mode;
    hexed_mmap_t mmap;
    unsigned char *buffer;
    size_t buffer_size;
    
    // Undo/Redo
    undo_entry_t undo_stack[HEXED_UNDO_DEPTH];
    int undo_count;
    int redo_count;
    
    // Search
    search_result_t search_results[HEXED_MAX_SEARCH_RESULTS];
    int search_result_count;
    int current_search_result;
    
    // Bookmarks
    hexed_bookmark_t bookmarks[HEXED_MAX_BOOKMARKS];
    int bookmark_count;
    
    // Display
    display_settings_t display;
    
    // Selection and clipboard
    size_t selection_start;
    size_t selection_end;
    bool has_selection;
    bool selection_mode;
    unsigned char *clipboard;
    size_t clipboard_size;
} hexed_t;

// Template/structure system
#define HEXED_MAX_TEMPLATE_FIELDS 64

typedef enum {
    HEXED_FIELD_UINT8,
    HEXED_FIELD_UINT16,
    HEXED_FIELD_UINT32,
    HEXED_FIELD_BYTES,
    HEXED_FIELD_STRING,
    HEXED_FIELD_UNKNOWN
} hexed_field_type_t;

typedef struct {
    char name[64];
    hexed_field_type_t type;
    size_t offset;
    size_t size; // For arrays/strings/bytes
    union {
        uint32_t u32;
        uint16_t u16;
        uint8_t u8;
        char str[64];
        unsigned char bytes[32];
    } value;
} hexed_template_field_t;

typedef struct {
    char name[64];
    int field_count;
    hexed_template_field_t fields[HEXED_MAX_TEMPLATE_FIELDS];
} hexed_template_t;

// Data inspector types
typedef enum {
    HEXED_INSPECT_UINT8,
    HEXED_INSPECT_UINT16,
    HEXED_INSPECT_UINT32,
    HEXED_INSPECT_INT8,
    HEXED_INSPECT_INT16,
    HEXED_INSPECT_INT32,
    HEXED_INSPECT_FLOAT,
    HEXED_INSPECT_DOUBLE,
    HEXED_INSPECT_STRING,
    HEXED_INSPECT_HEX
} hexed_inspect_type_t;

typedef struct {
    hexed_inspect_type_t type;
    size_t offset;
    size_t length;
    union {
        uint8_t u8;
        uint16_t u16;
        uint32_t u32;
        int8_t i8;
        int16_t i16;
        int32_t i32;
        float f32;
        double f64;
        char str[32];
        unsigned char hex[16];
    } value;
} hexed_inspect_result_t;

// Function prototypes
int hexed_open(hexed_t *hex, const char *filename, bool readonly);
void hexed_close(hexed_t *hex);
void hexed_display(hexed_t *hex);
int hexed_edit(hexed_t *hex);
int hexed_search(hexed_t *hex, const char *pattern);
int hexed_analyze(hexed_t *hex);
int hexed_apply_template(hexed_t *hex, const char *template_file);
int script_execute(const char *script);

// Navigation functions
void hexed_goto_offset(hexed_t *hex, size_t offset);
void hexed_next_offset(hexed_t *hex);
void hexed_prev_offset(hexed_t *hex);
void hexed_page_up(hexed_t *hex);
void hexed_page_down(hexed_t *hex);

// Editing functions
int hexed_write_byte(hexed_t *hex, size_t offset, unsigned char value);
int hexed_insert_bytes(hexed_t *hex, size_t offset, const unsigned char *data, size_t length);
int hexed_delete_bytes(hexed_t *hex, size_t offset, size_t length);
int hexed_fill_range(hexed_t *hex, size_t start, size_t end, unsigned char value);

// Undo/Redo functions
void hexed_undo(hexed_t *hex);
void hexed_redo(hexed_t *hex);
void hexed_add_undo_entry(hexed_t *hex, size_t offset, unsigned char old_value, unsigned char new_value);
void hexed_add_multi_undo_entry(hexed_t *hex, hexed_op_type_t type, size_t offset, size_t length, 
                                const unsigned char *old_data, const unsigned char *new_data, 
                                const char *description);

// Search functions
int hexed_search_hex(hexed_t *hex, const char *hex_pattern);
int hexed_search_ascii(hexed_t *hex, const char *ascii_pattern);
#ifdef HAVE_PCRE
int hexed_search_regex(hexed_t *hex, const char *regex_pattern);
#endif

// Utility functions
void hexed_init(hexed_t *hex);
void hexed_cleanup(hexed_t *hex);
unsigned char hexed_read_byte(hexed_t *hex, size_t offset);
int hexed_write_byte_safe(hexed_t *hex, size_t offset, unsigned char value);
void hexed_backup_file(hexed_t *hex);
void hexed_restore_file(hexed_t *hex);

// Memory management functions
int hexed_init_memory(hexed_t *hex);
void hexed_cleanup_memory(hexed_t *hex);
unsigned char *hexed_get_data_ptr(hexed_t *hex, size_t offset, size_t length);

// Selection and clipboard functions
void hexed_start_selection(hexed_t *hex);
void hexed_end_selection(hexed_t *hex);
void hexed_copy_selection(hexed_t *hex);
void hexed_paste_clipboard(hexed_t *hex);
void hexed_delete_selection(hexed_t *hex);

// Find and replace functions
int hexed_find_next(hexed_t *hex, const char *pattern);
int hexed_replace(hexed_t *hex, const char *find_pattern, const char *replace_pattern);
int hexed_replace_all(hexed_t *hex, const char *find_pattern, const char *replace_pattern);

// File format detection
const char *hexed_detect_file_format(hexed_t *hex);

// Data inspector functions
void hexed_inspect_data(hexed_t *hex, size_t offset, hexed_inspect_result_t *result);
void hexed_display_inspector(hexed_t *hex);

// Template API
void hexed_display_template(hexed_t *hex, const hexed_template_t *tmpl);

// Bookmark functions
void hexed_add_bookmark(hexed_t *hex, size_t offset, size_t length, const char *description);
void hexed_remove_bookmark(hexed_t *hex, int index);
void hexed_list_bookmarks(hexed_t *hex);
bool hexed_is_bookmarked(hexed_t *hex, size_t offset);

#endif // HEXED_H