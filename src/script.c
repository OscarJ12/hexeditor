#include "../include/hexed.h"
#include <stdio.h>
#ifdef HAVE_LUA
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

// Minimal API: print, read_byte, write_byte
static int l_hexed_print(lua_State *L) {
    const char *msg = luaL_checkstring(L, 1);
    printf("[LUA] %s\n", msg);
    return 0;
}

static int l_hexed_read_byte(lua_State *L) {
    hexed_t *hex = (hexed_t*)lua_touserdata(L, lua_upvalueindex(1));
    size_t offset = (size_t)luaL_checkinteger(L, 1);
    unsigned char value = hexed_read_byte(hex, offset);
    lua_pushinteger(L, value);
    return 1;
}

static int l_hexed_write_byte(lua_State *L) {
    hexed_t *hex = (hexed_t*)lua_touserdata(L, lua_upvalueindex(1));
    size_t offset = (size_t)luaL_checkinteger(L, 1);
    unsigned char value = (unsigned char)luaL_checkinteger(L, 2);
    int result = hexed_write_byte_safe(hex, offset, value);
    lua_pushboolean(L, result == 0);
    return 1;
}

int script_execute(const char *script) {
    extern hexed_t *g_hexed_instance;
    if (!g_hexed_instance) {
        printf("No hexed instance available for scripting\n");
        return -1;
    }
    lua_State *L = luaL_newstate();
    luaL_openlibs(L);
    // Register API
    lua_pushlightuserdata(L, g_hexed_instance);
    lua_pushcclosure(L, l_hexed_read_byte, 1);
    lua_setglobal(L, "read_byte");
    lua_pushlightuserdata(L, g_hexed_instance);
    lua_pushcclosure(L, l_hexed_write_byte, 1);
    lua_setglobal(L, "write_byte");
    lua_register(L, "print", l_hexed_print);
    // Run script
    int status = luaL_dofile(L, script);
    if (status != LUA_OK) {
        fprintf(stderr, "Lua error: %s\n", lua_tostring(L, -1));
        lua_pop(L, 1);
    }
    lua_close(L);
    return status == LUA_OK ? 0 : -1;
}
#else
int script_execute(const char *script) {
    printf("Scripting not available (Lua not found)\n");
    return -1;
}
#endif