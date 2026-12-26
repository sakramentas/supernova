/* SPDX-License-Identifier: MIT
 *
 * OpenGL ES 2 as this program uses it: the functions, found by name while the program runs, and
 * helpers for shaders, textures and Qt's state.
 *
 * The unit's library takes floats in integer registers, while our compiler passes them in floating
 * point registers. So no function that takes a float by value is used; pointers to floats are
 * fine.
 */
#pragma once

#include <ihu/ihu.h>
#include <ihu/gles2.h>

/* Not in the SDK's header */
enum {
  GL_TEXTURE_BINDING_2D = 0x8069,
  GL_ACTIVE_TEXTURE = 0x84E0,
  GL_VERTEX_ATTRIB_ARRAY_ENABLED = 0x8622,
  GL_ARRAY_BUFFER_BINDING = 0x8894,
  GL_CURRENT_PROGRAM = 0x8B8D,
};

/* X(result, name without "gl", arguments) */
/* clang-format off */
#define GL_FUNCTIONS(X)                                                                            \
  X(void, ActiveTexture, (GLenum unit))                                                            \
  X(void, AttachShader, (GLuint program, GLuint shader))                                           \
  X(void, BindAttribLocation, (GLuint program, GLuint index, const char *name))                    \
  X(void, BindBuffer, (GLenum target, GLuint buffer))                                              \
  X(void, BindTexture, (GLenum target, GLuint texture))                                            \
  X(void, CompileShader, (GLuint shader))                                                          \
  X(GLuint, CreateProgram, (void))                                                                 \
  X(GLuint, CreateShader, (GLenum type))                                                           \
  X(void, Disable, (GLenum capability))                                                            \
  X(void, DisableVertexAttribArray, (GLuint index))                                                \
  X(void, DrawArrays, (GLenum mode, GLint first, GLsizei count))                                   \
  X(void, Enable, (GLenum capability))                                                             \
  X(void, EnableVertexAttribArray, (GLuint index))                                                 \
  X(void, GenTextures, (GLsizei count, GLuint *textures))                                          \
  X(GLenum, GetError, (void))                                                                      \
  X(void, GetIntegerv, (GLenum name, GLint *values))                                               \
  X(void, GetProgramiv, (GLuint program, GLenum name, GLint *values))                              \
  X(void, GetShaderiv, (GLuint shader, GLenum name, GLint *values))                                \
  X(GLint, GetUniformLocation, (GLuint program, const char *name))                                 \
  X(void, GetVertexAttribiv, (GLuint index, GLenum name, GLint *values))                           \
  X(GLboolean, IsEnabled, (GLenum capability))                                                     \
  X(void, LinkProgram, (GLuint program))                                                           \
  X(void, PixelStorei, (GLenum name, GLint value))                                                 \
  X(void, ShaderSource, (GLuint shader, GLsizei count, const char *const *text, const GLint *))    \
  X(void, TexImage2D, (GLenum target, GLint level, GLint format, GLsizei width, GLsizei height,    \
                       GLint border, GLenum data_format, GLenum data_type, const void *pixels))    \
  X(void, TexParameteri, (GLenum target, GLenum name, GLint value))                                \
  X(void, TexSubImage2D, (GLenum target, GLint level, GLint x, GLint y, GLsizei width,             \
                          GLsizei height, GLenum data_format, GLenum data_type,                    \
                          const void *pixels))                                                     \
  X(void, Uniform1i, (GLint location, GLint value))                                                \
  X(void, Uniform4fv, (GLint location, GLsizei count, const float *values))                        \
  X(void, UseProgram, (GLuint program))                                                            \
  X(void, VertexAttribPointer, (GLuint index, GLint size, GLenum type, GLboolean normalized,       \
                                GLsizei stride, const void *pointer))                              \
  X(void, Viewport, (GLint x, GLint y, GLsizei width, GLsizei height))
/* clang-format on */

/* gl.DrawArrays(...) is glDrawArrays(...). Valid after gl_load. */
typedef struct GlFunctions {
#define X(result, name, arguments) result(*name) arguments;
  GL_FUNCTIONS(X)
#undef X
} GlFunctions;

extern GlFunctions gl;

/* Returns 1 if all functions were found. */
int gl_load(void);

/* Compiles and links two shaders; "corner" in the vertex shader becomes attribute 0. Returns 0 if
 * that fails, and the log says why. name is for the log. */
GLuint gl_create_program(const wchar_t *name, const char *vertex_shader,
                         const char *fragment_shader);

/* Sets up a texture without data and leaves it bound. filter: GL_NEAREST or GL_LINEAR. */
void gl_init_texture(GLuint texture, GLint filter);

/* We draw in Qt's own context. These are the settings that our drawing changes, and every one is
 * put back. */
enum { GL_STATE_SWITCHES = 5 };

typedef struct GlState {
  GLint viewport[4];
  GLint program;
  GLint array_buffer;
  GLint unpack_alignment;
  GLint active_texture;
  GLint texture; /* bound to unit 0 */
  GLint attribute_enabled;
  GLboolean enabled[GL_STATE_SWITCHES];
} GlState;

/* Notes the settings, then turns off blending, tests and culling and selects texture unit 0. */
void gl_state_save(GlState *state);
void gl_state_restore(const GlState *state);
