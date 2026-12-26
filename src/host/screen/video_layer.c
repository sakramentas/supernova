/* SPDX-License-Identifier: MIT
 *
 * See video_layer.h.
 *
 * A picture comes as three planes, its brightness (Y) and two of colour (U and V) with half the
 * size. Each becomes a texture, and the shader turns them into red, green and blue. So the
 * processor only has to hand over the bytes as the decoder made them.
 */
#include "host/screen/video_layer.h"

#include "host/host.h"
#include "host/screen/gl.h"

enum { PLANES = 3 };

/* Texture unit 0 has the page, 1 to 3 have the planes. */
#define PLANE_UNIT(plane) (GL_TEXTURE0 + 1 + (GLenum)(plane))

/* Two sets in turn: one may still be in use for the last picture. */
enum { TEXTURE_SETS = 2 };

static struct {
  const MediaFrame *frame; /* belongs to the player */
  unsigned last_number;    /* of the last picture that was due */
  int place[4];
  int needs_upload;
} video;

static enum { NOT_SET_UP, READY, NOT_POSSIBLE } state;

static GLuint program;
static GLint video_area;
static GLint luma_range;
static GLint chroma_gain;

static struct {
  GLuint planes[PLANES];
  int stride; /* of what the textures have room for */
  int height;
} sets[TEXTURE_SETS];

static int current_set;

/* What was bound to the units 1 to 3 before us */
static GLint previous_textures[PLANES];

int video_layer_update(const MediaFrame *frame, const int place[4]) {
  int is_new = frame && frame->number != video.last_number;
  int appears = frame && !video.frame;
  int disappears = !frame && video.frame;
  int moves = frame && memcmp(place, video.place, sizeof video.place);
  if (is_new) {
    video.last_number = frame->number;
  }
  if (is_new || appears) {
    video.needs_upload = 1;
  }
  video.frame = frame;
  memcpy(video.place, place, sizeof video.place);
  return is_new || appears || disappears || moves;
}

/* ---- the program ---- */

/* video_area: xy scales a place on the page to a place in the video, zw is where the video begins.
 */
static const char VERTEX_SHADER[] = "attribute highp vec4 corner;"
                                    "uniform highp vec4 video_area;"
                                    "varying highp vec2 page_at, video_at;"
                                    "void main() {"
                                    "  page_at = corner.zw;"
                                    "  video_at = corner.zw * video_area.xy + video_area.zw;"
                                    "  gl_Position = vec4(corner.xy, 0.0, 1.0);"
                                    "}";

/* The colour to replace is one step of red, green and blue in RGB565: 1/31, 1/63 and 1/31. What
 * differs from it by less than 0.007 is the video. 0.50196 is 128/255, no colour in U and V. */
static const char FRAGMENT_SHADER[] =
    "uniform sampler2D page, plane_y, plane_u, plane_v;"
    "uniform highp vec4 luma_range, chroma_gain;"
    "varying highp vec2 page_at, video_at;"
    "void main() {"
    "  mediump vec3 color = texture2D(page, page_at).rgb;"
    "  mediump vec3 off = abs(color - vec3(0.03226, 0.01587, 0.03226));"
    "  mediump float y = (texture2D(plane_y, video_at).r - luma_range.x) * luma_range.y;"
    "  mediump float u = texture2D(plane_u, video_at).r - 0.50196;"
    "  mediump float v = texture2D(plane_v, video_at).r - 0.50196;"
    "  mediump vec3 video = vec3(y + chroma_gain.x * v,"
    "                            y - chroma_gain.y * u - chroma_gain.z * v,"
    "                            y + chroma_gain.w * u);"
    "  gl_FragColor = vec4(max(max(off.r, off.g), off.b) < 0.007 ? video : color, 1.0);"
    "}";

static int set_up(void) {
  static const char *const samplers[] = {"page", "plane_y", "plane_u", "plane_v"};
  program = gl_create_program(L"video", VERTEX_SHADER, FRAGMENT_SHADER);
  if (!program) {
    return NOT_POSSIBLE;
  }
  gl.UseProgram(program);
  for (int unit = 0; unit < 1 + PLANES; unit++) {
    gl.Uniform1i(gl.GetUniformLocation(program, samplers[unit]), unit);
  }
  video_area = gl.GetUniformLocation(program, "video_area");
  luma_range = gl.GetUniformLocation(program, "luma_range");
  chroma_gain = gl.GetUniformLocation(program, "chroma_gain");
  for (int set = 0; set < TEXTURE_SETS; set++) {
    gl.GenTextures(PLANES, sets[set].planes);
    for (int plane = 0; plane < PLANES; plane++) {
      gl_init_texture(sets[set].planes[plane], GL_LINEAR);
    }
  }
  return READY;
}

/* Where the video lies on the page, and which colours its numbers mean. */
static void set_uniforms(void) {
  const MediaFrame *frame = video.frame;
  float x = (float)video.place[0];
  float y = (float)video.place[1];
  float width = (float)video.place[2];
  float height = (float)video.place[3];
  /* The textures are as wide as a line in memory, which is often longer than the picture. */
  float used = (float)frame->width / (float)frame->stride[0];

  const float area[4] = {
      (float)SCREEN_W / width * used,
      (float)SCREEN_H / height,
      -x / width * used,
      -y / height,
  };
  gl.Uniform4fv(video_area, 1, area);

  /* Most videos use only 16..235 of 0..255 for brightness and 16..240 for colour. */
  static const float FULL_RANGE[4] = {0.f, 1.f};
  static const float LIMITED_RANGE[4] = {0.062745f, 1.16438f}; /* 16 / 255, 255 / 219 */
  gl.Uniform4fv(luma_range, 1, frame->full_range ? FULL_RANGE : LIMITED_RANGE);

  /* Red from V; green from U and V; blue from U */
  static const float BT601[4] = {1.402f, .34414f, .71414f, 1.772f};
  static const float BT709[4] = {1.5748f, .1873f, .4681f, 1.8556f};
  const float *matrix = frame->bt709 ? BT709 : BT601;
  float gain = frame->full_range ? 1.f : 1.13839f; /* 255 / 224 */
  const float chroma[4] = {matrix[0] * gain, matrix[1] * gain, matrix[2] * gain, matrix[3] * gain};
  gl.Uniform4fv(chroma_gain, 1, chroma);
}

/* ---- the textures ---- */

static void upload_picture(void) {
  const MediaFrame *frame = video.frame;
  current_set = (current_set + 1) % TEXTURE_SETS;
  int same_size =
      sets[current_set].stride == frame->stride[0] && sets[current_set].height == frame->height;
  gl.PixelStorei(GL_UNPACK_ALIGNMENT, 1);
  for (int plane = 0; plane < PLANES; plane++) {
    int width = plane == 0 ? frame->stride[0] : frame->stride[1];
    int height = plane == 0 ? frame->height : frame->chroma_height;
    gl.ActiveTexture(PLANE_UNIT(plane));
    gl.BindTexture(GL_TEXTURE_2D, sets[current_set].planes[plane]);
    if (same_size) {
      gl.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_LUMINANCE, GL_UNSIGNED_BYTE,
                       frame->plane[plane]);
    } else {
      gl.TexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, width, height, 0, GL_LUMINANCE,
                    GL_UNSIGNED_BYTE, frame->plane[plane]);
    }
  }
  sets[current_set].stride = frame->stride[0];
  sets[current_set].height = frame->height;
}

static void bind_planes(const GLuint textures[PLANES]) {
  for (int plane = 0; plane < PLANES; plane++) {
    gl.ActiveTexture(PLANE_UNIT(plane));
    gl.BindTexture(GL_TEXTURE_2D, textures[plane]);
  }
}

static void note_previous_textures(void) {
  for (int plane = 0; plane < PLANES; plane++) {
    gl.ActiveTexture(PLANE_UNIT(plane));
    gl.GetIntegerv(GL_TEXTURE_BINDING_2D, &previous_textures[plane]);
  }
}

/* ---- drawing ---- */

static void log_first_picture(void) {
  const MediaFrame *frame = video.frame;
  ihu_log(L"[screen] a video, %d x %d of %d, at %d,%d %d x %d, %s, OpenGL error %u", frame->width,
          frame->height, frame->stride[0], video.place[0], video.place[1], video.place[2],
          video.place[3], state == READY ? L"ready" : L"cannot be shown", gl.GetError());
}

static int is_seen(void) {
  return video.frame && video.frame->stride[0] > 0 && video.place[2] > 0 && video.place[3] > 0;
}

int video_layer_begin(void) {
  if (state == NOT_POSSIBLE || !is_seen()) {
    return 0;
  }
  note_previous_textures();
  int is_first = state == NOT_SET_UP;
  if (is_first) {
    state = set_up();
  }
  if (state == READY) {
    if (video.needs_upload) {
      upload_picture();
      video.needs_upload = 0;
    }
    bind_planes(sets[current_set].planes);
    gl.UseProgram(program);
    set_uniforms();
  }
  if (is_first) {
    log_first_picture();
  }
  if (state != READY) {
    video_layer_end();
    return 0;
  }
  gl.ActiveTexture(GL_TEXTURE0);
  return 1;
}

void video_layer_end(void) {
  bind_planes((const GLuint *)previous_textures);
  gl.ActiveTexture(GL_TEXTURE0);
}
