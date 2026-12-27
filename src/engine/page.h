/* SPDX-License-Identifier: MIT
 *
 * Everything the engine knows about the page that is open, apart from its scripts
 * (ScriptContext) and its layout (View). A new page starts with a new object, so nothing of the old
 * one can stay behind.
 */
#pragma once

#include <string>
#include <vector>

/* Something that was entered on the keyboard or chosen from a list, for the hook textTyped.
 *
 * key is the character, or one of these names:
 *   "Backspace", "Delete"   text was removed; text is what the field holds now
 *   "Enter"                 the OK key
 *   "blur"                  the keyboard was closed
 *   "chosen"                text is the number of the chosen row of a list */
struct TypedKey {
  std::string text;
  std::string key;
};

struct Page {
  /* Counts the pages. */
  unsigned generation = 0;

  /* ---- what it is ---- */

  std::string url;
  std::string title;
  /* The site was asked for its page for computers (SiteSettings). */
  bool is_desktop_site = false;
  /* It only explains why the real page did not come. */
  bool is_error_page = false;
  /* The start page lists it. */
  bool is_saved = false;
  /* Its scripts have made history entries of their own (history.pushState). */
  bool has_own_history = false;

  /* ---- loading ---- */

  int requests_sent = 0;
  int requests_answered = 0;
  /* All that was wanted at first is there. From now on requests are not counted any more. */
  bool is_loaded = false;

  /* ---- the document on its way from the runtime to the View ---- */

  std::string new_html;
  bool has_new_html = false;
  bool needs_reflow = false;
  unsigned moves = 0;
  unsigned word_commits = 0;
  unsigned snapshots = 0;
  unsigned layouts = 0;
  /* The page was left at this place and is to return there as soon as it is long enough. In pixels
   * of CSS, since the zoom may be another one now. */
  float scroll_top_to_restore = 0;

  /* ---- when to lay out, see DocumentUpdater ---- */

  /* Somebody is typing: no new layout before the pause ends. */
  bool is_typing = false;
  unsigned typing_ends_at = 0;
  unsigned last_layout_at = 0;
  unsigned rest_after_layout_ms = 0;
  /* A layout of this page takes longer than anybody would wait. */
  bool layout_is_hopeless = false;

  /* ---- */

  /* The scripts have not heard of these yet. */
  std::vector<TypedKey> typed_keys;
  /* The first thing that went wrong in a script. It is shown if nothing else is. */
  std::string first_error;

  /* A request goes to the host with a number that also names its page, because an answer may come
   * when the next page is there already. script_id is the runtime's own number. */
  int host_request_id(int script_id) const {
    return (int)(generation_tag() << REQUEST_ID_BITS | ((unsigned)script_id & REQUEST_ID_MASK));
  }

  bool owns_request(int host_id) const {
    return (unsigned)host_id >> REQUEST_ID_BITS == generation_tag();
  }

  static int script_request_id(int host_id) { return (int)((unsigned)host_id & REQUEST_ID_MASK); }

private:
  static constexpr unsigned REQUEST_ID_BITS = 20;
  static constexpr unsigned REQUEST_ID_MASK = (1u << REQUEST_ID_BITS) - 1;
  /* The rest of a positive int. */
  static constexpr unsigned GENERATION_MASK = 0x7ff;

  unsigned generation_tag() const { return generation & GENERATION_MASK; }
};
