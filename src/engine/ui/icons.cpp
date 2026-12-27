// SPDX-License-Identifier: MIT
#include "engine/ui/icons.h"
#include <cmath>
#include <initializer_list>

namespace {

constexpr float LINE_WIDTH = 2.8f;
constexpr float PI = 3.14159265f;

struct Point {
  float x, y;
};

// Draws around a middle, so that the shapes below can be written down as plain numbers.
class IconPen {
public:
  IconPen(plutovg_canvas_t *canvas, float x, float y) : canvas_(canvas), x_(x), y_(y) {}

  void lines(std::initializer_list<Point> points) {
    bool first = true;
    for (const Point &p : points) {
      if (first) {
        plutovg_canvas_move_to(canvas_, x_ + p.x, y_ + p.y);
      } else {
        plutovg_canvas_line_to(canvas_, x_ + p.x, y_ + p.y);
      }
      first = false;
    }
  }

  void shape(std::initializer_list<Point> points) {
    lines(points);
    plutovg_canvas_close_path(canvas_);
  }

  void arc(float x, float y, float radius, float from, float to) {
    plutovg_canvas_arc(canvas_, x_ + x, y_ + y, radius, from, to, false);
  }

  void circle(float x, float y, float radius) {
    plutovg_canvas_circle(canvas_, x_ + x, y_ + y, radius);
  }

  void round_rect(float x, float y, float w, float h, float radius) {
    plutovg_canvas_round_rect(canvas_, x_ + x, y_ + y, w, h, radius, radius);
  }

  void five_pointed_star(float outer, float inner) {
    for (int i = 0; i < 10; i++) {
      float angle = -PI / 2 + i * PI / 5;
      float radius = i % 2 ? inner : outer;
      float x = x_ + radius * cosf(angle), y = y_ + radius * sinf(angle);
      if (i == 0) {
        plutovg_canvas_move_to(canvas_, x, y);
      } else {
        plutovg_canvas_line_to(canvas_, x, y);
      }
    }
    plutovg_canvas_close_path(canvas_);
  }

  void stroke() { plutovg_canvas_stroke(canvas_); }

  void fill() { plutovg_canvas_fill(canvas_); }

private:
  plutovg_canvas_t *canvas_;
  float x_, y_;
};

void draw_loudspeaker(IconPen &pen) {
  pen.shape({{-13, -5}, {-7, -5}, {1, -12}, {1, 12}, {-7, 5}, {-13, 5}});
  pen.fill();
}

} // namespace

void draw_icon(plutovg_canvas_t *canvas, Icon icon, float x, float y, uint32_t argb) {
  plutovg_canvas_set_rgba(canvas, (argb >> 16 & 255) / 255.f, (argb >> 8 & 255) / 255.f,
                          (argb & 255) / 255.f, (argb >> 24) / 255.f);
  plutovg_canvas_set_line_width(canvas, LINE_WIDTH);
  plutovg_canvas_set_line_cap(canvas, PLUTOVG_LINE_CAP_ROUND);
  plutovg_canvas_set_line_join(canvas, PLUTOVG_LINE_JOIN_ROUND);

  IconPen pen(canvas, x, y);
  switch (icon) {
  case Icon::Back:
    pen.lines({{5, -12}, {-7, 0}, {5, 12}});
    pen.stroke();
    break;
  case Icon::Home:
    pen.shape(
        {{-13, -2}, {0, -13}, {13, -2}, {13, 13}, {5, 13}, {5, 4}, {-5, 4}, {-5, 13}, {-13, 13}});
    pen.stroke();
    break;
  case Icon::Reload:
    pen.arc(0, 0, 11, -.5f, 4.6f);
    pen.stroke();
    pen.shape({{1, -17}, {1, -5}, {9, -11}});
    pen.fill();
    break;
  case Icon::Close:
    pen.lines({{-10, -10}, {10, 10}});
    pen.lines({{10, -10}, {-10, 10}});
    pen.stroke();
    break;
  case Icon::ChevronUp:
    pen.lines({{-11, 6}, {0, -6}, {11, 6}});
    pen.stroke();
    break;
  case Icon::Pin:
    pen.lines({{-6, -13}, {6, -13}});
    pen.lines({{-4, -13}, {-4, -3}, {-9, 4}, {9, 4}, {4, -3}, {4, -13}});
    pen.lines({{0, 4}, {0, 14}});
    pen.stroke();
    break;
  case Icon::ChevronDown:
    pen.lines({{-11, -6}, {0, 6}, {11, -6}});
    pen.stroke();
    break;
  case Icon::EnterFullScreen:
    pen.lines({{-12, -4}, {-12, -12}, {-4, -12}});
    pen.lines({{4, -12}, {12, -12}, {12, -4}});
    pen.lines({{12, 4}, {12, 12}, {4, 12}});
    pen.lines({{-4, 12}, {-12, 12}, {-12, 4}});
    pen.stroke();
    break;
  case Icon::LeaveFullScreen:
    pen.lines({{-4, -12}, {-4, -4}, {-12, -4}});
    pen.lines({{12, -4}, {4, -4}, {4, -12}});
    pen.lines({{4, 12}, {4, 4}, {12, 4}});
    pen.lines({{-12, 4}, {-4, 4}, {-4, 12}});
    pen.stroke();
    break;
  case Icon::Star:
    pen.five_pointed_star(15, 7);
    pen.stroke();
    break;
  case Icon::StarFilled:
    pen.five_pointed_star(15, 7);
    pen.fill();
    break;
  case Icon::Media:
    pen.round_rect(-15, -12, 30, 24, 5);
    pen.stroke();
    pen.shape({{-4, -6}, {6, 0}, {-4, 6}});
    pen.stroke();
    break;
  case Icon::Settings: {
    // three sliders; the lines stop at the knobs
    const Point knobs[] = {{-5, -11}, {5, 0}, {-5, 11}};
    for (const Point &knob : knobs) {
      pen.lines({{-14, knob.y}, {knob.x - 4, knob.y}});
      pen.lines({{knob.x + 4, knob.y}, {14, knob.y}});
      pen.stroke();
      pen.circle(knob.x, knob.y, 4);
      pen.stroke();
    }
    break;
  }
  case Icon::Menu:
    for (float y : {-10.f, 0.f, 10.f}) {
      pen.circle(0, y, 2.7f);
    }
    pen.fill();
    break;
  case Icon::Zoom:
    pen.lines({{-7, -3}, {1, -3}});
    pen.lines({{-3, -7}, {-3, 1}});
    pen.stroke();
    [[fallthrough]];
  case Icon::Search:
    pen.circle(-3, -3, 10);
    pen.stroke();
    pen.lines({{4.5f, 4.5f}, {13, 13}});
    pen.stroke();
    break;
  case Icon::Screen:
    pen.round_rect(-14, -12, 28, 19, 3);
    pen.stroke();
    pen.lines({{0, 7}, {0, 13}});
    pen.lines({{-7, 13}, {7, 13}});
    pen.stroke();
    break;
  case Icon::Backspace:
    pen.shape({{-15, 0}, {-6, -10}, {14, -10}, {14, 10}, {-6, 10}});
    pen.lines({{0, -4}, {8, 4}});
    pen.lines({{8, -4}, {0, 4}});
    pen.stroke();
    break;
  case Icon::Shift:
  case Icon::ShiftLocked:
    pen.shape({{0, -12}, {-12, 1}, {-5, 1}, {-5, 11}, {5, 11}, {5, 1}, {12, 1}});
    if (icon == Icon::ShiftLocked) {
      pen.fill();
    } else {
      pen.stroke();
    }
    break;
  case Icon::Play:
    pen.shape({{-9, -14}, {15, 0}, {-9, 14}});
    pen.fill();
    break;
  case Icon::Pause:
    pen.round_rect(-11, -13, 7, 26, 1);
    pen.round_rect(4, -13, 7, 26, 1);
    pen.fill();
    break;
  case Icon::Sound:
    draw_loudspeaker(pen);
    pen.arc(2, 0, 8, -.9f, .9f);
    pen.stroke();
    pen.arc(2, 0, 14, -.9f, .9f);
    pen.stroke();
    break;
  case Icon::Muted:
    draw_loudspeaker(pen);
    pen.lines({{7, -5}, {15, 5}});
    pen.lines({{15, -5}, {7, 5}});
    pen.stroke();
    break;
  }
}
