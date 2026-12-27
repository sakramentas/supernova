// SPDX-License-Identifier: MIT
//
// Paints the page. litehtml knows which rectangles, words and pictures a page consists of and
// where they are; it calls the functions of its `document_container` for each of them, and this
// class is ours.
//
// The page is painted in passes: litehtml walks through the elements that touch some bands, in the
// order in which they cover each other. A pass either draws, or it only measures: then each item
// leaves its ItemHash in the bands that it touches and nothing is drawn. Every callback therefore
// follows the same pattern:
//
//   if (!begin_item(box, clip, hash of everything that has an influence on the look)) {
//     return;  // measured, or outside of the bands
//   }
//   ... draw ...
//
// The callbacks are spread over several files: page_painter.cpp has the passes, clips, layers and
// transforms, paint_text.cpp fonts, words and list markers, paint_boxes.cpp backgrounds, borders
// and shadows, paint_gradients.cpp gradients, paint_images.cpp pictures, icons and the places of
// videos, paint_controls.cpp check boxes and the like.
//
// Unless said otherwise all places are pixels of the window, with y = 0 at the page's upper edge
// there, as litehtml gives them.
#pragma once
#include "engine/render/paint_pass.h"
#include <cstdint>
#include <string>
#include <vector>

#include <litehtml.h>
#include <plutovg.h>

#include "engine/render/band_cache.h"
#include "engine/render/images.h"
#include "engine/render/item_hash.h"
#include "engine/render/layer_stack.h"
#include "engine/render/text_finder.h"
#include "engine/render/video_places.h"
#include "engine/text.h"

class PagePainter final : public litehtml::document_container, public BandSource {
public:
  using clipping = litehtml::clipping;
  using Layer = litehtml::background_layer;
  using pixel_t = litehtml::pixel_t;
  using position = litehtml::position;
  using uint_ptr = litehtml::uint_ptr;
  using web_color = litehtml::web_color;

  // All of them have to live as long as the painter.
  PagePainter(ImageStore &images, VideoPlaces &videos, TextFinder &finder)
      : images_(images), videos_(videos), finder_(finder) {}

  // The size of the window.
  void resize(int width, int height);

  // What the following passes paint. `document` may be null; then the page is white.
  // `scroll_top` is a whole number.
  void set_page(litehtml::document *document, float scroll_top);

  // The same scroll position for questions about places, between two passes.
  void set_scroll_top(float scroll_top) { scroll_top_ = scroll_top; }

  // Pixels of the window for one pixel of CSS. Lengths in style sheets have been multiplied by it
  // already; the sizes that are not from a style sheet are multiplied here.
  void set_zoom(float zoom) { zoom_ = zoom; }

  void set_pass(const PaintPass *pass) { pass_ = pass; }

  // Paints an element with all that belongs to it, apart from the rest of the page: the window's
  // lines `top` to `top + lines` - 1. Returns their pixels, ARGB, line after line.
  const uint32_t *draw_layer(const std::shared_ptr<litehtml::render_item> &item, float x, float y,
                             int top, int lines);

  // The part of these lines that draw_layer would paint: with shadows, menus that hang out of the
  // element and whatever else. y0 >= y1 if it is nothing.
  ClipRect measure_layer(const std::shared_ptr<litehtml::render_item> &item, float x, float y,
                         int top, int lines);

  // ---- BandSource ----
  void measure_bands(int first, int last, std::vector<uint64_t> &hashes) override;
  const uint32_t *draw_bands(int first, int last) override;

  // ---- litehtml::document_container: what the container is like ----
  pixel_t pt_to_px(float pt) const override { return pt * 96 / 72; }

  pixel_t get_default_font_size() const override { return 16 * zoom_; }

  const char *get_default_font_name() const override { return "Inter"; }

  void get_viewport(position &viewport) const override;
  void get_media_features(litehtml::media_features &media) const override;
  void get_language(std::string &language, std::string &culture) const override;

  // Larger than usual: they are for fingers.
  litehtml::size get_checkbox_size() const override { return css_size(22, 22); }

  litehtml::size get_radio_size() const override { return css_size(22, 22); }

  // ---- text and list markers, paint_text.cpp ----
  uint_ptr create_font(const litehtml::font_description &description, const litehtml::document *,
                       litehtml::font_metrics *metrics) override;
  void delete_font(uint_ptr font) override;
  pixel_t text_width(const char *text, uint_ptr font) override;
  void transform_text(std::string &text, litehtml::text_transform transform) override;
  void draw_text(uint_ptr, const char *text, const litehtml::draw_text_opt &options) override;
  void draw_text_shadow(uint_ptr, const char *text, const litehtml::text_shadow_paint &shadow,
                        const litehtml::draw_text_opt &options) override;
  void draw_list_marker(uint_ptr, const litehtml::list_marker &marker,
                        const clipping *clip) override;

  // ---- boxes, paint_boxes.cpp ----
  void draw_solid_fill(uint_ptr, const Layer &layer, const web_color &color,
                       const clipping *clip) override;
  void draw_borders(uint_ptr, const litehtml::borders &borders, const position &box, bool,
                    const clipping *clip) override;
  void draw_box_shadow(uint_ptr, const position &box, const litehtml::border_radiuses &radii,
                       const litehtml::shadow_paint &shadow, const clipping *clip) override;

  // ---- gradients, paint_gradients.cpp ----
  void draw_linear_gradient(uint_ptr, const Layer &layer, const Layer::linear_gradient &gradient,
                            const clipping *clip) override;
  void draw_radial_gradient(uint_ptr, const Layer &layer, const Layer::radial_gradient &gradient,
                            const clipping *clip) override;
  void draw_conic_gradient(uint_ptr, const Layer &layer, const Layer::conic_gradient &gradient,
                           const clipping *clip) override;

  // ---- pictures, icons and videos, paint_images.cpp ----
  // Image ids are pointers to Image, and svg ids pointers to SvgIcon; 0 for none.
  uint_ptr load_image(const std::string &url, const std::string &base_url, bool) override;
  void get_image_size(uint_ptr image_id, litehtml::size &size) override;
  void draw_image(uint_ptr, const Layer &layer, uint_ptr image_id, const clipping *clip) override;
  uint_ptr svg_load(const char *code) override;
  litehtml::size svg_size(uint_ptr svg_id) override;
  void svg_draw(uint_ptr, uint_ptr svg_id, const position &box, const web_color &current_color,
                const litehtml::svg_paint &, const clipping *clip) override;
  litehtml::element::ptr
  create_element(const char *tag, const litehtml::string_map &attributes,
                 const std::shared_ptr<litehtml::document> &document) override;

  // ---- form controls and scroll bars, paint_controls.cpp ----
  void draw_checkbox(uint_ptr, const position &box, bool checked, bool disabled,
                     const clipping *clip) override;
  void draw_radio(uint_ptr, const position &box, bool checked, bool disabled,
                  const clipping *clip) override;
  void draw_combobox_marker(uint_ptr, const position &box, const web_color &color,
                            const clipping *clip) override;
  void draw_scrollbar(uint_ptr, litehtml::scrollbar_type, const position &track,
                      const position &thumb, const web_color &track_color,
                      const web_color &thumb_color, const clipping *clip) override;

  // ---- opacity and transforms around the items that follow, page_painter.cpp ----
  void push_opacity(uint_ptr, float opacity) override;
  void pop_opacity(uint_ptr) override;
  void push_transform(uint_ptr, const litehtml::transform_matrix &matrix) override;
  void pop_transform(uint_ptr) override;

  // ---- what the runtime does in place of litehtml ----
  void set_caption(const char *) override {}

  void set_base_url(const char *) override {}

  void link(const std::shared_ptr<litehtml::document> &, const litehtml::element::ptr &) override {}

  void on_anchor_click(const char *, const litehtml::element::ptr &) override {}

  void on_mouse_event(const litehtml::element::ptr &, litehtml::mouse_event) override {}

  void set_cursor(const char *) override {}

  void import_css(std::string &, const std::string &, std::string &) override {}

private:
  // The topmost canvas with a clip, until the end of the C++ block.
  class ClippedCanvas {
  public:
    ClippedCanvas(PagePainter &painter, const clipping *clip);

    ~ClippedCanvas() { plutovg_canvas_restore(canvas_); }

    ClippedCanvas(const ClippedCanvas &) = delete;
    ClippedCanvas &operator=(const ClippedCanvas &) = delete;

    operator plutovg_canvas_t *() const { return canvas_; }

  private:
    plutovg_canvas_t *canvas_;
  };

  litehtml::size css_size(float width, float height) const {
    return {width * zoom_, height * zoom_};
  }

  ItemHash hash_of(ItemKind kind) const { return ItemHash(kind, scroll_top_); }

  void walk_page(int top, int bottom);
  void draw_found_words();

  // Everything that is painted comes by here first, see above. `bounds` may be too large but not
  // too small. True: draw it now.
  bool begin_item(const position &bounds, const clipping *clip, const ItemHash &hash);
  position pass_area() const;
  void add_to_bands(const ClipRect &area, const clipping *clip, ItemHash hash);
  // The beginning of the hash of an opacity or transform: it includes what is around it.
  ItemHash hash_of_group(ItemKind kind) const;

  // The pixels that the current pass and the clip leave. `has_round_corners` becomes true if the
  // clip is smaller than this rectangle. Within a transform clips are not rectangles in the
  // window, so they are left out.
  ClipRect visible_area(const clipping *clip, bool *has_round_corners = nullptr) const;

  void clip_transformed(plutovg_canvas_t *canvas, const clipping *clip);

  bool is_transformed() const { return !transforms_.empty(); }

  // A rectangle that is an item by itself.
  void draw_rect(const position &box, uint32_t color, const clipping *clip);
  // A rectangle as a part of an item that has begun.
  void fill_rect(const position &box, uint32_t color, const clipping *clip);

  void draw_bullet(const litehtml::list_marker &marker, const clipping *clip);
  void draw_disclosure_triangle(const litehtml::list_marker &marker, const clipping *clip);

  void draw_rounded_borders(const litehtml::borders &borders, const position &box,
                            const clipping *clip);
  void draw_straight_borders(const litehtml::borders &borders, const position &box,
                             const clipping *clip);

  bool begin_gradient(const Layer &layer, const clipping *clip, const ItemHash &hash);
  void fill_layer(plutovg_canvas_t *canvas, const Layer &layer);
  void dither(const Layer &layer, const clipping *clip);

  const VideoPlace &video_place(int node) const;
  litehtml::size video_size(int node);
  void draw_video_place(const Layer &layer, int node, const clipping *clip);
  static void draw_poster(plutovg_canvas_t *canvas, const Image &poster, const position &box);
  static void draw_play_sign(plutovg_canvas_t *canvas, const position &box, bool at_left);

  ImageStore &images_;
  VideoPlaces &videos_;
  TextFinder &finder_;
  int width_ = 0;
  int height_ = 0;
  litehtml::document *document_ = nullptr;
  const PaintPass *pass_ = nullptr;
  float scroll_top_ = 0;
  float zoom_ = 1;

  // The pass at work: the window's lines pass_top_ to pass_bottom_ - 1.
  int pass_top_ = 0;
  int pass_bottom_ = 0;
  std::vector<uint64_t> *band_hashes_ = nullptr; // null in a pass that draws
  ClipRect *painted_area_ = nullptr;             // in measure_layer only
  int first_measured_band_ = 0;

  LayerStack layers_;
  // The transforms around the current item. Each leads the whole way to the window.
  std::vector<plutovg_matrix_t> transforms_;
  // While measuring: hashes of the opacities and transforms around the current item. Each includes
  // those outside of it.
  std::vector<uint64_t> group_hashes_;
};
