/* SPDX-License-Identifier: MIT
 *
 * See gl.h. Based on screen.c of AYastrebov's sensus-apps (MIT).
 */
#include "host/screen/gl.h"

#include "host/system/library.h"

GlFunctions gl;

int gl_load(void) {
  static const LibraryFunction functions[] = {
#define X(result, name, arguments) {&gl.name, L"gl" L## #name},
      GL_FUNCTIONS(X)
#undef X
  };
  return LIBRARY_LOAD(L"screen", L"libGLESv2.dll", functions) == LIBRARY_COMPLETE;
}

static GLuint compile_shader(GLenum type, const char *text) {
  GLint compiled = 0;
  GLuint shader = gl.CreateShader(type);
  gl.ShaderSource(shader, 1, &text, 0);
  gl.CompileShader(shader);
  gl.GetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
  if (!compiled) {
    ihu_log(L"[screen] shader %x does not compile", type);
    return 0;
  }
  return shader;
}

GLuint gl_create_program(const wchar_t *name, const char *vertex_shader,
                         const char *fragment_shader) {
  GLint linked = 0;
  GLuint vertex = compile_shader(GL_VERTEX_SHADER, vertex_shader);
  GLuint fragment = compile_shader(GL_FRAGMENT_SHADER, fragment_shader);
  if (!vertex || !fragment) {
    return 0;
  }
  GLuint program = gl.CreateProgram();
  gl.AttachShader(program, vertex);
  gl.AttachShader(program, fragment);
  gl.BindAttribLocation(program, 0, "corner");
  gl.LinkProgram(program);
  gl.GetProgramiv(program, GL_LINK_STATUS, &linked);
  if (!linked) {
    ihu_log(L"[screen] the program for the %s does not link", name);
    return 0;
  }
  return program;
}

void gl_init_texture(GLuint texture, GLint filter) {
  gl.BindTexture(GL_TEXTURE_2D, texture);
  gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
  gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
  gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

static const GLenum switches[GL_STATE_SWITCHES] = {
    GL_BLEND, GL_DEPTH_TEST, GL_SCISSOR_TEST, GL_CULL_FACE, GL_STENCIL_TEST,
};

void gl_state_save(GlState *state) {
  gl.GetIntegerv(GL_VIEWPORT, state->viewport);
  gl.GetIntegerv(GL_CURRENT_PROGRAM, &state->program);
  gl.GetIntegerv(GL_ARRAY_BUFFER_BINDING, &state->array_buffer);
  gl.GetIntegerv(GL_UNPACK_ALIGNMENT, &state->unpack_alignment);
  gl.GetIntegerv(GL_ACTIVE_TEXTURE, &state->active_texture);
  gl.ActiveTexture(GL_TEXTURE0);
  gl.GetIntegerv(GL_TEXTURE_BINDING_2D, &state->texture);
  gl.GetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &state->attribute_enabled);
  for (int i = 0; i < GL_STATE_SWITCHES; i++) {
    state->enabled[i] = gl.IsEnabled(switches[i]);
    if (state->enabled[i]) {
      gl.Disable(switches[i]);
    }
  }
}

void gl_state_restore(const GlState *state) {
  if (!state->attribute_enabled) {
    gl.DisableVertexAttribArray(0);
  }
  for (int i = 0; i < GL_STATE_SWITCHES; i++) {
    if (state->enabled[i]) {
      gl.Enable(switches[i]);
    }
  }
  gl.PixelStorei(GL_UNPACK_ALIGNMENT, state->unpack_alignment);
  gl.ActiveTexture(GL_TEXTURE0);
  gl.BindTexture(GL_TEXTURE_2D, (GLuint)state->texture);
  gl.ActiveTexture((GLenum)state->active_texture);
  gl.BindBuffer(GL_ARRAY_BUFFER, (GLuint)state->array_buffer);
  gl.UseProgram((GLuint)state->program);
  gl.Viewport(state->viewport[0], state->viewport[1], state->viewport[2], state->viewport[3]);
}
