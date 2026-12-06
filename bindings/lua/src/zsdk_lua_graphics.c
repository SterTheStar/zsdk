/**
 * @file zsdk_lua_graphics.c
 * @brief Complete Lua bindings for zsdk_c_graphics (GLContext, Texture, MeshBuffer, SpriteBatch2D, Frustum, Renderer).
 */

#include "zsdk_lua.h"
#include "zsdk_lua_internal.h"
#include "zsdk/c/zsdk_c_graphics.h"

#define ZSDK_LUA_GL_MT      "zsdk.GLContext"
#define ZSDK_LUA_TEX_MT     "zsdk.Texture"
#define ZSDK_LUA_MESH_MT    "zsdk.MeshBuffer"
#define ZSDK_LUA_BATCH_MT   "zsdk.SpriteBatch2D"
#define ZSDK_LUA_FRUSTUM_MT "zsdk.Frustum"

typedef struct { zsdk_gl_context_t*  ptr; } zsdk_lua_gl_ud;
typedef struct { zsdk_texture_t*     ptr; } zsdk_lua_tex_ud;
typedef struct { zsdk_mesh_buffer_t* ptr; } zsdk_lua_mesh_ud;
typedef struct { zsdk_sprite_batch_t*ptr; } zsdk_lua_batch_ud;
typedef struct { zsdk_frustum_t*     ptr; } zsdk_lua_frustum_ud;

static zsdk_gl_context_t*  check_gl(lua_State* L, int i)      { return ((zsdk_lua_gl_ud*)luaL_checkudata(L, i, ZSDK_LUA_GL_MT))->ptr; }
static zsdk_texture_t*     check_tex(lua_State* L, int i)     { return ((zsdk_lua_tex_ud*)luaL_checkudata(L, i, ZSDK_LUA_TEX_MT))->ptr; }
static zsdk_mesh_buffer_t* check_mesh(lua_State* L, int i)    { return ((zsdk_lua_mesh_ud*)luaL_checkudata(L, i, ZSDK_LUA_MESH_MT))->ptr; }
static zsdk_sprite_batch_t*check_batch(lua_State* L, int i)   { return ((zsdk_lua_batch_ud*)luaL_checkudata(L, i, ZSDK_LUA_BATCH_MT))->ptr; }
static zsdk_frustum_t*     check_frustum(lua_State* L, int i) { return ((zsdk_lua_frustum_ud*)luaL_checkudata(L, i, ZSDK_LUA_FRUSTUM_MT))->ptr; }

/* GLContext */
static int l_gl_gc(lua_State* L) {
    zsdk_lua_gl_ud* ud = (zsdk_lua_gl_ud*)luaL_checkudata(L, 1, ZSDK_LUA_GL_MT);
    if (ud->ptr) { zsdk_gl_shutdown(ud->ptr); zsdk_gl_destroy(ud->ptr); ud->ptr = NULL; }
    return 0;
}
static int l_gl_new(lua_State* L) {
    void* ctx = lua_touserdata(L, 1);
    zsdk_gl_context_t* gl = zsdk_gl_create();
    if (!gl) return luaL_error(L, "zsdk.graphics.new_gl: out of memory");
    if (ctx && zsdk_gl_init(gl, ctx, NULL) != ZSDK_C_OK) { zsdk_gl_destroy(gl); return luaL_error(L, "init failed"); }
    zsdk_lua_gl_ud* ud = (zsdk_lua_gl_ud*)lua_newuserdata(L, sizeof(*ud));
    ud->ptr = gl;
    luaL_getmetatable(L, ZSDK_LUA_GL_MT);
    lua_setmetatable(L, -2);
    return 1;
}
static int l_gl_make_current(lua_State* L)      { lua_pushinteger(L, (lua_Integer)zsdk_gl_make_current(check_gl(L, 1))); return 1; }
static int l_gl_has_extension(lua_State* L)    { lua_pushboolean(L, zsdk_gl_has_extension(check_gl(L, 1), luaL_checkstring(L, 2))); return 1; }
static int l_gl_swap_buffers(lua_State* L)      { lua_pushinteger(L, (lua_Integer)zsdk_gl_swap_buffers(check_gl(L, 1))); return 1; }
static int l_gl_set_swap_interval(lua_State* L) { lua_pushinteger(L, (lua_Integer)zsdk_gl_set_swap_interval(check_gl(L, 1), (int32_t)luaL_checkinteger(L, 2))); return 1; }
static int l_gl_size(lua_State* L)              { zsdk_gl_context_t* g = check_gl(L, 1); lua_pushinteger(L, zsdk_gl_get_width(g)); lua_pushinteger(L, zsdk_gl_get_height(g)); return 2; }

/* Texture */
static int l_tex_gc(lua_State* L) {
    zsdk_lua_tex_ud* ud = (zsdk_lua_tex_ud*)luaL_checkudata(L, 1, ZSDK_LUA_TEX_MT);
    if (ud->ptr) { zsdk_texture_release(ud->ptr); zsdk_texture_destroy(ud->ptr); ud->ptr = NULL; }
    return 0;
}
static int l_tex_new(lua_State* L) {
    zsdk_texture_t* tex = zsdk_texture_create();
    if (!tex) return luaL_error(L, "zsdk.graphics.new_texture: out of memory");
    zsdk_lua_tex_ud* ud = (zsdk_lua_tex_ud*)lua_newuserdata(L, sizeof(*ud));
    ud->ptr = tex;
    luaL_getmetatable(L, ZSDK_LUA_TEX_MT);
    lua_setmetatable(L, -2);
    return 1;
}
static int l_tex_init_2d(lua_State* L) {
    size_t len = 0;
    uint16_t w = (uint16_t)luaL_checkinteger(L, 2);
    uint16_t h = (uint16_t)luaL_checkinteger(L, 3);
    zsdk_tex_format_t fmt = (zsdk_tex_format_t)luaL_checkinteger(L, 4);
    const char* px = lua_isnil(L, 5) ? NULL : luaL_checklstring(L, 5, &len);
    zsdk_tex_filter_t flt = (zsdk_tex_filter_t)luaL_optinteger(L, 6, ZSDK_FILTER_LINEAR);
    lua_pushinteger(L, (lua_Integer)zsdk_texture_init_2d(check_tex(L, 1), w, h, fmt, px, flt));
    return 1;
}
static int l_tex_from_atitc(lua_State* L) {
    size_t len = 0;
    const char* bytes = luaL_checklstring(L, 2, &len);
    zsdk_tex_filter_t flt = (zsdk_tex_filter_t)luaL_optinteger(L, 3, ZSDK_FILTER_LINEAR);
    lua_pushinteger(L, (lua_Integer)zsdk_texture_create_from_atitc(check_tex(L, 1), bytes, (uint32_t)len, flt));
    return 1;
}
static int l_tex_from_paletted(lua_State* L) {
    size_t len = 0;
    uint16_t w = (uint16_t)luaL_checkinteger(L, 2);
    uint16_t h = (uint16_t)luaL_checkinteger(L, 3);
    zsdk_paletted_format_t fmt = (zsdk_paletted_format_t)luaL_checkinteger(L, 4);
    const char* bytes = luaL_checklstring(L, 5, &len);
    zsdk_tex_filter_t flt = (zsdk_tex_filter_t)luaL_optinteger(L, 6, ZSDK_FILTER_LINEAR);
    lua_pushinteger(L, (lua_Integer)zsdk_texture_create_from_paletted(check_tex(L, 1), w, h, fmt, (uint32_t)len, bytes, flt));
    return 1;
}
static int l_tex_update_sub(lua_State* L) {
    size_t len = 0;
    const char* px = luaL_checklstring(L, 6, &len);
    lua_pushinteger(L, (lua_Integer)zsdk_texture_update_sub_image(
        check_tex(L, 1), (uint16_t)luaL_checkinteger(L, 2), (uint16_t)luaL_checkinteger(L, 3),
        (uint16_t)luaL_checkinteger(L, 4), (uint16_t)luaL_checkinteger(L, 5), px));
    return 1;
}
static int l_tex_bind(lua_State* L)     { zsdk_texture_bind(check_tex(L, 1), (uint8_t)luaL_optinteger(L, 2, 0)); return 0; }
static int l_tex_set_wrap(lua_State* L) { lua_pushinteger(L, (lua_Integer)zsdk_texture_set_wrap(check_tex(L, 1), (zsdk_tex_wrap_t)luaL_checkinteger(L, 2), (zsdk_tex_wrap_t)luaL_checkinteger(L, 3))); return 1; }
static int l_tex_is_valid(lua_State* L) { lua_pushboolean(L, zsdk_texture_is_valid(check_tex(L, 1))); return 1; }
static int l_tex_gl_id(lua_State* L)    { lua_pushinteger(L, (lua_Integer)zsdk_texture_get_gl_id(check_tex(L, 1))); return 1; }
static int l_tex_size(lua_State* L)     { zsdk_texture_t* t = check_tex(L, 1); lua_pushinteger(L, zsdk_texture_get_width(t)); lua_pushinteger(L, zsdk_texture_get_height(t)); return 2; }

/* MeshBuffer */
static int l_mesh_gc(lua_State* L) {
    zsdk_lua_mesh_ud* ud = (zsdk_lua_mesh_ud*)luaL_checkudata(L, 1, ZSDK_LUA_MESH_MT);
    if (ud->ptr) { zsdk_mesh_release(ud->ptr); zsdk_mesh_destroy(ud->ptr); ud->ptr = NULL; }
    return 0;
}
static int l_mesh_new(lua_State* L) {
    zsdk_mesh_buffer_t* m = zsdk_mesh_create();
    if (!m) return luaL_error(L, "zsdk.graphics.new_mesh: out of memory");
    zsdk_lua_mesh_ud* ud = (zsdk_lua_mesh_ud*)lua_newuserdata(L, sizeof(*ud));
    ud->ptr = m;
    luaL_getmetatable(L, ZSDK_LUA_MESH_MT);
    lua_setmetatable(L, -2);
    return 1;
}
static int l_mesh_init(lua_State* L) {
    size_t len = 0;
    int is_idx = lua_toboolean(L, 2);
    int is_dyn = lua_toboolean(L, 3);
    const char* data = lua_isnil(L, 4) ? NULL : luaL_checklstring(L, 4, &len);
    uint32_t sz = (uint32_t)luaL_optinteger(L, 5, (lua_Integer)len);
    lua_pushinteger(L, (lua_Integer)zsdk_mesh_init(check_mesh(L, 1), is_idx, is_dyn, sz, data));
    return 1;
}
static int l_mesh_update(lua_State* L) {
    size_t len = 0;
    uint32_t off = (uint32_t)luaL_checkinteger(L, 2);
    const char* data = luaL_checklstring(L, 3, &len);
    lua_pushinteger(L, (lua_Integer)zsdk_mesh_update(check_mesh(L, 1), off, (uint32_t)len, data));
    return 1;
}
static int l_mesh_release(lua_State* L)  { zsdk_mesh_release(check_mesh(L, 1)); return 0; }
static int l_mesh_is_valid(lua_State* L) { lua_pushboolean(L, zsdk_mesh_is_valid(check_mesh(L, 1))); return 1; }

/* SpriteBatch2D */
static int l_batch_gc(lua_State* L) {
    zsdk_lua_batch_ud* ud = (zsdk_lua_batch_ud*)luaL_checkudata(L, 1, ZSDK_LUA_BATCH_MT);
    if (ud->ptr) { zsdk_batch_shutdown(ud->ptr); zsdk_batch_destroy(ud->ptr); ud->ptr = NULL; }
    return 0;
}
static int l_batch_new(lua_State* L) {
    uint16_t max_sprites = (uint16_t)luaL_optinteger(L, 1, 128);
    zsdk_sprite_batch_t* b = zsdk_batch_create();
    if (!b || zsdk_batch_init(b, max_sprites) != ZSDK_C_OK) { zsdk_batch_destroy(b); return luaL_error(L, "init failed"); }
    zsdk_lua_batch_ud* ud = (zsdk_lua_batch_ud*)lua_newuserdata(L, sizeof(*ud));
    ud->ptr = b;
    luaL_getmetatable(L, ZSDK_LUA_BATCH_MT);
    lua_setmetatable(L, -2);
    return 1;
}
static int l_batch_begin(lua_State* L)         { zsdk_batch_begin(check_batch(L, 1), (int32_t)luaL_checkinteger(L, 2), (int32_t)luaL_checkinteger(L, 3)); return 0; }
static int l_batch_begin_virtual(lua_State* L) { zsdk_batch_begin_virtual(check_batch(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3), (int32_t)luaL_checkinteger(L, 4), (int32_t)luaL_checkinteger(L, 5)); return 0; }
static int l_batch_end(lua_State* L)           { zsdk_batch_end(check_batch(L, 1)); return 0; }
static int l_batch_flush(lua_State* L)         { zsdk_batch_flush(check_batch(L, 1)); return 0; }
static int l_batch_draw_rect(lua_State* L) {
    zsdk_batch_draw_rect(check_batch(L, 1),
        (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3),
        (float)luaL_checknumber(L, 4), (float)luaL_checknumber(L, 5),
        (uint8_t)luaL_optinteger(L, 6, 255), (uint8_t)luaL_optinteger(L, 7, 255),
        (uint8_t)luaL_optinteger(L, 8, 255), (uint8_t)luaL_optinteger(L, 9, 255));
    return 0;
}
static int l_batch_draw_quad(lua_State* L) {
    zsdk_texture_t* tex = lua_isnil(L, 2) ? NULL : check_tex(L, 2);
    zsdk_batch_draw_quad(check_batch(L, 1), tex,
        (float)luaL_checknumber(L, 3), (float)luaL_checknumber(L, 4),
        (float)luaL_checknumber(L, 5), (float)luaL_checknumber(L, 6),
        (float)luaL_optnumber(L, 7, 0.0), (float)luaL_optnumber(L, 8, 0.0),
        (float)luaL_optnumber(L, 9, 1.0), (float)luaL_optnumber(L, 10, 1.0),
        (uint8_t)luaL_optinteger(L, 11, 255), (uint8_t)luaL_optinteger(L, 12, 255),
        (uint8_t)luaL_optinteger(L, 13, 255), (uint8_t)luaL_optinteger(L, 14, 255));
    return 0;
}

/* Frustum */
static int l_frustum_gc(lua_State* L) {
    zsdk_lua_frustum_ud* ud = (zsdk_lua_frustum_ud*)luaL_checkudata(L, 1, ZSDK_LUA_FRUSTUM_MT);
    if (ud->ptr) { zsdk_frustum_destroy(ud->ptr); ud->ptr = NULL; }
    return 0;
}
static int l_frustum_new(lua_State* L) {
    zsdk_frustum_t* f = zsdk_frustum_create();
    if (!f) return luaL_error(L, "zsdk.graphics.new_frustum: out of memory");
    zsdk_lua_frustum_ud* ud = (zsdk_lua_frustum_ud*)lua_newuserdata(L, sizeof(*ud));
    ud->ptr = f;
    luaL_getmetatable(L, ZSDK_LUA_FRUSTUM_MT);
    lua_setmetatable(L, -2);
    return 1;
}
static int l_frustum_extract_camera(lua_State* L) {
    zsdk_frustum_extract_camera(check_frustum(L, 1),
        (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3), (float)luaL_checknumber(L, 4),
        (float)luaL_checknumber(L, 5), (float)luaL_checknumber(L, 6), (float)luaL_checknumber(L, 7),
        (float)luaL_checknumber(L, 8), (float)luaL_checknumber(L, 9), (float)luaL_checknumber(L, 10),
        (float)luaL_checknumber(L, 11), (float)luaL_checknumber(L, 12),
        (float)luaL_checknumber(L, 13), (float)luaL_checknumber(L, 14));
    return 0;
}
static int l_frustum_test_sphere(lua_State* L) {
    lua_pushboolean(L, zsdk_frustum_test_sphere(check_frustum(L, 1),
        (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3),
        (float)luaL_checknumber(L, 4), (float)luaL_checknumber(L, 5)));
    return 1;
}
static int l_frustum_test_aabb(lua_State* L) {
    lua_pushboolean(L, zsdk_frustum_test_aabb(check_frustum(L, 1),
        (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3), (float)luaL_checknumber(L, 4),
        (float)luaL_checknumber(L, 5), (float)luaL_checknumber(L, 6), (float)luaL_checknumber(L, 7)));
    return 1;
}

/* Renderer */
static int l_gfx_reset_state(lua_State* L) { (void)L; zsdk_render_reset_state_cache(); return 0; }
static int l_gfx_set_viewport(lua_State* L) { zsdk_render_set_viewport((int32_t)luaL_checkinteger(L, 1), (int32_t)luaL_checkinteger(L, 2), (int32_t)luaL_checkinteger(L, 3), (int32_t)luaL_checkinteger(L, 4)); return 0; }
static int l_gfx_set_scissor(lua_State* L) { zsdk_render_set_scissor(lua_toboolean(L, 1), (int32_t)luaL_optinteger(L, 2, 0), (int32_t)luaL_optinteger(L, 3, 0), (int32_t)luaL_optinteger(L, 4, 0), (int32_t)luaL_optinteger(L, 5, 0)); return 0; }
static int l_gfx_clear(lua_State* L) { zsdk_render_clear((uint8_t)luaL_optinteger(L, 1, 0), (uint8_t)luaL_optinteger(L, 2, 0), (uint8_t)luaL_optinteger(L, 3, 0), (uint8_t)luaL_optinteger(L, 4, 255), lua_isnone(L, 5) ? 1 : lua_toboolean(L, 5), lua_toboolean(L, 6)); return 0; }
static int l_gfx_set_blend_mode(lua_State* L) { zsdk_render_set_blend_mode((zsdk_blend_mode_t)luaL_checkinteger(L, 1)); return 0; }
static int l_gfx_set_depth_test(lua_State* L) { zsdk_render_set_depth_test(lua_toboolean(L, 1)); return 0; }
static int l_gfx_set_cull_face(lua_State* L) { zsdk_render_set_cull_face(lua_toboolean(L, 1)); return 0; }
static int l_gfx_set_ortho(lua_State* L) { zsdk_render_set_ortho((float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3), (float)luaL_checknumber(L, 4), (float)luaL_optnumber(L, 5, -1.0), (float)luaL_optnumber(L, 6, 1.0)); return 0; }
static int l_gfx_set_perspective(lua_State* L) { zsdk_render_set_perspective((float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3), (float)luaL_checknumber(L, 4)); return 0; }
static int l_gfx_reset_modelview(lua_State* L) { (void)L; zsdk_render_reset_modelview(); return 0; }
static int l_gfx_push_matrix(lua_State* L) { (void)L; zsdk_render_push_matrix(); return 0; }
static int l_gfx_pop_matrix(lua_State* L) { (void)L; zsdk_render_pop_matrix(); return 0; }
static int l_gfx_look_at(lua_State* L) { zsdk_render_look_at((float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3), (float)luaL_checknumber(L, 4), (float)luaL_checknumber(L, 5), (float)luaL_checknumber(L, 6), (float)luaL_optnumber(L, 7, 0.0), (float)luaL_optnumber(L, 8, 1.0), (float)luaL_optnumber(L, 9, 0.0)); return 0; }
static int l_gfx_translate(lua_State* L) { zsdk_render_translate((float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3)); return 0; }
static int l_gfx_rotate(lua_State* L) { zsdk_render_rotate((float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3), (float)luaL_checknumber(L, 4)); return 0; }
static int l_gfx_scale(lua_State* L) { zsdk_render_scale((float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3)); return 0; }
static int l_gfx_set_color(lua_State* L) { zsdk_render_set_color((uint8_t)luaL_checkinteger(L, 1), (uint8_t)luaL_checkinteger(L, 2), (uint8_t)luaL_checkinteger(L, 3), (uint8_t)luaL_optinteger(L, 4, 255)); return 0; }
static int l_gfx_draw_arrays(lua_State* L) { zsdk_render_draw_arrays((zsdk_primitive_type_t)luaL_checkinteger(L, 1), (int32_t)luaL_checkinteger(L, 2), (int32_t)luaL_checkinteger(L, 3)); return 0; }
static int l_gfx_begin_2d(lua_State* L) { zsdk_render_begin_2d((int32_t)luaL_checkinteger(L, 1), (int32_t)luaL_checkinteger(L, 2)); return 0; }
static int l_gfx_begin_2d_virtual(lua_State* L) { zsdk_render_begin_2d_virtual((float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2), (int32_t)luaL_checkinteger(L, 3), (int32_t)luaL_checkinteger(L, 4)); return 0; }
static int l_gfx_end_2d(lua_State* L) { (void)L; zsdk_render_end_2d(); return 0; }
static int l_gfx_draw_rect_2d(lua_State* L) { zsdk_render_draw_rect_2d((float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3), (float)luaL_checknumber(L, 4), (uint8_t)luaL_optinteger(L, 5, 255), (uint8_t)luaL_optinteger(L, 6, 255), (uint8_t)luaL_optinteger(L, 7, 255), (uint8_t)luaL_optinteger(L, 8, 255)); return 0; }
static int l_gfx_draw_text_2d(lua_State* L) { zsdk_render_draw_text_2d((float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3), luaL_checkstring(L, 4), (uint8_t)luaL_optinteger(L, 5, 255), (uint8_t)luaL_optinteger(L, 6, 255), (uint8_t)luaL_optinteger(L, 7, 255), (uint8_t)luaL_optinteger(L, 8, 255)); return 0; }
static int l_gfx_draw_textured_quad_2d(lua_State* L) { zsdk_render_draw_textured_quad_2d(check_tex(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3), (float)luaL_checknumber(L, 4), (float)luaL_checknumber(L, 5), (float)luaL_optnumber(L, 6, 0.0), (float)luaL_optnumber(L, 7, 0.0), (float)luaL_optnumber(L, 8, 1.0), (float)luaL_optnumber(L, 9, 1.0), (uint8_t)luaL_optinteger(L, 10, 255), (uint8_t)luaL_optinteger(L, 11, 255), (uint8_t)luaL_optinteger(L, 12, 255), (uint8_t)luaL_optinteger(L, 13, 255)); return 0; }
static int l_gfx_set_fog(lua_State* L) { zsdk_render_set_fog(lua_toboolean(L, 1)); return 0; }
static int l_gfx_configure_fog(lua_State* L) { zsdk_render_configure_fog((uint8_t)luaL_checkinteger(L, 1), (uint8_t)luaL_checkinteger(L, 2), (uint8_t)luaL_checkinteger(L, 3), (uint8_t)luaL_checkinteger(L, 4), (uint8_t)luaL_optinteger(L, 5, 255), (float)luaL_checknumber(L, 6), (float)luaL_checknumber(L, 7), (float)luaL_optnumber(L, 8, 1.0)); return 0; }
static int l_gfx_set_lighting(lua_State* L) { zsdk_render_set_lighting(lua_toboolean(L, 1)); return 0; }
static int l_gfx_configure_light(lua_State* L) {
    zsdk_render_configure_light(
        (uint8_t)luaL_checkinteger(L, 1),
        (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3), (float)luaL_checknumber(L, 4),
        (uint8_t)luaL_checkinteger(L, 5), (uint8_t)luaL_checkinteger(L, 6), (uint8_t)luaL_checkinteger(L, 7), (uint8_t)luaL_optinteger(L, 8, 255),
        (uint8_t)luaL_checkinteger(L, 9), (uint8_t)luaL_checkinteger(L, 10), (uint8_t)luaL_checkinteger(L, 11), (uint8_t)luaL_optinteger(L, 12, 255),
        (uint8_t)luaL_checkinteger(L, 13), (uint8_t)luaL_checkinteger(L, 14), (uint8_t)luaL_checkinteger(L, 15), (uint8_t)luaL_optinteger(L, 16, 255));
    return 0;
}
static int l_gfx_set_alpha_test(lua_State* L) { zsdk_render_set_alpha_test(lua_toboolean(L, 1), (uint8_t)luaL_optinteger(L, 2, 4), (float)luaL_optnumber(L, 3, 0.5)); return 0; }
static int l_gfx_set_stencil_test(lua_State* L) { zsdk_render_set_stencil_test(lua_toboolean(L, 1)); return 0; }
static int l_gfx_set_color_mask(lua_State* L) { zsdk_render_set_color_mask(lua_toboolean(L, 1), lua_toboolean(L, 2), lua_toboolean(L, 3), lua_toboolean(L, 4)); return 0; }
static int l_gfx_draw_blob_shadow(lua_State* L) { zsdk_render_draw_blob_shadow((float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3), (float)luaL_checknumber(L, 4), (uint8_t)luaL_optinteger(L, 5, 0), (uint8_t)luaL_optinteger(L, 6, 0), (uint8_t)luaL_optinteger(L, 7, 0), (uint8_t)luaL_optinteger(L, 8, 110)); return 0; }

typedef struct { float x, y, z, nx, ny, nz; uint8_t r, g, b, a; } ZsdkLuaLitVtx;
static ZsdkLuaLitVtx s_boundVerts[256];
static uint16_t       s_boundIndices[1024];
static int            s_boundIndexCount = 0;

static int l_gfx_bind_lit_mesh(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    luaL_checktype(L, 2, LUA_TTABLE);
    int vcount = (int)zsdk_lua_rawlen(L, 1);
    int icount = (int)zsdk_lua_rawlen(L, 2);
    if (vcount <= 0 || vcount > 256 || icount <= 0 || icount > 1024) {
        return luaL_error(L, "bind_lit_mesh: vertex/index count out of range");
    }
    for (int i = 0; i < vcount; ++i) {
        lua_rawgeti(L, 1, i + 1);
        lua_rawgeti(L, -1, 1);  s_boundVerts[i].x  = (float)lua_tonumber(L, -1); lua_pop(L, 1);
        lua_rawgeti(L, -1, 2);  s_boundVerts[i].y  = (float)lua_tonumber(L, -1); lua_pop(L, 1);
        lua_rawgeti(L, -1, 3);  s_boundVerts[i].z  = (float)lua_tonumber(L, -1); lua_pop(L, 1);
        lua_rawgeti(L, -1, 4);  s_boundVerts[i].nx = (float)lua_tonumber(L, -1); lua_pop(L, 1);
        lua_rawgeti(L, -1, 5);  s_boundVerts[i].ny = (float)lua_tonumber(L, -1); lua_pop(L, 1);
        lua_rawgeti(L, -1, 6);  s_boundVerts[i].nz = (float)lua_tonumber(L, -1); lua_pop(L, 1);
        lua_rawgeti(L, -1, 7);  s_boundVerts[i].r  = (uint8_t)luaL_optinteger(L, -1, 255); lua_pop(L, 1);
        lua_rawgeti(L, -1, 8);  s_boundVerts[i].g  = (uint8_t)luaL_optinteger(L, -1, 255); lua_pop(L, 1);
        lua_rawgeti(L, -1, 9);  s_boundVerts[i].b  = (uint8_t)luaL_optinteger(L, -1, 255); lua_pop(L, 1);
        lua_rawgeti(L, -1, 10); s_boundVerts[i].a  = (uint8_t)luaL_optinteger(L, -1, 255); lua_pop(L, 1);
        lua_pop(L, 1);
    }
    for (int i = 0; i < icount; ++i) {
        lua_rawgeti(L, 2, i + 1);
        s_boundIndices[i] = (uint16_t)lua_tointeger(L, -1);
        lua_pop(L, 1);
    }
    s_boundIndexCount = icount;
    zsdk_render_bind_raw_vertex_arrays(&s_boundVerts[0].x, 3, &s_boundVerts[0].nx,
                                       &s_boundVerts[0].r, NULL, (int32_t)sizeof(ZsdkLuaLitVtx));
    return 0;
}

static int l_gfx_draw_bound_mesh(lua_State* L) {
    (void)L;
    if (s_boundIndexCount > 0) {
        zsdk_render_draw_elements_u16(ZSDK_PRIM_TRIANGLES, (int32_t)s_boundIndexCount, s_boundIndices);
    }
    return 0;
}

static int l_gfx_unbind_mesh(lua_State* L) {
    (void)L;
    zsdk_render_unbind_vertex_attributes();
    return 0;
}

static int l_gl_render_size(lua_State* L) {
    zsdk_gl_context_t* g = check_gl(L, 1);
    lua_pushinteger(L, zsdk_gl_get_render_width(g));
    lua_pushinteger(L, zsdk_gl_get_render_height(g));
    return 2;
}
static int l_gl_set_render_res(lua_State* L) {
    lua_pushinteger(L, (lua_Integer)zsdk_gl_set_render_resolution(check_gl(L, 1), (int32_t)luaL_checkinteger(L, 2), (int32_t)luaL_checkinteger(L, 3)));
    return 1;
}
static int l_gl_power_level(lua_State* L) {
    int32_t lvl = 0;
    zsdk_result_t r = zsdk_gl_get_power_level(check_gl(L, 1), &lvl);
    lua_pushinteger(L, (lua_Integer)r);
    lua_pushinteger(L, (lua_Integer)lvl);
    return 2;
}
static int l_gl_enable_scale(lua_State* L) { lua_pushinteger(L, (lua_Integer)zsdk_gl_enable_surface_scale(check_gl(L, 1), lua_toboolean(L, 2))); return 1; }
static int l_gl_set_rotate(lua_State* L) { lua_pushinteger(L, (lua_Integer)zsdk_gl_set_surface_rotate(check_gl(L, 1), lua_toboolean(L, 2), lua_toboolean(L, 3), lua_toboolean(L, 4), lua_toboolean(L, 5))); return 1; }
static int l_gl_set_surface_transparency(lua_State* L) { lua_pushinteger(L, (lua_Integer)zsdk_gl_set_surface_transparency(check_gl(L, 1), lua_toboolean(L, 2), (uint8_t)luaL_optinteger(L, 3, 255))); return 1; }
static int l_gl_set_surface_color_key(lua_State* L) { lua_pushinteger(L, (lua_Integer)zsdk_gl_set_surface_color_key(check_gl(L, 1), lua_toboolean(L, 2), (uint8_t)luaL_optinteger(L, 3, 0), (uint8_t)luaL_optinteger(L, 4, 0), (uint8_t)luaL_optinteger(L, 5, 0))); return 1; }
static int l_gl_set_surface_overlay(lua_State* L) { lua_pushinteger(L, (lua_Integer)zsdk_gl_set_surface_overlay(check_gl(L, 1), lua_toboolean(L, 2))); return 1; }
static int l_gfx_draw_texture_oes(lua_State* L) {
    zsdk_render_draw_texture_oes(check_tex(L, 1),
        (int32_t)luaL_checkinteger(L, 2), (int32_t)luaL_checkinteger(L, 3),
        (int32_t)luaL_checkinteger(L, 4), (int32_t)luaL_checkinteger(L, 5),
        (float)luaL_checknumber(L, 6), (float)luaL_checknumber(L, 7),
        (float)luaL_optnumber(L, 8, 0.0),
        (float)luaL_checknumber(L, 9), (float)luaL_checknumber(L, 10));
    return 0;
}
static int l_tex_vram_bytes(lua_State* L) { lua_pushinteger(L, (lua_Integer)zsdk_texture_get_vram_bytes(check_tex(L, 1))); return 1; }
static int l_mesh_size_bytes(lua_State* L) { lua_pushinteger(L, (lua_Integer)zsdk_mesh_get_size_bytes(check_mesh(L, 1))); return 1; }
static int l_batch_draw_rotated(lua_State* L) {
    const zsdk_texture_t* t = lua_isnil(L, 2) ? NULL : check_tex(L, 2);
    zsdk_batch_draw_rotated(check_batch(L, 1), t, (float)luaL_checknumber(L, 3), (float)luaL_checknumber(L, 4),
                            (float)luaL_checknumber(L, 5), (float)luaL_checknumber(L, 6), (float)luaL_checknumber(L, 7),
                            (float)luaL_optnumber(L, 8, 0.0), (float)luaL_optnumber(L, 9, 0.0),
                            (float)luaL_optnumber(L, 10, 1.0), (float)luaL_optnumber(L, 11, 1.0),
                            (uint8_t)luaL_optinteger(L, 12, 255), (uint8_t)luaL_optinteger(L, 13, 255),
                            (uint8_t)luaL_optinteger(L, 14, 255), (uint8_t)luaL_optinteger(L, 15, 255));
    return 0;
}
static int l_frustum_extract_vp(lua_State* L) {
    float vp[16];
    luaL_checktype(L, 2, LUA_TTABLE);
    for (int i = 0; i < 16; ++i) { lua_rawgeti(L, 2, i + 1); vp[i] = (float)lua_tonumber(L, -1); lua_pop(L, 1); }
    zsdk_frustum_extract_view_proj(check_frustum(L, 1), vp);
    return 0;
}
static int l_gfx_set_front_face(lua_State* L) { zsdk_render_set_front_face(lua_toboolean(L, 1)); return 0; }
static int l_gfx_set_depth_func(lua_State* L) { zsdk_render_set_depth_func((uint8_t)luaL_checkinteger(L, 1)); return 0; }
static int l_gfx_set_depth_mask(lua_State* L) { zsdk_render_set_depth_mask(lua_toboolean(L, 1)); return 0; }
static int l_gfx_set_dither(lua_State* L) { zsdk_render_set_dither(lua_toboolean(L, 1)); return 0; }
static int l_gfx_set_shade_model(lua_State* L) { zsdk_render_set_shade_model((uint8_t)luaL_checkinteger(L, 1)); return 0; }
static int l_gfx_set_line_width(lua_State* L) { zsdk_render_set_line_width((float)luaL_checknumber(L, 1)); return 0; }
static int l_gfx_set_point_size(lua_State* L) { zsdk_render_set_point_size((float)luaL_checknumber(L, 1)); return 0; }
static int l_gfx_set_light_enabled(lua_State* L) { zsdk_render_set_light_enabled((uint8_t)luaL_checkinteger(L, 1), lua_toboolean(L, 2)); return 0; }
static int l_gfx_set_global_ambient(lua_State* L) { zsdk_render_set_global_ambient((uint8_t)luaL_checkinteger(L, 1), (uint8_t)luaL_checkinteger(L, 2), (uint8_t)luaL_checkinteger(L, 3), (uint8_t)luaL_optinteger(L, 4, 255)); return 0; }
static int l_gfx_set_material(lua_State* L) {
    zsdk_render_set_material((uint8_t)luaL_checkinteger(L, 1), (uint8_t)luaL_checkinteger(L, 2), (uint8_t)luaL_checkinteger(L, 3), (uint8_t)luaL_checkinteger(L, 4),
                             (uint8_t)luaL_checkinteger(L, 5), (uint8_t)luaL_checkinteger(L, 6), (uint8_t)luaL_checkinteger(L, 7), (uint8_t)luaL_checkinteger(L, 8),
                             (uint8_t)luaL_checkinteger(L, 9), (uint8_t)luaL_checkinteger(L, 10), (uint8_t)luaL_checkinteger(L, 11), (uint8_t)luaL_checkinteger(L, 12),
                             (float)luaL_optnumber(L, 13, 0.0));
    return 0;
}
static int l_gfx_set_polygon_offset(lua_State* L) { zsdk_render_set_polygon_offset(lua_toboolean(L, 1), (float)luaL_optnumber(L, 2, 0.0), (float)luaL_optnumber(L, 3, 0.0)); return 0; }
static int l_gfx_set_texture_2d(lua_State* L) { zsdk_render_set_texture_2d(lua_toboolean(L, 1)); return 0; }
static int l_gfx_set_active_tex_unit(lua_State* L) { zsdk_render_set_active_texture_unit((uint8_t)luaL_checkinteger(L, 1)); return 0; }
static int l_gfx_set_normalize_normals(lua_State* L) { zsdk_render_set_normalize_normals(lua_toboolean(L, 1)); return 0; }
static int l_gfx_load_matrix(lua_State* L) {
    float m[16]; luaL_checktype(L, 1, LUA_TTABLE);
    for (int i = 0; i < 16; ++i) { lua_rawgeti(L, 1, i + 1); m[i] = (float)lua_tonumber(L, -1); lua_pop(L, 1); }
    zsdk_render_load_matrix(m); return 0;
}
static int l_gfx_mult_matrix(lua_State* L) {
    float m[16]; luaL_checktype(L, 1, LUA_TTABLE);
    for (int i = 0; i < 16; ++i) { lua_rawgeti(L, 1, i + 1); m[i] = (float)lua_tonumber(L, -1); lua_pop(L, 1); }
    zsdk_render_mult_matrix(m); return 0;
}
static int l_gfx_set_frustum(lua_State* L) {
    zsdk_render_set_frustum((float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3),
                            (float)luaL_checknumber(L, 4), (float)luaL_checknumber(L, 5), (float)luaL_checknumber(L, 6));
    return 0;
}
static int l_gl_set_surface_scale(lua_State* L) {
    lua_pushinteger(L, (lua_Integer)zsdk_gl_set_surface_scale(
        check_gl(L, 1), (int32_t)luaL_checkinteger(L, 2), (int32_t)luaL_checkinteger(L, 3),
        (int32_t)luaL_checkinteger(L, 4), (int32_t)luaL_checkinteger(L, 5),
        (int32_t)luaL_checkinteger(L, 6), (int32_t)luaL_checkinteger(L, 7),
        (int32_t)luaL_checkinteger(L, 8), (int32_t)luaL_checkinteger(L, 9), lua_toboolean(L, 10)));
    return 1;
}
static int l_tex_create_compressed(lua_State* L) {
    size_t len = 0; const char* data = luaL_checklstring(L, 5, &len);
    lua_pushinteger(L, (lua_Integer)zsdk_texture_create_compressed(
        check_tex(L, 1), (uint16_t)luaL_checkinteger(L, 2), (uint16_t)luaL_checkinteger(L, 3),
        (uint32_t)luaL_checkinteger(L, 4), (uint32_t)len, data, (zsdk_tex_filter_t)luaL_optinteger(L, 6, 1)));
    return 1;
}
static int l_tex_copy_fb(lua_State* L) {
    lua_pushinteger(L, (lua_Integer)zsdk_texture_copy_from_framebuffer(
        check_tex(L, 1), (int32_t)luaL_checkinteger(L, 2), (int32_t)luaL_checkinteger(L, 3),
        (uint16_t)luaL_checkinteger(L, 4), (uint16_t)luaL_checkinteger(L, 5), (zsdk_tex_filter_t)luaL_optinteger(L, 6, 1)));
    return 1;
}
static int l_gfx_read_fb(lua_State* L) {
    int32_t x = (int32_t)luaL_checkinteger(L, 1), y = (int32_t)luaL_checkinteger(L, 2);
    uint16_t w = (uint16_t)luaL_checkinteger(L, 3), h = (uint16_t)luaL_checkinteger(L, 4);
    zsdk_tex_format_t fmt = (zsdk_tex_format_t)luaL_optinteger(L, 5, 5);
    uint32_t bytes = (uint32_t)w * (uint32_t)h * 4u;
    void* buf = lua_newuserdata(L, bytes);
    zsdk_result_t r = zsdk_texture_read_framebuffer(x, y, w, h, fmt, buf);
    if (r != ZSDK_C_OK) { lua_pushnil(L); lua_pushinteger(L, (lua_Integer)r); return 2; }
    lua_pushlstring(L, (const char*)buf, (size_t)bytes);
    return 1;
}
static int l_gfx_mesh_unbind(lua_State* L) { zsdk_mesh_unbind(lua_toboolean(L, 1)); return 0; }
static int l_gfx_set_persp_fast(lua_State* L) { zsdk_render_set_perspective_correction_fast(lua_toboolean(L, 1)); return 0; }
static int l_gfx_set_stencil_func(lua_State* L) { zsdk_render_set_stencil_func((uint8_t)luaL_checkinteger(L, 1), (int32_t)luaL_checkinteger(L, 2), (uint32_t)luaL_checkinteger(L, 3)); return 0; }
static int l_gfx_set_stencil_op(lua_State* L) { zsdk_render_set_stencil_op((uint8_t)luaL_checkinteger(L, 1), (uint8_t)luaL_checkinteger(L, 2), (uint8_t)luaL_checkinteger(L, 3)); return 0; }
static int l_gfx_set_clip_plane(lua_State* L) {
    zsdk_render_set_clip_plane((uint8_t)luaL_checkinteger(L, 1), lua_toboolean(L, 2),
                               (float)luaL_optnumber(L, 3, 0.0), (float)luaL_optnumber(L, 4, 0.0),
                               (float)luaL_optnumber(L, 5, 0.0), (float)luaL_optnumber(L, 6, 0.0));
    return 0;
}
static int l_gfx_set_tex_env_mode(lua_State* L) { zsdk_render_set_texture_env_mode((uint8_t)luaL_checkinteger(L, 1)); return 0; }
static int l_gfx_reset_tex_mat(lua_State* L) { (void)L; zsdk_render_reset_texture_matrix(); return 0; }
static int l_gfx_trans_tex(lua_State* L) { zsdk_render_translate_texture((float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2)); return 0; }
static int l_gfx_scale_tex(lua_State* L) { zsdk_render_scale_texture((float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2)); return 0; }
static int l_gfx_set_point_sprites(lua_State* L) { zsdk_render_set_point_sprites(lua_toboolean(L, 1)); return 0; }
static int l_gfx_set_mat_palette(lua_State* L) { zsdk_render_set_matrix_palette(lua_toboolean(L, 1)); return 0; }
static int l_gfx_safe_area(lua_State* L) {
    int32_t x = 0, y = 0, w = 0, h = 0;
    zsdk_render_get_safe_area((int32_t)luaL_checkinteger(L, 1), (int32_t)luaL_checkinteger(L, 2), (int32_t)luaL_optinteger(L, 3, 8), &x, &y, &w, &h);
    lua_pushinteger(L, x); lua_pushinteger(L, y); lua_pushinteger(L, w); lua_pushinteger(L, h);
    return 4;
}
static int l_gfx_draw_billboard(lua_State* L) {
    zsdk_render_draw_billboard_3d(check_tex(L, 1),
        (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3), (float)luaL_checknumber(L, 4),
        (float)luaL_checknumber(L, 5), (float)luaL_checknumber(L, 6),
        (float)luaL_checknumber(L, 7), (float)luaL_checknumber(L, 8), (float)luaL_checknumber(L, 9),
        (float)luaL_checknumber(L, 10), (float)luaL_checknumber(L, 11), (float)luaL_checknumber(L, 12),
        (float)luaL_optnumber(L, 13, 0.0), (float)luaL_optnumber(L, 14, 0.0),
        (float)luaL_optnumber(L, 15, 1.0), (float)luaL_optnumber(L, 16, 1.0),
        (uint8_t)luaL_optinteger(L, 17, 255), (uint8_t)luaL_optinteger(L, 18, 255),
        (uint8_t)luaL_optinteger(L, 19, 255), (uint8_t)luaL_optinteger(L, 20, 255));
    return 0;
}

static int l_gfx_draw_colored_mesh(lua_State* L) {
    typedef struct { float x, y, z; uint8_t r, g, b, a; } ColorVtx;
    enum { kMaxVerts = 256, kMaxIndices = 1024 };
    ColorVtx verts[kMaxVerts];
    uint16_t indices[kMaxIndices];
    luaL_checktype(L, 1, LUA_TTABLE);
    luaL_checktype(L, 2, LUA_TTABLE);
    int vcount = (int)zsdk_lua_rawlen(L, 1);
    int icount = (int)zsdk_lua_rawlen(L, 2);
    if (vcount <= 0 || vcount > kMaxVerts || icount <= 0 || icount > kMaxIndices) {
        return luaL_error(L, "draw_colored_mesh: vertex/index count out of range");
    }
    for (int i = 0; i < vcount; ++i) {
        lua_rawgeti(L, 1, i + 1);
        lua_rawgeti(L, -1, 1); verts[i].x = (float)lua_tonumber(L, -1); lua_pop(L, 1);
        lua_rawgeti(L, -1, 2); verts[i].y = (float)lua_tonumber(L, -1); lua_pop(L, 1);
        lua_rawgeti(L, -1, 3); verts[i].z = (float)lua_tonumber(L, -1); lua_pop(L, 1);
        lua_rawgeti(L, -1, 4); verts[i].r = (uint8_t)luaL_optinteger(L, -1, 255); lua_pop(L, 1);
        lua_rawgeti(L, -1, 5); verts[i].g = (uint8_t)luaL_optinteger(L, -1, 255); lua_pop(L, 1);
        lua_rawgeti(L, -1, 6); verts[i].b = (uint8_t)luaL_optinteger(L, -1, 255); lua_pop(L, 1);
        lua_rawgeti(L, -1, 7); verts[i].a = (uint8_t)luaL_optinteger(L, -1, 255); lua_pop(L, 1);
        lua_pop(L, 1);
    }
    for (int i = 0; i < icount; ++i) {
        lua_rawgeti(L, 2, i + 1);
        indices[i] = (uint16_t)lua_tointeger(L, -1);
        lua_pop(L, 1);
    }
    zsdk_render_bind_raw_vertex_arrays(&verts[0].x, 3, NULL, &verts[0].r, NULL, (int32_t)sizeof(ColorVtx));
    zsdk_render_draw_elements_u16(ZSDK_PRIM_TRIANGLES, (int32_t)icount, indices);
    zsdk_render_unbind_vertex_attributes();
    return 0;
}

static const luaL_Reg kGlMethods[]      = { { "make_current", l_gl_make_current }, { "swap_buffers", l_gl_swap_buffers }, { "has_extension", l_gl_has_extension }, { "set_swap_interval", l_gl_set_swap_interval }, { "size", l_gl_size }, { "render_size", l_gl_render_size }, { "set_render_resolution", l_gl_set_render_res }, { "power_level", l_gl_power_level }, { "enable_surface_scale", l_gl_enable_scale }, { "set_surface_scale", l_gl_set_surface_scale }, { "set_surface_rotate", l_gl_set_rotate }, { "set_surface_transparency", l_gl_set_surface_transparency }, { "set_surface_color_key", l_gl_set_surface_color_key }, { "set_surface_overlay", l_gl_set_surface_overlay }, { "__gc", l_gl_gc }, { NULL, NULL } };
static const luaL_Reg kTexMethods[]     = { { "init_2d", l_tex_init_2d }, { "create_compressed", l_tex_create_compressed }, { "from_atitc", l_tex_from_atitc }, { "from_paletted", l_tex_from_paletted }, { "update_sub_image", l_tex_update_sub }, { "copy_from_framebuffer", l_tex_copy_fb }, { "bind", l_tex_bind }, { "set_wrap", l_tex_set_wrap }, { "is_valid", l_tex_is_valid }, { "gl_id", l_tex_gl_id }, { "size", l_tex_size }, { "vram_bytes", l_tex_vram_bytes }, { "__gc", l_tex_gc }, { NULL, NULL } };
static const luaL_Reg kMeshMethods[]    = { { "init", l_mesh_init }, { "update", l_mesh_update }, { "release", l_mesh_release }, { "is_valid", l_mesh_is_valid }, { "size_bytes", l_mesh_size_bytes }, { "__gc", l_mesh_gc }, { NULL, NULL } };
static const luaL_Reg kBatchMethods[]   = { { "begin", l_batch_begin }, { "begin_virtual", l_batch_begin_virtual }, { "finish", l_batch_end }, { "flush", l_batch_flush }, { "draw_rect", l_batch_draw_rect }, { "draw_quad", l_batch_draw_quad }, { "draw_rotated", l_batch_draw_rotated }, { "__gc", l_batch_gc }, { NULL, NULL } };
static const luaL_Reg kFrustumMethods[] = { { "extract_camera", l_frustum_extract_camera }, { "extract_view_proj", l_frustum_extract_vp }, { "test_sphere", l_frustum_test_sphere }, { "test_aabb", l_frustum_test_aabb }, { "__gc", l_frustum_gc }, { NULL, NULL } };

static const luaL_Reg kGfxFuncs[] = {
    { "new_gl",                l_gl_new                   },
    { "new_texture",           l_tex_new                  },
    { "new_mesh",              l_mesh_new                 },
    { "new_sprite_batch",      l_batch_new                },
    { "new_frustum",           l_frustum_new              },
    { "reset_state_cache",     l_gfx_reset_state          },
    { "set_viewport",          l_gfx_set_viewport         },
    { "set_scissor",           l_gfx_set_scissor          },
    { "clear",                 l_gfx_clear                },
    { "set_blend_mode",        l_gfx_set_blend_mode       },
    { "set_depth_test",        l_gfx_set_depth_test       },
    { "set_cull_face",         l_gfx_set_cull_face        },
    { "set_ortho",             l_gfx_set_ortho            },
    { "set_perspective",       l_gfx_set_perspective      },
    { "reset_modelview",       l_gfx_reset_modelview      },
    { "push_matrix",           l_gfx_push_matrix          },
    { "pop_matrix",            l_gfx_pop_matrix           },
    { "look_at",               l_gfx_look_at              },
    { "translate",             l_gfx_translate            },
    { "rotate",                l_gfx_rotate               },
    { "scale",                 l_gfx_scale                },
    { "set_color",             l_gfx_set_color            },
    { "draw_arrays",           l_gfx_draw_arrays          },
    { "begin_2d",              l_gfx_begin_2d             },
    { "begin_2d_virtual",      l_gfx_begin_2d_virtual     },
    { "end_2d",                l_gfx_end_2d               },
    { "draw_rect_2d",          l_gfx_draw_rect_2d         },
    { "draw_text_2d",          l_gfx_draw_text_2d         },
    { "draw_textured_quad_2d", l_gfx_draw_textured_quad_2d},
    { "draw_texture_oes",      l_gfx_draw_texture_oes     },
    { "set_fog",               l_gfx_set_fog              },
    { "configure_fog",         l_gfx_configure_fog        },
    { "set_lighting",          l_gfx_set_lighting         },
    { "configure_light",       l_gfx_configure_light      },
    { "set_alpha_test",        l_gfx_set_alpha_test       },
    { "set_stencil_test",      l_gfx_set_stencil_test     },
    { "set_color_mask",        l_gfx_set_color_mask       },
    { "draw_blob_shadow",      l_gfx_draw_blob_shadow     },
    { "draw_colored_mesh",     l_gfx_draw_colored_mesh    },
    { "bind_lit_mesh",         l_gfx_bind_lit_mesh        },
    { "draw_bound_mesh",       l_gfx_draw_bound_mesh      },
    { "unbind_mesh",           l_gfx_unbind_mesh          },
    { "set_front_face",        l_gfx_set_front_face       },
    { "set_depth_func",        l_gfx_set_depth_func       },
    { "set_depth_mask",        l_gfx_set_depth_mask       },
    { "set_dither",            l_gfx_set_dither           },
    { "set_shade_model",       l_gfx_set_shade_model      },
    { "set_line_width",        l_gfx_set_line_width       },
    { "set_point_size",        l_gfx_set_point_size       },
    { "set_light_enabled",     l_gfx_set_light_enabled    },
    { "set_global_ambient",    l_gfx_set_global_ambient   },
    { "set_material",          l_gfx_set_material         },
    { "set_polygon_offset",    l_gfx_set_polygon_offset   },
    { "set_texture_2d",        l_gfx_set_texture_2d       },
    { "set_active_tex_unit",   l_gfx_set_active_tex_unit  },
    { "set_normalize_normals", l_gfx_set_normalize_normals},
    { "load_matrix",           l_gfx_load_matrix          },
    { "mult_matrix",           l_gfx_mult_matrix          },
    { "set_frustum",           l_gfx_set_frustum          },
    { "read_framebuffer",      l_gfx_read_fb              },
    { "mesh_unbind",           l_gfx_mesh_unbind          },
    { "set_perspective_fast",  l_gfx_set_persp_fast       },
    { "set_stencil_func",      l_gfx_set_stencil_func     },
    { "set_stencil_op",        l_gfx_set_stencil_op       },
    { "set_clip_plane",        l_gfx_set_clip_plane       },
    { "set_texture_env_mode",  l_gfx_set_tex_env_mode     },
    { "reset_texture_matrix",  l_gfx_reset_tex_mat        },
    { "translate_texture",     l_gfx_trans_tex            },
    { "scale_texture",         l_gfx_scale_tex            },
    { "set_point_sprites",     l_gfx_set_point_sprites    },
    { "set_matrix_palette",    l_gfx_set_mat_palette      },
    { "get_safe_area",         l_gfx_safe_area            },
    { "draw_billboard_3d",     l_gfx_draw_billboard       },
    { NULL,                    NULL                       }
};

int luaopen_zsdk_graphics(lua_State* L) {
    if (luaL_newmetatable(L, ZSDK_LUA_GL_MT))      { lua_pushvalue(L, -1); lua_setfield(L, -2, "__index"); zsdk_lua_register_funcs(L, kGlMethods);      } lua_pop(L, 1);
    if (luaL_newmetatable(L, ZSDK_LUA_TEX_MT))     { lua_pushvalue(L, -1); lua_setfield(L, -2, "__index"); zsdk_lua_register_funcs(L, kTexMethods);     } lua_pop(L, 1);
    if (luaL_newmetatable(L, ZSDK_LUA_MESH_MT))    { lua_pushvalue(L, -1); lua_setfield(L, -2, "__index"); zsdk_lua_register_funcs(L, kMeshMethods);    } lua_pop(L, 1);
    if (luaL_newmetatable(L, ZSDK_LUA_BATCH_MT))   { lua_pushvalue(L, -1); lua_setfield(L, -2, "__index"); zsdk_lua_register_funcs(L, kBatchMethods);   } lua_pop(L, 1);
    if (luaL_newmetatable(L, ZSDK_LUA_FRUSTUM_MT)) { lua_pushvalue(L, -1); lua_setfield(L, -2, "__index"); zsdk_lua_register_funcs(L, kFrustumMethods); } lua_pop(L, 1);

    lua_newtable(L);
    zsdk_lua_register_funcs(L, kGfxFuncs);
    lua_pushinteger(L, ZSDK_BLEND_OPAQUE);   lua_setfield(L, -2, "BLEND_OPAQUE");
    lua_pushinteger(L, ZSDK_BLEND_ALPHA);    lua_setfield(L, -2, "BLEND_ALPHA");
    lua_pushinteger(L, ZSDK_BLEND_ADDITIVE); lua_setfield(L, -2, "BLEND_ADDITIVE");
    lua_pushinteger(L, ZSDK_WRAP_CLAMP_TO_EDGE);   lua_setfield(L, -2, "WRAP_CLAMP_TO_EDGE");
    lua_pushinteger(L, ZSDK_WRAP_REPEAT);          lua_setfield(L, -2, "WRAP_REPEAT");
    lua_pushinteger(L, ZSDK_WRAP_MIRRORED_REPEAT); lua_setfield(L, -2, "WRAP_MIRRORED_REPEAT");
    lua_pushinteger(L, ZSDK_PAL4_RGB8);            lua_setfield(L, -2, "PAL4_RGB8");
    lua_pushinteger(L, ZSDK_PAL4_RGBA8);           lua_setfield(L, -2, "PAL4_RGBA8");
    lua_pushinteger(L, ZSDK_PAL4_RGB565);          lua_setfield(L, -2, "PAL4_RGB565");
    lua_pushinteger(L, ZSDK_PAL4_RGBA4);           lua_setfield(L, -2, "PAL4_RGBA4");
    lua_pushinteger(L, ZSDK_PAL4_RGB5_A1);         lua_setfield(L, -2, "PAL4_RGB5_A1");
    lua_pushinteger(L, ZSDK_PAL8_RGB8);            lua_setfield(L, -2, "PAL8_RGB8");
    lua_pushinteger(L, ZSDK_PAL8_RGBA8);           lua_setfield(L, -2, "PAL8_RGBA8");
    lua_pushinteger(L, ZSDK_PAL8_RGB565);          lua_setfield(L, -2, "PAL8_RGB565");
    lua_pushinteger(L, ZSDK_PAL8_RGBA4);           lua_setfield(L, -2, "PAL8_RGBA4");
    lua_pushinteger(L, ZSDK_PAL8_RGB5_A1);         lua_setfield(L, -2, "PAL8_RGB5_A1");
    return 1;
}
