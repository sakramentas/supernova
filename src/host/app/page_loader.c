/* SPDX-License-Identifier: MIT */
#include "host/app/page_loader.h"
#include "host/app/files.h"
#include "host/http/cookies.h"
#include "host/http/page_cache.h"
#include "host/http/request_queue.h"
#include "host/http/response.h"
#include "host/http/url.h"
#include "host/util/string_builder.h"

enum { MAX_REDIRECTS = 6 };

static const char FORM_HEADERS[] = "Content-Type: application/x-www-form-urlencoded\r\n";

/* The address of the present page. Its scripts and pictures are what page_loader_fetch asks for. */
static char *page_url;

/* The last order of page_loader_navigate. url is 0 when there is none. */
static struct {
  char *url;
  char *post_body;
  int serial;
  int options;
} navigation;

/* Answers from the cache for scripts that were still running when they asked. */
enum { MAX_CACHED_ANSWERS = 64 };

static struct {
  int id;
  CachedAnswer *answer; /* held; 0 once it has been delivered */
} cached_answers[MAX_CACHED_ANSWERS];

static int cached_answer_count;

/* The body of an answer in the form that the engine wants. */
typedef struct Body {
  const char *bytes; /* never 0 */
  unsigned size;
  char *unpacked; /* 0, or the memory behind `bytes` if it is not a part of the response */
} Body;

/* What the engine is reading right now. It is noted here because the engine may fail with it, and
 * then nobody comes back to release it. */
static struct {
  HttpRequest *request;
  Body body;
  CachedAnswer *answer; /* held */
} in_hand;

/* The page that explains why the engine had to start anew, or "". */
static char failure_page[ERROR_PAGE_SIZE];

/* What was asked for with a lower number was for an engine that has failed since. */
static unsigned first_page_number;

/* ---- What is given back ---- */

static void release_cached_answers(void) {
  for (int i = 0; i < cached_answer_count; i++) {
    if (cached_answers[i].answer) {
      page_cache_release(cached_answers[i].answer);
    }
  }
  cached_answer_count = 0;
}

static void release_in_hand(void) {
  ihu_free(in_hand.body.unpacked);
  http_request_free(in_hand.request);
  if (in_hand.answer) {
    page_cache_release(in_hand.answer);
  }
  memset(&in_hand, 0, sizeof in_hand);
}

/* ---- Making requests ---- */

/* The page that gets to know our cookies for a request, for cookies_header and cookies_store. When
 * a person goes to a page, that is nobody: the cookies of the new site go with it. When a page asks
 * for something or sends a form, it is that page. */
static const char *page_behind(const HttpRequest *request) {
  int is_a_visit = request->id == REQUEST_FOR_PAGE && http_request_only_reads(request);
  return is_a_visit ? 0 : page_url;
}

/* Who sends the data: sites look at this field before they believe a form. */
static char *with_origin(const HttpRequest *request, const char *headers) {
  if (http_request_only_reads(request) || !page_url || !str_starts_with(page_url, "https://")) {
    return str_dup(headers);
  }
  unsigned origin = (unsigned)(url_path(page_url) - page_url);
  unsigned room = sizeof "Origin: \r\n" + origin + (unsigned)str_len(headers);
  char *buffer = ihu_alloc(room);
  if (!buffer) {
    return 0;
  }
  StringBuilder text = string_builder(buffer, room);
  append(&text, "Origin: ");
  append_bytes(&text, page_url, origin);
  append(&text, "\r\n");
  append(&text, headers);
  return buffer;
}

/* Puts a request into the queue. `request` has the numbers; the texts are copied. */
static void submit(HttpRequest numbers, const char *method, const char *url, const char *headers,
                   const void *body, unsigned size) {
  HttpRequest *request = ihu_alloc(sizeof *request);
  if (!request) {
    return;
  }
  *request = numbers;
  request->page_number = requests_page_number();
  request->url = str_dup(url);
  request->original_url = str_dup(url);
  request->method = str_dup(method);
  if (request->method) {
    request->headers = with_origin(request, headers);
    request->cookies = cookies_header(url, page_behind(request), 0);
  }
  if (body) {
    request->body = str_dup_n(body, (int)size);
    request->body_size = size;
  }
  int is_complete =
      request->url && request->original_url && request->headers && (!body || request->body);
  if (!is_complete || !requests_submit(request)) {
    ihu_log(L"[net] too many requests at once");
    http_request_free(request);
  }
}

static int is_for_desktop_site(int options) {
  return (options & REQUEST_DESKTOP_SITE) != 0;
}

/* The answer from an earlier time, or 0 if there is none or if it will not do. */
static CachedAnswer *find_in_cache(const char *url, int options) {
  int may_be_old = options & REQUEST_ALLOW_CACHED;
  return may_be_old ? page_cache_find(url, is_for_desktop_site(options)) : 0;
}

void page_loader_fetch(int id, const char *method, const char *url, const char *headers,
                       const void *body, unsigned size, int options) {
  CachedAnswer *answer = find_in_cache(url, options);
  if (answer && cached_answer_count < MAX_CACHED_ANSWERS) {
    page_cache_hold(answer);
    cached_answers[cached_answer_count].id = id;
    cached_answers[cached_answer_count].answer = answer;
    cached_answer_count++;
    return;
  }
  HttpRequest numbers = {
      .id = id,
      .is_for_desktop_site = is_for_desktop_site(options),
      .store_in_cache = (options & REQUEST_ALLOW_CACHED) != 0,
  };
  submit(numbers, method, url, headers, body, size);
}

void page_loader_navigate(const char *url, int serial, int options, const char *post_body) {
  ihu_free(navigation.url);
  ihu_free(navigation.post_body);
  navigation.url = str_dup(url);
  navigation.post_body = post_body ? str_dup(post_body) : 0;
  navigation.serial = serial;
  navigation.options = options;
}

/* ---- Opening pages ---- */

/* Another page begins: whatever the old one is still waiting for is forgotten. */
static void begin_page(const char *url) {
  char *copy = str_dup(url);
  ihu_free(page_url);
  page_url = copy;
  requests_begin_page();
  release_cached_answers();
}

/* Opens a page that came with the app: "app://local/home.html#media" is the file web/home.html. The
 * host is always "local", whatever the address says. */
static void open_local_page(const EngineApi *engine, const char *url, int serial) {
  static const char not_found[] = "<h1>404</h1>";
  char name[200];
  StringBuilder name_text = string_builder(name, sizeof name);
  const char *at = url + sizeof "app://" - 1;
  while (*at && *at != '/') {
    at++;
  }
  at += *at == '/';
  while (*at && *at != '?' && *at != '#') {
    append_char(&name_text, *at++);
  }
  const char *parameters = at;

  unsigned room = sizeof LOCAL_PAGES + name_text.length + (unsigned)str_len(parameters);
  char *full_url = ihu_alloc(room);
  if (!full_url) {
    return;
  }
  StringBuilder url_text = string_builder(full_url, room);
  append(&url_text, LOCAL_PAGES);
  append(&url_text, name);
  append(&url_text, parameters);

  begin_page(full_url);
  ihu_free(full_url);

  unsigned size = 0;
  char *html = files_read_page(name, &size);
  in_hand.body.unpacked = html;
  if (html) {
    engine->load(serial, page_url, html, size, LOAD_PAGE);
  } else {
    engine->load(serial, page_url, not_found, sizeof not_found - 1, LOAD_PAGE);
  }
  release_in_hand();
}

static void open_failure_page(const EngineApi *engine, int serial) {
  requests_begin_page();
  engine->load(serial, page_url, failure_page, (unsigned)str_len(failure_page), LOAD_ERROR_PAGE);
  *failure_page = 0;
}

static void open_page(const EngineApi *engine, const char *url, int serial, int options,
                      const char *post_body) {
  if (*failure_page && page_url) {
    open_failure_page(engine, serial);
    return;
  }
  CachedAnswer *answer = find_in_cache(url, options);
  if (answer) {
    page_cache_hold(answer);
    in_hand.answer = answer;
    begin_page(answer->url);
    engine->load(serial, answer->url, answer->body, answer->body_size, LOAD_PAGE);
    release_in_hand();
    return;
  }
  if (str_starts_with(url, "app://")) {
    open_local_page(engine, url, serial);
    return;
  }
  HttpRequest numbers = {
      .id = REQUEST_FOR_PAGE,
      .serial = serial,
      .is_for_desktop_site = is_for_desktop_site(options),
  };
  if (post_body) {
    submit(numbers, "POST", url, FORM_HEADERS, post_body, (unsigned)str_len(post_body));
  } else {
    numbers.store_in_cache = 1;
    submit(numbers, "GET", url, "", 0, 0);
  }
}

/* ---- Answers from the network ---- */

/* The head of an answer has every Set-Cookie on a line of its own. */
static void store_cookies(const HttpRequest *request) {
  static const char name[] = "set-cookie:";
  const char *page = request->id == REQUEST_FOR_PAGE ? 0 : page_url;
  for (const char *at = request->response; *at; at++) {
    if (*at == '\n' && str_starts_with_any_case(at + 1, name)) {
      cookies_store(request->url, page, at + sizeof name, 0);
    }
  }
}

/* A key for one site is not shown to another one. If the request has such a field, it goes on
 * without any fields. */
static void drop_authorization(HttpRequest *request) {
  for (const char *at = request->headers; *at; at++) {
    int is_line_start = at == request->headers || at[-1] == '\n';
    if (is_line_start && str_starts_with_any_case(at, "auth")) {
      *request->headers = 0;
      return;
    }
  }
}

/* What was sent has arrived, and the answer lies elsewhere. */
static int become_get(HttpRequest *request) {
  char *method = str_dup("GET");
  char *headers = str_dup("");
  if (!method || !headers) {
    ihu_free(method);
    ihu_free(headers);
    return 0;
  }
  ihu_free(request->method);
  ihu_free(request->headers);
  ihu_free(request->body);
  request->method = method;
  request->headers = headers;
  request->body = 0;
  request->body_size = 0;
  return 1;
}

/* If the answer says that the page is somewhere else, sends the request there and returns 1. */
static int follow_redirect(HttpRequest *request) {
  int status = request->status;
  if (status < 301 || status > 308 || status == 304 || request->redirects >= MAX_REDIRECTS) {
    return 0;
  }
  const char *location = header_value(request->response, "location");
  if (!location) {
    return 0;
  }
  int length = 0;
  while (location[length] && location[length] != '\r') {
    length++;
  }
  char *url = url_follow(request->url, location, length);
  if (!url) {
    return 0;
  }
  /* 307 and 308 ask for the same request again, the others for a simple one. */
  if (status <= 303 && !http_request_only_reads(request) && !become_get(request)) {
    ihu_free(url);
    return 0;
  }
  if (!url_same_origin(url, request->url)) {
    drop_authorization(request);
  }
  ihu_free(request->url);
  ihu_free(request->response);
  ihu_free(request->cookies);
  request->url = url;
  request->response = 0;
  request->response_size = 0;
  request->head_size = 0;
  request->status = 0;
  request->error = 0;
  request->failed_step = STEP_START;
  request->redirects++;
  request->cookies = cookies_header(url, page_behind(request), 0);
  if (!requests_submit(request)) {
    http_request_free(request);
  }
  return 1;
}

static Body read_body(const EngineApi *engine, HttpRequest *request) {
  Body body = {.bytes = ""};
  if (!request->head_size) {
    return body;
  }
  char *bytes = request->response + request->head_size;
  body.bytes = bytes;
  body.size = request->response_size - (unsigned)request->head_size;
  const char *transfer = header_value(request->response, "transfer-encoding");
  if (transfer && ascii_lower(*transfer) == 'c') {
    body.size = http_join_chunks(bytes, body.size);
  }
  const char *encoding = header_value(request->response, "content-encoding");
  if (!encoding || ascii_lower(*encoding) != 'g' || !body.size) {
    return body;
  }
  unsigned unpacked_size = 0;
  body.unpacked = engine->gunzip(bytes, body.size, &unpacked_size);
  if (body.unpacked) {
    body.bytes = body.unpacked;
    body.size = unpacked_size;
  } else {
    ihu_log(L"[net] %u bytes of gzip are damaged", body.size);
    body.size = 0;
  }
  return body;
}

static int forbids_storing(const char *head) {
  const char *control = header_value(head, "cache-control");
  for (; control && *control && *control != '\r'; control++) {
    if (str_starts_with(control, "no-store")) {
      return 1;
    }
  }
  return 0;
}

static int may_be_cached(const HttpRequest *request, const Body *body) {
  return request->store_in_cache && request->status == 200 && !request->error &&
         !request->is_media && !request->body && request->head_size &&
         body->size < PAGE_CACHE_LARGEST_BODY && !forbids_storing(request->response);
}

/* Gives the answer to the cache. An unpacked body has made the packed one superfluous, so then only
 * the head of the response is kept. */
static void store_in_cache(HttpRequest *request, Body *body) {
  char **url = request->id == REQUEST_FOR_PAGE ? &request->url : &request->original_url;
  CachedAnswer answer = {
      .url = *url,
      .is_desktop_site = request->is_for_desktop_site,
      .status = request->status,
      .head = request->response,
      .head_memory = request->response_size,
      .body = (char *)body->bytes,
      .body_size = body->size,
      .body_is_in_head = !body->unpacked,
  };
  if (body->unpacked) {
    char *head = str_dup(request->response);
    if (!head) {
      return;
    }
    answer.head = head;
    answer.head_memory = (unsigned)str_len(head) + 1;
  } else {
    request->response = 0;
  }
  *url = 0;
  body->unpacked = 0;
  page_cache_store(&answer);
}

static void deliver_page(const EngineApi *engine, const HttpRequest *request, const Body *body) {
  begin_page(request->url);
  if (request->is_media) {
    engine->load(request->serial, request->url, "", 0, LOAD_MEDIA);
  } else if (request->status) {
    engine->load(request->serial, request->url, body->bytes, body->size, LOAD_PAGE);
  } else {
    static char page[ERROR_PAGE_SIZE];
    unsigned size = error_page_write(request, &net_trace, page);
    engine->load(request->serial, request->url, page, size, LOAD_ERROR_PAGE);
  }
}

static void deliver_answer(const EngineApi *engine, HttpRequest *request) {
  if (request->head_size) {
    /* The head becomes a text of its own, without the line breaks at its end. */
    request->response[request->head_size - 4] = 0;
    store_cookies(request);
    if (follow_redirect(request)) {
      return;
    }
  }
  in_hand.request = request;
  in_hand.body = read_body(engine, request);
  Body *body = &in_hand.body;
  if (request->id == REQUEST_FOR_PAGE) {
    deliver_page(engine, request, body);
  } else {
    const char *head = request->status ? request->response : "";
    engine->fetch_done(request->id, request->status, head, body->bytes, body->size);
  }
  if (may_be_cached(request, body)) {
    store_in_cache(request, body);
  }
  release_in_hand();
}

/* ---- The engine's thread ---- */

/* The scripts that get these answers may ask for more. That waits until the next time, so that a
 * script cannot keep the thread here for ever. */
static void deliver_cached_answers(const EngineApi *engine) {
  int count = cached_answer_count;
  for (int i = 0; i < count; i++) {
    CachedAnswer *answer = cached_answers[i].answer;
    engine->fetch_done(cached_answers[i].id, answer->status, answer->head, answer->body,
                       answer->body_size);
    cached_answers[i].answer = 0;
    page_cache_release(answer);
  }
  cached_answer_count -= count;
  memmove(cached_answers, cached_answers + count,
          (size_t)cached_answer_count * sizeof *cached_answers);
}

static void carry_out_navigation(const EngineApi *engine) {
  char *url = navigation.url;
  char *post_body = navigation.post_body;
  if (!url) {
    return;
  }
  navigation.url = 0;
  navigation.post_body = 0;
  open_page(engine, url, navigation.serial, navigation.options, post_body);
  ihu_free(url);
  ihu_free(post_body);
}

void page_loader_work(const EngineApi *engine) {
  deliver_cached_answers(engine);
  HttpRequest *request;
  while ((request = requests_take_answered())) {
    if (request->page_number < first_page_number) {
      http_request_free(request);
    } else {
      deliver_answer(engine, request);
    }
  }
  carry_out_navigation(engine);
}

int page_loader_has_work(void) {
  return cached_answer_count || navigation.url;
}

void page_loader_engine_failed(EngineFailure failure, const char *details) {
  release_in_hand();
  release_cached_answers();
  ihu_free(navigation.url);
  ihu_free(navigation.post_body);
  navigation.url = 0;
  navigation.post_body = 0;
  requests_begin_page();
  first_page_number = requests_page_number();
  if (page_url) {
    error_page_write_failure(failure, page_url, details, failure_page);
  }
}
