/* SPDX-License-Identifier: MIT
 *
 * See screen.h. Based on screen.c of AYastrebov's sensus-apps (MIT).
 *
 * The page is one texture of the size of the screen, of which the tile shows the upper left part.
 * Only the lines that have changed are uploaded.
 */
#include "host/screen/screen.h"

#include "abi/media_api.h"
#include "host/host.h"
#include "host/screen/gl.h"
#include "host/screen/video_layer.h"

static unsigned short pixels[SCREEN_W * SCREEN_H];

static struct {
  int x, y;
  int width, height;
} place;

/* The lines that the texture does not have yet: from up to, but not including, to */
static struct {
  int from, to;
} dirty;

static enum { NOT_SET_UP, READY, NOT_POSSIBLE } state;

static GLuint program;
static GLuint texture;

int screen_load(void) {
  return gl_load();
}

void screen_place(int x, int y, int width, int height) {
  place.x = x;
  place.y = y;
  place.width = width;
  place.height = height;
  dirty.from = 0;
  dirty.to = height;
}

static void add_dirty_lines(int from, int to) {
  if (dirty.from >= dirty.to) {
    dirty.from = from;
    dirty.to = to;
    return;
  }
  if (from < dirty.from) {
    dirty.from = from;
  }
  if (to > dirty.to) {
    dirty.to = to;
  }
}

int screen_refresh(void) {
  int from = 0;
  int to = 0;
  int video_place[4];
  int page_changed = app_draw(pixels, SCREEN_W, SCREEN_H, &from, &to);
  const MediaFrame *frame = app_video_frame(video_place);
  int video_changed = video_layer_update(frame, video_place);
  if (page_changed && from < to) {
    add_dirty_lines(from, to);
  }
  return page_changed || video_changed;
}

/* ---- drawing ---- */

static const char VERTEX_SHADER[] = "attribute highp vec4 corner;"
                                    "varying highp vec2 page_at;"
                                    "void main() {"
                                    "  page_at = corner.zw;"
                                    "  gl_Position = vec4(corner.xy, 0.0, 1.0);"
                                    "}";

static const char FRAGMENT_SHADER[] = "uniform sampler2D page;"
                                      "varying highp vec2 page_at;"
                                      "void main() {"
                                      "  gl_FragColor = vec4(texture2D(page, page_at).rgb, 1.0);"
                                      "}";

static int set_up(void) {
  program = gl_create_program(L"page", VERTEX_SHADER, FRAGMENT_SHADER);
  if (!program) {
    return NOT_POSSIBLE;
  }
  gl.GenTextures(1, &texture);
  gl_init_texture(texture, GL_NEAREST);
  gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGB, SCREEN_W, SCREEN_H, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5,
                pixels);
  return READY;
}

static void upload_dirty_lines(void) {
  if (dirty.from < dirty.to) {
    gl.TexSubImage2D(GL_TEXTURE_2D, 0, 0, dirty.from, SCREEN_W, dirty.to - dirty.from, GL_RGB,
                     GL_UNSIGNED_SHORT_5_6_5, pixels + dirty.from * SCREEN_W);
  }
  dirty.from = 0;
  dirty.to = 0;
}

/* Two triangles over the whole tile. window_height: OpenGL counts lines from the bottom. */
static void draw_tile(int window_height) {
  float right = (float)place.width / SCREEN_W;
  float bottom = (float)place.height / SCREEN_H;
  /* Each corner: x and y on the screen, then x and y in the texture */
  static float corners[4][4] = {{-1, 1, 0, 0}, {1, 1, 0, 0}, {-1, -1, 0, 0}, {1, -1, 0, 0}};
  corners[1][2] = right;
  corners[2][3] = bottom;
  corners[3][2] = right;
  corners[3][3] = bottom;
  gl.BindBuffer(GL_ARRAY_BUFFER, 0);
  gl.Viewport(place.x, window_height - place.y - place.height, place.width, place.height);
  gl.EnableVertexAttribArray(0);
  gl.VertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 0, corners);
  gl.DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

static void draw_page_and_video(int window_height) {
  gl.BindTexture(GL_TEXTURE_2D, texture);
  upload_dirty_lines();
  int with_video = video_layer_begin();
  if (!with_video) {
    gl.UseProgram(program);
  }
  gl.BindTexture(GL_TEXTURE_2D, texture);
  draw_tile(window_height);
  if (with_video) {
    video_layer_end();
  }
}

void screen_draw(void) {
  if (state == NOT_POSSIBLE || place.width <= 0 || place.height <= 0) {
    return;
  }
  GlState qt;
  gl_state_save(&qt);
  gl.PixelStorei(GL_UNPACK_ALIGNMENT, 2);
  int is_first = state == NOT_SET_UP;
  if (is_first) {
    state = set_up();
  }
  if (state == READY) {
    draw_page_and_video(qt.viewport[3]);
    if (is_first) {
      ihu_log(L"[screen] first picture, window %d x %d, OpenGL error %u", qt.viewport[2],
              qt.viewport[3], gl.GetError());
    }
  }
  gl_state_restore(&qt);
}
