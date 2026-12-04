/**
 * @file zsdk_lua_zeeboid.c
 * @brief Lua bindings for zsdk_c_zeeboid (console Zeeboids database and baked head loaders).
 */

#include "zsdk_lua.h"
#include "zsdk_lua_internal.h"
#include "zsdk/c/zsdk_c_zeeboid.h"

#define ZSDK_LUA_ZEEBOID_DB_MT "zsdk.ZeeboidDb"
/* Defined by zsdk_lua_fs.c; the userdata layout is { zsdk_fs_t* ptr; }. */
#define ZSDK_LUA_FS_MT         "zsdk.FileSystem"

typedef struct { zsdk_zeeboid_db_t* ptr; } zsdk_lua_zeeboid_db_ud;
typedef struct { zsdk_fs_t* ptr; } zsdk_lua_zeeboid_fs_ud;

static zsdk_zeeboid_db_t* check_db(lua_State* L, int idx) {
    return ((zsdk_lua_zeeboid_db_ud*)luaL_checkudata(L, idx, ZSDK_LUA_ZEEBOID_DB_MT))->ptr;
}
static zsdk_fs_t* check_fs_arg(lua_State* L, int idx) {
    return ((zsdk_lua_zeeboid_fs_ud*)luaL_checkudata(L, idx, ZSDK_LUA_FS_MT))->ptr;
}

static int l_db_gc(lua_State* L) {
    zsdk_lua_zeeboid_db_ud* ud = (zsdk_lua_zeeboid_db_ud*)luaL_checkudata(L, 1, ZSDK_LUA_ZEEBOID_DB_MT);
    if (ud->ptr) { zsdk_zeeboid_db_destroy(ud->ptr); ud->ptr = NULL; }
    return 0;
}

static int l_db_new(lua_State* L) {
    zsdk_zeeboid_db_t* db = zsdk_zeeboid_db_create();
    if (!db) return luaL_error(L, "zsdk.zeeboid.new_db: out of memory");
    zsdk_lua_zeeboid_db_ud* ud = (zsdk_lua_zeeboid_db_ud*)lua_newuserdata(L, sizeof(*ud));
    ud->ptr = db;
    luaL_getmetatable(L, ZSDK_LUA_ZEEBOID_DB_MT);
    lua_setmetatable(L, -2);
    return 1;
}

/* db:load(fs [, base_dir]) -> result code */
static int l_db_load(lua_State* L) {
    zsdk_zeeboid_db_t* db = check_db(L, 1);
    zsdk_fs_t* fs = check_fs_arg(L, 2);
    zsdk_result_t r = lua_isnoneornil(L, 3)
        ? zsdk_zeeboid_db_load(db, fs)
        : zsdk_zeeboid_db_load_from(db, fs, luaL_checkstring(L, 3));
    lua_pushinteger(L, (lua_Integer)r);
    return 1;
}

static int l_db_count(lua_State* L) {
    lua_pushinteger(L, (lua_Integer)zsdk_zeeboid_db_count(check_db(L, 1)));
    return 1;
}

/* db:get(index) -> { slot, folder, uniform_id, female, lid, nickname } or nil (index is 0-based) */
static int l_db_get(lua_State* L) {
    zsdk_zeeboid_entry_t e;
    if (zsdk_zeeboid_db_get(check_db(L, 1), (uint32_t)luaL_checkinteger(L, 2), &e) != ZSDK_C_OK) {
        lua_pushnil(L);
        return 1;
    }
    lua_newtable(L);
    lua_pushinteger(L, (lua_Integer)e.slot);       lua_setfield(L, -2, "slot");
    lua_pushinteger(L, (lua_Integer)e.folder);     lua_setfield(L, -2, "folder");
    lua_pushinteger(L, (lua_Integer)e.uniform_id); lua_setfield(L, -2, "uniform_id");
    lua_pushboolean(L, e.female != 0);             lua_setfield(L, -2, "female");
    lua_pushinteger(L, (lua_Integer)e.lid);        lua_setfield(L, -2, "lid");
    lua_pushstring(L, e.nickname);                 lua_setfield(L, -2, "nickname");
    return 1;
}

/* db:path(index, file_name) -> string or nil */
static int l_db_path(lua_State* L) {
    char path[ZSDK_ZEEBOID_PATH_LEN];
    if (zsdk_zeeboid_db_path(check_db(L, 1), (uint32_t)luaL_checkinteger(L, 2), luaL_checkstring(L, 3),
                             path, (uint32_t)sizeof(path)) != ZSDK_C_OK) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushstring(L, path);
    return 1;
}

/* zeeboid.parse_head(data) -> positions {x,y,z,...}, uvs {u,v,...}, indices {0-based} | nil, code */
static int l_parse_head(lua_State* L) {
    size_t len = 0;
    const char* data = luaL_checklstring(L, 1, &len);
    /* Scratch buffers as userdata (stack slots 2 and 3), collected by the GC. */
    zsdk_zeeboid_head_vertex_t* verts = (zsdk_zeeboid_head_vertex_t*)lua_newuserdata(
        L, sizeof(zsdk_zeeboid_head_vertex_t) * ZSDK_ZEEBOID_HEAD_MAX_VERTS);
    uint16_t* idx = (uint16_t*)lua_newuserdata(L, sizeof(uint16_t) * ZSDK_ZEEBOID_HEAD_MAX_IDX);
    uint32_t nv = 0, ni = 0, i;
    zsdk_result_t r = zsdk_zeeboid_parse_head(data, (uint32_t)len, verts, ZSDK_ZEEBOID_HEAD_MAX_VERTS,
                                              idx, ZSDK_ZEEBOID_HEAD_MAX_IDX, &nv, &ni);
    if (r != ZSDK_C_OK) {
        lua_pushnil(L);
        lua_pushinteger(L, (lua_Integer)r);
        return 2;
    }
    lua_createtable(L, (int)(nv * 3), 0);
    for (i = 0; i < nv; ++i) {
        lua_pushnumber(L, verts[i].x); lua_rawseti(L, -2, (int)(i * 3 + 1));
        lua_pushnumber(L, verts[i].y); lua_rawseti(L, -2, (int)(i * 3 + 2));
        lua_pushnumber(L, verts[i].z); lua_rawseti(L, -2, (int)(i * 3 + 3));
    }
    lua_createtable(L, (int)(nv * 2), 0);
    for (i = 0; i < nv; ++i) {
        lua_pushnumber(L, verts[i].u); lua_rawseti(L, -2, (int)(i * 2 + 1));
        lua_pushnumber(L, verts[i].v); lua_rawseti(L, -2, (int)(i * 2 + 2));
    }
    lua_createtable(L, (int)ni, 0);
    for (i = 0; i < ni; ++i) {
        lua_pushinteger(L, (lua_Integer)idx[i]); lua_rawseti(L, -2, (int)(i + 1));
    }
    lua_remove(L, 2);
    lua_remove(L, 2);
    return 3;
}

/* zeeboid.decode_face(data) -> width, height, pixels (RGB565 little-endian string, first row is v = 0) | nil, code */
static int l_decode_face(lua_State* L) {
    size_t len = 0;
    const char* data = luaL_checklstring(L, 1, &len);
    uint32_t max_px = (uint32_t)(len / 2u);
    uint16_t* px = (uint16_t*)lua_newuserdata(L, sizeof(uint16_t) * (max_px ? max_px : 1u));
    uint32_t w = 0, h = 0, i;
    zsdk_result_t r = zsdk_zeeboid_decode_face(data, (uint32_t)len, px, max_px, &w, &h);
    if (r != ZSDK_C_OK) {
        lua_pushnil(L);
        lua_pushinteger(L, (lua_Integer)r);
        return 2;
    }
    lua_pushinteger(L, (lua_Integer)w);
    lua_pushinteger(L, (lua_Integer)h);
    {
        luaL_Buffer b;
        luaL_buffinit(L, &b);
        for (i = 0; i < w * h; ++i) {
            luaL_addchar(&b, (char)(px[i] & 0xffu));
            luaL_addchar(&b, (char)(px[i] >> 8));
        }
        luaL_pushresult(&b);
    }
    return 3;
}

static const luaL_Reg kDbMethods[] = {
    { "load",  l_db_load  },
    { "count", l_db_count },
    { "get",   l_db_get   },
    { "path",  l_db_path  },
    { "__gc",  l_db_gc    },
    { NULL, NULL }
};

static const luaL_Reg kZeeboidModule[] = {
    { "new_db",      l_db_new      },
    { "parse_head",  l_parse_head  },
    { "decode_face", l_decode_face },
    { NULL, NULL }
};

int luaopen_zsdk_zeeboid(lua_State* L) {
    if (luaL_newmetatable(L, ZSDK_LUA_ZEEBOID_DB_MT)) {
        lua_pushvalue(L, -1);
        lua_setfield(L, -2, "__index");
        zsdk_lua_register_funcs(L, kDbMethods);
    }
    lua_pop(L, 1);

    lua_newtable(L);
    zsdk_lua_register_funcs(L, kZeeboidModule);
    return 1;
}
