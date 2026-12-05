/**
 * @file zsdk_lua_zeeboid.c
 * @brief Lua bindings for zsdk_c_zeeboid (console Zeeboids database and baked head loaders).
 */

#include "zsdk_lua.h"
#include "zsdk_lua_internal.h"
#include "zsdk/c/zsdk_c_zeeboid.h"

#define ZSDK_LUA_ZEEBOID_DB_MT "zsdk.ZeeboidDb"
#define ZSDK_LUA_ZEEBOID_PARTS_MT "zsdk.ZeeboidParts"
/* Defined by zsdk_lua_fs.c; the userdata layout is { zsdk_fs_t* ptr; }. */
#define ZSDK_LUA_FS_MT         "zsdk.FileSystem"

typedef struct { zsdk_zeeboid_db_t* ptr; } zsdk_lua_zeeboid_db_ud;
typedef struct { zsdk_zeeboid_parts_t* ptr; } zsdk_lua_zeeboid_parts_ud;
typedef struct { zsdk_fs_t* ptr; } zsdk_lua_zeeboid_fs_ud;

static zsdk_zeeboid_db_t* check_db(lua_State* L, int idx) {
    return ((zsdk_lua_zeeboid_db_ud*)luaL_checkudata(L, idx, ZSDK_LUA_ZEEBOID_DB_MT))->ptr;
}
static zsdk_zeeboid_parts_t* check_parts(lua_State* L, int idx) {
    return ((zsdk_lua_zeeboid_parts_ud*)luaL_checkudata(L, idx, ZSDK_LUA_ZEEBOID_PARTS_MT))->ptr;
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

/* Pushes positions {x,y,z,...} and uvs {u,v,...}. */
static void push_vertices(lua_State* L, const zsdk_zeeboid_vertex_t* verts, uint32_t nv) {
    uint32_t i;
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
}

/* Pushes {i0, i1, ...} (0-based vertex indices). */
static void push_indices(lua_State* L, const uint16_t* idx, uint32_t ni) {
    uint32_t i;
    lua_createtable(L, (int)ni, 0);
    for (i = 0; i < ni; ++i) {
        lua_pushinteger(L, (lua_Integer)idx[i]); lua_rawseti(L, -2, (int)(i + 1));
    }
}

/* Pushes RGB565 pixels as a little-endian byte string. */
static void push_pixels(lua_State* L, const uint16_t* px, uint32_t n) {
    luaL_Buffer b;
    uint32_t i;
    luaL_buffinit(L, &b);
    for (i = 0; i < n; ++i) {
        luaL_addchar(&b, (char)(px[i] & 0xffu));
        luaL_addchar(&b, (char)(px[i] >> 8));
    }
    luaL_pushresult(&b);
}

static int push_error(lua_State* L, zsdk_result_t r) {
    lua_pushnil(L);
    lua_pushinteger(L, (lua_Integer)r);
    return 2;
}

/* zeeboid.parse_head(data) -> positions {x,y,z,...}, uvs {u,v,...}, indices {0-based} | nil, code */
static int l_parse_head(lua_State* L) {
    size_t len = 0;
    const char* data = luaL_checklstring(L, 1, &len);
    /* Scratch buffers as userdata, collected by the GC. */
    zsdk_zeeboid_vertex_t* verts = (zsdk_zeeboid_vertex_t*)lua_newuserdata(
        L, sizeof(zsdk_zeeboid_vertex_t) * ZSDK_ZEEBOID_HEAD_MAX_VERTS);
    uint16_t* idx = (uint16_t*)lua_newuserdata(L, sizeof(uint16_t) * ZSDK_ZEEBOID_HEAD_MAX_IDX);
    uint32_t nv = 0, ni = 0;
    zsdk_result_t r = zsdk_zeeboid_parse_head(data, (uint32_t)len, verts, ZSDK_ZEEBOID_HEAD_MAX_VERTS,
                                              idx, ZSDK_ZEEBOID_HEAD_MAX_IDX, &nv, &ni);
    if (r != ZSDK_C_OK) return push_error(L, r);
    push_vertices(L, verts, nv);
    push_indices(L, idx, ni);
    return 3;
}

/* zeeboid.decode_face(data) -> width, height, pixels (RGB565 little-endian string, first row is v = 0) | nil, code */
static int l_decode_face(lua_State* L) {
    size_t len = 0;
    const char* data = luaL_checklstring(L, 1, &len);
    uint32_t max_px = (uint32_t)(len / 2u);
    uint16_t* px = (uint16_t*)lua_newuserdata(L, sizeof(uint16_t) * (max_px ? max_px : 1u));
    uint32_t w = 0, h = 0;
    zsdk_result_t r = zsdk_zeeboid_decode_face(data, (uint32_t)len, px, max_px, &w, &h);
    if (r != ZSDK_C_OK) return push_error(L, r);
    lua_pushinteger(L, (lua_Integer)w);
    lua_pushinteger(L, (lua_Integer)h);
    push_pixels(L, px, w * h);
    return 3;
}

/* ---- Avatar parts ---- */

static int l_parts_gc(lua_State* L) {
    zsdk_lua_zeeboid_parts_ud* ud = (zsdk_lua_zeeboid_parts_ud*)luaL_checkudata(L, 1, ZSDK_LUA_ZEEBOID_PARTS_MT);
    if (ud->ptr) { zsdk_zeeboid_parts_destroy(ud->ptr); ud->ptr = NULL; }
    return 0;
}

/* zeeboid.load_parts(fs [, dir]) -> parts | nil, code */
static int l_parts_load(lua_State* L) {
    zsdk_fs_t* fs = check_fs_arg(L, 1);
    const char* dir = luaL_optstring(L, 2, NULL);
    zsdk_zeeboid_parts_t* parts = zsdk_zeeboid_parts_create();
    zsdk_result_t r;
    zsdk_lua_zeeboid_parts_ud* ud;
    if (!parts) return luaL_error(L, "zsdk.zeeboid.load_parts: out of memory");
    r = zsdk_zeeboid_parts_load(parts, fs, dir);
    if (r != ZSDK_C_OK) {
        zsdk_zeeboid_parts_destroy(parts);
        return push_error(L, r);
    }
    ud = (zsdk_lua_zeeboid_parts_ud*)lua_newuserdata(L, sizeof(*ud));
    ud->ptr = parts;
    luaL_getmetatable(L, ZSDK_LUA_ZEEBOID_PARTS_MT);
    lua_setmetatable(L, -2);
    return 1;
}

/* parts:count(kind) */
static int l_parts_count(lua_State* L) {
    lua_pushinteger(L, (lua_Integer)zsdk_zeeboid_parts_count(
        check_parts(L, 1), (zsdk_zeeboid_part_kind_t)luaL_checkinteger(L, 2)));
    return 1;
}

/* parts:unpack(kind, index) -> positions, uvs, indices | nil, code */
static int l_parts_unpack(lua_State* L) {
    zsdk_zeeboid_parts_t* parts = check_parts(L, 1);
    zsdk_zeeboid_part_kind_t kind = (zsdk_zeeboid_part_kind_t)luaL_checkinteger(L, 2);
    uint32_t index = (uint32_t)luaL_checkinteger(L, 3);
    zsdk_zeeboid_vertex_t* verts = (zsdk_zeeboid_vertex_t*)lua_newuserdata(
        L, sizeof(zsdk_zeeboid_vertex_t) * ZSDK_ZEEBOID_HEAD_MAX_VERTS);
    uint16_t* idx = (uint16_t*)lua_newuserdata(L, sizeof(uint16_t) * ZSDK_ZEEBOID_HEAD_MAX_IDX);
    uint32_t nv = 0, ni = 0;
    zsdk_result_t r = zsdk_zeeboid_parts_unpack(parts, kind, index, verts, ZSDK_ZEEBOID_HEAD_MAX_VERTS,
                                                idx, ZSDK_ZEEBOID_HEAD_MAX_IDX, &nv, &ni);
    if (r != ZSDK_C_OK) return push_error(L, r);
    push_vertices(L, verts, nv);
    push_indices(L, idx, ni);
    return 3;
}

/* parts:body_info(female) -> vertices, indices, animations | nil, code */
static int l_parts_body_info(lua_State* L) {
    uint32_t nv = 0, ni = 0, na = 0;
    zsdk_result_t r = zsdk_zeeboid_parts_body_info(check_parts(L, 1), lua_toboolean(L, 2), &nv, &ni, &na);
    if (r != ZSDK_C_OK) return push_error(L, r);
    lua_pushinteger(L, (lua_Integer)nv);
    lua_pushinteger(L, (lua_Integer)ni);
    lua_pushinteger(L, (lua_Integer)na);
    return 3;
}

/* parts:body_indices(female) -> indices | nil, code */
static int l_parts_body_indices(lua_State* L) {
    zsdk_zeeboid_parts_t* parts = check_parts(L, 1);
    int female = lua_toboolean(L, 2);
    uint32_t nv = 0, ni = 0, na = 0;
    uint16_t* idx;
    zsdk_result_t r = zsdk_zeeboid_parts_body_info(parts, female, &nv, &ni, &na);
    if (r != ZSDK_C_OK) return push_error(L, r);
    idx = (uint16_t*)lua_newuserdata(L, sizeof(uint16_t) * (ni ? ni : 1u));
    r = zsdk_zeeboid_parts_body_indices(parts, female, idx, ni);
    if (r != ZSDK_C_OK) return push_error(L, r);
    push_indices(L, idx, ni);
    return 1;
}

/* parts:anim_info(female, anim) -> frames, frame_ms | nil, code */
static int l_parts_anim_info(lua_State* L) {
    uint32_t frames = 0, ms = 0;
    zsdk_result_t r = zsdk_zeeboid_parts_anim_info(check_parts(L, 1), lua_toboolean(L, 2),
                                                   (uint32_t)luaL_checkinteger(L, 3), &frames, &ms);
    if (r != ZSDK_C_OK) return push_error(L, r);
    lua_pushinteger(L, (lua_Integer)frames);
    lua_pushinteger(L, (lua_Integer)ms);
    return 2;
}

static void push_pose(lua_State* L, const zsdk_zeeboid_head_pose_t* p) {
    int k;
    lua_createtable(L, 0, 2);
    lua_createtable(L, 3, 0);
    for (k = 0; k < 3; ++k) { lua_pushnumber(L, p->pos[k]); lua_rawseti(L, -2, k + 1); }
    lua_setfield(L, -2, "pos");
    lua_createtable(L, 4, 0);
    for (k = 0; k < 4; ++k) { lua_pushnumber(L, p->quat[k]); lua_rawseti(L, -2, k + 1); }
    lua_setfield(L, -2, "quat");
}

/* parts:body_frame(female, anim, time_ms) -> positions, uvs, pose {pos, quat} | nil, code */
static int l_parts_body_frame(lua_State* L) {
    zsdk_zeeboid_parts_t* parts = check_parts(L, 1);
    int female = lua_toboolean(L, 2);
    uint32_t anim = (uint32_t)luaL_checkinteger(L, 3);
    uint32_t time_ms = (uint32_t)luaL_checkinteger(L, 4);
    uint32_t nv = 0, ni = 0, na = 0;
    zsdk_zeeboid_vertex_t* verts;
    zsdk_zeeboid_head_pose_t pose;
    zsdk_result_t r = zsdk_zeeboid_parts_body_info(parts, female, &nv, &ni, &na);
    if (r != ZSDK_C_OK) return push_error(L, r);
    verts = (zsdk_zeeboid_vertex_t*)lua_newuserdata(L, sizeof(zsdk_zeeboid_vertex_t) * (nv ? nv : 1u));
    r = zsdk_zeeboid_parts_body_frame(parts, female, anim, time_ms, verts, nv, &pose);
    if (r != ZSDK_C_OK) return push_error(L, r);
    push_vertices(L, verts, nv);
    push_pose(L, &pose);
    return 3;
}

#define ZSDK_LUA_ZEEBOID_TEX_PIXELS (ZSDK_ZEEBOID_TEXTURE_SIDE * ZSDK_ZEEBOID_TEXTURE_SIDE)

/* parts:texture(fs, name) -> width, height, pixels | nil, code */
static int l_parts_texture(lua_State* L) {
    zsdk_zeeboid_parts_t* parts = check_parts(L, 1);
    zsdk_fs_t* fs = check_fs_arg(L, 2);
    const char* name = luaL_checkstring(L, 3);
    uint16_t* px = (uint16_t*)lua_newuserdata(L, sizeof(uint16_t) * ZSDK_LUA_ZEEBOID_TEX_PIXELS);
    uint32_t w = 0, h = 0;
    zsdk_result_t r = zsdk_zeeboid_parts_texture(parts, fs, name, px, ZSDK_LUA_ZEEBOID_TEX_PIXELS, &w, &h);
    if (r != ZSDK_C_OK) return push_error(L, r);
    lua_pushinteger(L, (lua_Integer)w);
    lua_pushinteger(L, (lua_Integer)h);
    push_pixels(L, px, w * h);
    return 3;
}

/* parts:uniform(fs, uniform) -> pixels (256x256) | nil, code */
static int l_parts_uniform(lua_State* L) {
    zsdk_zeeboid_parts_t* parts = check_parts(L, 1);
    zsdk_fs_t* fs = check_fs_arg(L, 2);
    uint8_t uniform = (uint8_t)luaL_checkinteger(L, 3);
    uint16_t* px = (uint16_t*)lua_newuserdata(L, sizeof(uint16_t) * ZSDK_LUA_ZEEBOID_TEX_PIXELS);
    zsdk_result_t r = zsdk_zeeboid_parts_uniform(parts, fs, uniform, px, ZSDK_LUA_ZEEBOID_TEX_PIXELS);
    if (r != ZSDK_C_OK) return push_error(L, r);
    push_pixels(L, px, ZSDK_LUA_ZEEBOID_TEX_PIXELS);
    return 1;
}

static const char* const kDescFields[12] = {
    "female", "head", "skin", "hair", "hair_color", "eyes",
    "eye_color", "brows", "brow_color", "mouth", "nose", "uniform"
};

static void desc_to_bytes(const zsdk_zeeboid_desc_t* d, uint8_t out[12]) {
    out[0] = d->female; out[1] = d->head; out[2] = d->skin; out[3] = d->hair;
    out[4] = d->hair_color; out[5] = d->eyes; out[6] = d->eye_color; out[7] = d->brows;
    out[8] = d->brow_color; out[9] = d->mouth; out[10] = d->nose; out[11] = d->uniform;
}

static void bytes_to_desc(const uint8_t b[12], zsdk_zeeboid_desc_t* d) {
    d->female = b[0]; d->head = b[1]; d->skin = b[2]; d->hair = b[3];
    d->hair_color = b[4]; d->eyes = b[5]; d->eye_color = b[6]; d->brows = b[7];
    d->brow_color = b[8]; d->mouth = b[9]; d->nose = b[10]; d->uniform = b[11];
}

static void push_desc(lua_State* L, const zsdk_zeeboid_desc_t* d) {
    uint8_t b[12];
    int k;
    desc_to_bytes(d, b);
    lua_createtable(L, 0, 12);
    for (k = 0; k < 12; ++k) {
        if (k == 0) lua_pushboolean(L, b[0] != 0);
        else lua_pushinteger(L, (lua_Integer)b[k]);
        lua_setfield(L, -2, kDescFields[k]);
    }
}

/* Reads a desc table at idx; missing fields come from the default avatar. */
static void check_desc(lua_State* L, int idx, zsdk_zeeboid_desc_t* d) {
    uint8_t b[12];
    int k;
    luaL_checktype(L, idx, LUA_TTABLE);
    zsdk_zeeboid_default_desc(d);
    desc_to_bytes(d, b);
    for (k = 0; k < 12; ++k) {
        lua_getfield(L, idx, kDescFields[k]);
        if (k == 0 && lua_isboolean(L, -1)) b[0] = (uint8_t)lua_toboolean(L, -1);
        else if (lua_isnumber(L, -1)) b[k] = (uint8_t)lua_tointeger(L, -1);
        lua_pop(L, 1);
    }
    bytes_to_desc(b, d);
}

/* parts:compose_face(fs, desc) -> pixels (256x256) | nil, code */
static int l_parts_compose_face(lua_State* L) {
    zsdk_zeeboid_parts_t* parts = check_parts(L, 1);
    zsdk_fs_t* fs = check_fs_arg(L, 2);
    zsdk_zeeboid_desc_t desc;
    uint16_t* px;
    zsdk_result_t r;
    check_desc(L, 3, &desc);
    px = (uint16_t*)lua_newuserdata(L, sizeof(uint16_t) * ZSDK_LUA_ZEEBOID_TEX_PIXELS);
    r = zsdk_zeeboid_parts_compose_face(parts, fs, &desc, px, ZSDK_LUA_ZEEBOID_TEX_PIXELS);
    if (r != ZSDK_C_OK) return push_error(L, r);
    push_pixels(L, px, ZSDK_LUA_ZEEBOID_TEX_PIXELS);
    return 1;
}

/* zeeboid.default_desc() -> desc table */
static int l_default_desc(lua_State* L) {
    zsdk_zeeboid_desc_t d;
    zsdk_zeeboid_default_desc(&d);
    push_desc(L, &d);
    return 1;
}

/* zeeboid.palette_color(i) / skin_color(i) -> r, g, b */
static int l_palette_color(lua_State* L) {
    uint8_t c[3];
    zsdk_zeeboid_palette_color((uint8_t)luaL_checkinteger(L, 1), c);
    lua_pushinteger(L, c[0]); lua_pushinteger(L, c[1]); lua_pushinteger(L, c[2]);
    return 3;
}
static int l_skin_color(lua_State* L) {
    uint8_t c[3];
    zsdk_zeeboid_skin_color((uint8_t)luaL_checkinteger(L, 1), c);
    lua_pushinteger(L, c[0]); lua_pushinteger(L, c[1]); lua_pushinteger(L, c[2]);
    return 3;
}

/* zeeboid.head_matrix(pose) -> {16 numbers, column-major} */
static int l_head_matrix(lua_State* L) {
    zsdk_zeeboid_head_pose_t pose;
    float m[16];
    int k;
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_getfield(L, 1, "pos");
    for (k = 0; k < 3; ++k) { lua_rawgeti(L, -1, k + 1); pose.pos[k] = (float)lua_tonumber(L, -1); lua_pop(L, 1); }
    lua_pop(L, 1);
    lua_getfield(L, 1, "quat");
    for (k = 0; k < 4; ++k) { lua_rawgeti(L, -1, k + 1); pose.quat[k] = (float)lua_tonumber(L, -1); lua_pop(L, 1); }
    lua_pop(L, 1);
    zsdk_zeeboid_head_matrix(&pose, m);
    lua_createtable(L, 16, 0);
    for (k = 0; k < 16; ++k) { lua_pushnumber(L, m[k]); lua_rawseti(L, -2, k + 1); }
    return 1;
}

/* zeeboid.halve_rgb565(pixels, side) -> pixels of side/2 x side/2 */
static int l_halve_rgb565(lua_State* L) {
    size_t len = 0;
    const char* src = luaL_checklstring(L, 1, &len);
    uint32_t side = (uint32_t)luaL_checkinteger(L, 2);
    uint32_t n = side * side, i;
    uint16_t* px;
    if (side < 2u || (size_t)n * 2u > len) return luaL_error(L, "zsdk.zeeboid.halve_rgb565: bad size");
    px = (uint16_t*)lua_newuserdata(L, sizeof(uint16_t) * n);
    for (i = 0; i < n; ++i) px[i] = (uint16_t)((uint8_t)src[2 * i] | ((uint8_t)src[2 * i + 1] << 8));
    zsdk_zeeboid_halve_rgb565(px, side);
    push_pixels(L, px, (side / 2u) * (side / 2u));
    return 1;
}

static const luaL_Reg kDbMethods[] = {
    { "load",  l_db_load  },
    { "count", l_db_count },
    { "get",   l_db_get   },
    { "path",  l_db_path  },
    { "__gc",  l_db_gc    },
    { NULL, NULL }
};

static const luaL_Reg kPartsMethods[] = {
    { "count",        l_parts_count        },
    { "unpack",       l_parts_unpack       },
    { "body_info",    l_parts_body_info    },
    { "body_indices", l_parts_body_indices },
    { "anim_info",    l_parts_anim_info    },
    { "body_frame",   l_parts_body_frame   },
    { "texture",      l_parts_texture      },
    { "uniform",      l_parts_uniform      },
    { "compose_face", l_parts_compose_face },
    { "__gc",         l_parts_gc           },
    { NULL, NULL }
};

static const luaL_Reg kZeeboidModule[] = {
    { "new_db",        l_db_new        },
    { "parse_head",    l_parse_head    },
    { "decode_face",   l_decode_face   },
    { "load_parts",    l_parts_load    },
    { "default_desc",  l_default_desc  },
    { "palette_color", l_palette_color },
    { "skin_color",    l_skin_color    },
    { "head_matrix",   l_head_matrix   },
    { "halve_rgb565",  l_halve_rgb565  },
    { NULL, NULL }
};

int luaopen_zsdk_zeeboid(lua_State* L) {
    if (luaL_newmetatable(L, ZSDK_LUA_ZEEBOID_DB_MT)) {
        lua_pushvalue(L, -1);
        lua_setfield(L, -2, "__index");
        zsdk_lua_register_funcs(L, kDbMethods);
    }
    lua_pop(L, 1);
    if (luaL_newmetatable(L, ZSDK_LUA_ZEEBOID_PARTS_MT)) {
        lua_pushvalue(L, -1);
        lua_setfield(L, -2, "__index");
        zsdk_lua_register_funcs(L, kPartsMethods);
    }
    lua_pop(L, 1);

    lua_newtable(L);
    zsdk_lua_register_funcs(L, kZeeboidModule);
    /* Part kinds for parts:count / parts:unpack. */
    lua_pushinteger(L, ZSDK_ZEEBOID_PART_HEAD);     lua_setfield(L, -2, "PART_HEAD");
    lua_pushinteger(L, ZSDK_ZEEBOID_PART_NOSE);     lua_setfield(L, -2, "PART_NOSE");
    lua_pushinteger(L, ZSDK_ZEEBOID_PART_HAIR);     lua_setfield(L, -2, "PART_HAIR");
    lua_pushinteger(L, ZSDK_ZEEBOID_PART_BEARD);    lua_setfield(L, -2, "PART_BEARD");
    lua_pushinteger(L, ZSDK_ZEEBOID_PART_MUSTACHE); lua_setfield(L, -2, "PART_MUSTACHE");
    lua_pushinteger(L, ZSDK_ZEEBOID_PART_GLASSES);  lua_setfield(L, -2, "PART_GLASSES");
    return 1;
}
