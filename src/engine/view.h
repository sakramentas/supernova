// SPDX-License-Identifier: MIT
//
// The page as the rest of the engine sees it: HTML and CSS go in as text, finished lines of RGB565
// pixels come out. In between the view lays the document out, scrolls it and tells which element
// is at a place. It runs no scripts and fetches nothing.
//
// Elements are known by the number of their node, which the runtime writes into the attribute
// data-n of every tag. 0 is no node.
//
// Everything here belongs to the engine thread. How a page becomes pixels is told in
// docs/architecture/rendering.md.
#pragma once
#include <algorithm>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <litehtml.h>
#include <plutovg.h>

#include "engine/render/band_cache.h"
#include "engine/render/images.h"
#include "engine/render/page_painter.h"
#include "engine/render/page_styles.h"
#include "engine/render/text_finder.h"
#include "engine/render/video_places.h"
#include "engine/render/viewport_layers.h"
#include "engine/text.h"

class View {
public:
  using element_ptr = litehtml::element::ptr;

  // ---- the document ----

  // The size of the window in which the page is shown.
  void resize(int width, int height);

  // Pixels of the window for one pixel of CSS. set_html() has to follow; then the text in the
  // middle of the window is there again.
  void set_zoom(float zoom);

  float zoom() const { return zoom_; }

  // The style sheets of the page. What changes there counts from the next set_html() on.
  PageStyles &styles() { return styles_; }

  // Replaces the whole document. layout() has to follow. Boxes that scroll within the page keep
  // their places if their nodes are still there.
  void set_html(const char *html, unsigned size);

  void layout();

  // The last layout() was broken off by litehtml::layout_must_stop: a part of the page is missing.
  bool layout_is_incomplete() const { return layout_is_incomplete_; }

  // An answer to `wanted_images`: the file, or no data if it did not come. layout() has to follow.
  const Image *completed_image(const std::string &url) const { return images_.completed(url); }

  struct Movement {
    int node;
    float old_left, old_top, left, top;
  };

  bool move_boxes(const std::vector<Movement> &moves);
  enum class Change { Snapshot, Paint, Layout };
  Change replace_words(const std::vector<std::pair<int, std::string>> &words);

  void clear_canvases() { images_.clear_canvases(); }

  CanvasResult canvas(int id, const char *op, const float *values, const char *color, float opacity,
                      float line_width, unsigned char *pixels, size_t length, const char *source) {
    const auto result =
        images_.canvas(id, op, values, color, opacity, line_width, pixels, length, source);
    if (result == CanvasResult::Changed) {
      bands_.page_changed();
      layers_.invalidate();
    }
    return result;
  }

  bool set_image(const std::string &url, const void *data, unsigned size);

  float document_height() const { return doc_ ? (float)doc_->height() : 0; }

  // ---- scrolling and touch; places are pixels of the window ----

  void scroll_to(float y);

  // A finger at x, y moves the content by `dy`: that of the innermost box there that can scroll,
  // else the page. Returns false if there was nothing to move.
  bool scroll_by(float x, float y, float dy);

  // The node of the innermost element at this place.
  int node_at(float x, float y);

  // The border box of a node or element as x, y, width, height. False if it has none.
  bool node_box(int node, float out[4]);
  bool element_box(const element_ptr &element, float out[4]);

  // What a finger on this node presses: the link, button... that it belongs to, or null.
  element_ptr pressable_ancestor(int node);

  // ---- find in page ----

  // Marks these words wherever they stand and scrolls to the first place below the line that was at
  // the window's upper edge when the search began. "" ends it.
  void find(const std::string &words);
  // Scrolls to another of the places: 1 is the next one, -1 the one before.
  void find_next(int steps);

  const TextFinder &finder() const { return finder_; }

  // ---- the playing <video> or <audio> ----

  // `width` and `height` of its pictures are 0 as long as they are not known.
  void set_video(int node, int width, int height);

  // Where the picture of the video is, or the whole <audio> element, as x, y, width, height.
  // False if it has no place in the page.
  bool video_rect(int out[4], bool *controls, bool *audio_only);

  // ---- painting ----

  // Brings the window's lines 0 to `lines` - 1 up to date in `out`, RGB565 with `stride` pixels per
  // line. `out` must hold what the calls before have written. Returns false if nothing had to be
  // done, else `from` and `to` say which lines are new.
  bool paint(unsigned short *out, unsigned stride, int lines, int *from, int *to);

  // Writes lines once more that paint() has given before, for example where the keyboard was.
  void copy_lines(unsigned short *out, unsigned stride, int from, int to);

  // The next paint() gives all lines, because `out` has lost them.
  void invalidate() { shown_top_ = -1; }

  // Uses a quiet moment to paint a few bands next to the window, so that scrolling finds them
  // ready. Returns true if there may be more to do.
  bool paint_ahead();

  // For tests: compares the lines in `pixels` with the same lines painted from nothing. Returns
  // the number of lines that are wrong, that is, where the cache kept something outdated.
  int count_wrong_pixels(const unsigned short *pixels, unsigned stride, int lines);

  // ---- state ----

  int width = 0;
  int height = 0;

  // So many lines at the lower end of the window are covered by the keyboard. The page can be
  // scrolled further by as much.
  int bottom_inset = 0;

  // The page's line at the upper edge of the window, a whole number.
  float scroll_top = 0;

  unsigned node_count = 0;

  // Addresses of pictures that the page names and nobody has given yet. The owner of the view
  // fetches them, empties the list and calls set_image().
  std::vector<std::string> wanted_images;

  // The engine's own note: for which video and width it has called layout().
  int laid_out_video = 0;

  // How often the page, or something in it, has been scrolled.
  unsigned times_scrolled = 0;

  // How many bands paint() and paint_ahead() have painted so far, for tests.
  unsigned bands_drawn = 0;

private:
  void register_elements(const element_ptr &element);
  element_ptr find_element(int node) const;
  void remember_inner_scrolling();
  void remember_middle();
  void return_to_middle();
  void show_current_match();

  bool layout_is_incomplete_ = false;

  // The order matters: documents use the painter up to their end.
  ImageStore images_{wanted_images};
  VideoPlaces videos_;
  TextFinder finder_;
  float search_start_ = 0; // the page's line from which find() looks for the first place
  PagePainter painter_{images_, videos_, finder_};
  PageStyles styles_{painter_};
  BandCache bands_{painter_};
  litehtml::document::ptr doc_;

  std::unordered_map<int, std::weak_ptr<litehtml::element>> elements_; // by the number of the node
  std::unordered_map<int, float> inner_scroll_tops_; // from set_html() to layout(), by node

  float zoom_ = 1;
  float document_zoom_ = 1; // the zoom with which `doc_` was read

  // From set_zoom() to layout(): this node is in the middle of the window, which divides it at
  // `share` of its height. 0 is none.
  struct {
    int node = 0;
    float share = 0;
  } middle_;

  // Something stays in its place while the page scrolls.
  ViewportLayers layers_;
  bool has_fixed_elements_ = false;

  // What `out` had after the last paint(): the page's line at the top and the number of lines.
  // A top of -1 means nothing.
  int shown_top_ = -1;
  int shown_lines_ = 0;
};
