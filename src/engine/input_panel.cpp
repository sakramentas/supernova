// SPDX-License-Identifier: MIT
#include "engine/input_panel.h"

#include <algorithm>
#include <utility>

namespace {

/* A field that is closer than this to the edge of what can be seen is moved to the middle. */
constexpr float MARGIN_ABOVE_FIELD = 8;
constexpr float MARGIN_BELOW_FIELD = 12;

/* A field that is higher than the room above the panel starts here. */
constexpr float MIN_FIELD_TOP = 12;

/* With less room above the panel there is no point in scrolling. */
constexpr int MIN_VISIBLE_LINES = 60;

} // namespace

/* ---- open and closed ---- */

void InputPanel::open_keyboard(InputKind kind, const char *value, const char *hint, int node) {
  shell_.open_keyboard(kind, value, hint);
  page_.typed_keys.clear();
  scroll_into_view(node);
}

void InputPanel::open_list(const std::vector<std::string> &labels, int chosen, int node) {
  shell_.open_list(labels, chosen);
  scroll_into_view(node);
}

void InputPanel::close_for_page() {
  if (!shell_.is_editing_address()) {
    close();
  }
}

void InputPanel::close() {
  if (shell_.panel_open()) {
    shell_.close_panel();
    page_area_.update();
  }
}

void InputPanel::close_on_hide() {
  if (!shell_.panel_open()) {
    return;
  }
  const bool was_for_page = !shell_.is_editing_address();
  close();
  if (was_for_page) {
    page_.typed_keys.push_back({"", "blur"});
  }
}

/* ---- what was entered ---- */

void InputPanel::text_edited(const std::string &text, const std::string &key) {
  if (shell_.is_editing_address()) {
    return;
  }
  page_.typed_keys.push_back({text, key});
  document_.wait_for_typing_pause();
}

void InputPanel::submitted() {
  page_.typed_keys.push_back({"", "Enter"});
  document_.end_typing_pause();
}

void InputPanel::keyboard_closed() {
  page_.typed_keys.push_back({"", "blur"});
  document_.end_typing_pause();
  page_area_.update();
}

void InputPanel::list_row_chosen(const std::string &row) {
  page_.typed_keys.push_back({row, "chosen"});
  page_area_.update();
}

void InputPanel::deliver_typed_keys() {
  const std::vector<TypedKey> keys = std::exchange(page_.typed_keys, {});
  JSContext *context = script_.context();
  for (const TypedKey &typed : keys) {
    const JsValue field_text =
        script_.call("textTyped", {JS_NewStringLen(context, typed.text.data(), typed.text.size()),
                                   JS_NewString(context, typed.key.c_str())});
    /* The page may have made something else of the text. The keyboard shows it, unless more has
     * been typed: then it would overwrite that. */
    const bool is_newest = &typed == &keys.back() && page_.typed_keys.empty();
    if (field_text.is_string() && is_newest && shell_.keyboard_open() &&
        !shell_.is_editing_address()) {
      shell_.set_text(JsString(context, field_text.get()).c_str());
    }
  }
}

/* ---- room for both ---- */

void InputPanel::scroll_into_view(int node) {
  if (shell_.has_banner() && shell_.keyboard_open()) {
    host_.request_full_screen(); // the open tile has no room for a keyboard and a page
  }
  page_area_.update();

  float box[4]; // x, y, width, height
  const float lines = (float)shell_.visible_page_lines();
  if (lines < MIN_VISIBLE_LINES || !view_.node_box(node, box)) {
    return;
  }
  const float top = box[1];
  const float height = box[3];
  if (top < MARGIN_ABOVE_FIELD || top + height > lines - MARGIN_BELOW_FIELD) {
    const float wanted_top = std::max(MIN_FIELD_TOP, (lines - height) / 2);
    view_.scroll_to(view_.scroll_top + top - wanted_top);
  }
}
