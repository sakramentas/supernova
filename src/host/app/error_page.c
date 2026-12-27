/* SPDX-License-Identifier: MIT */
#include "host/app/error_page.h"
#include "host/app/services.h"
#include "host/util/string_builder.h"
#include "host/version.h"

/* Winsock: the firewall does not allow it */
enum { WSAEACCES = 10013 };

/* BearSSL: bearssl_ssl.h and bearssl_x509.h */
enum {
  BR_ERR_IO = 31,
  FIRST_CERTIFICATE_ERROR = 33,
  LAST_CERTIFICATE_ERROR = 63,
  BR_ERR_X509_BAD_TIME = 48,
  BR_ERR_X509_TIME_UNKNOWN = 53,
  BR_ERR_X509_EXPIRED = 54,
  /* 256 and 512 are added to the number of the alert that ended the connection. */
  FIRST_ALERT = 256,
  LAST_ALERT = 999,
};

/* The address is shown for people. The end of a very long one would only push the small print from
 * the screen. */
enum { LONGEST_ADDRESS = 200 };

static const char SIGNAL_IS_WEAK[] = "The signal is probably weak.";

typedef struct Explanation {
  const char *what_happened;
  const char *more;     /* a second sentence, or 0 */
  int is_about_the_car; /* it is not the signal, so another try will hardly help */
} Explanation;

/* The site has been reached, but the secure connection or the answer failed. */
static Explanation explain_talk(int error) {
  switch (error) {
  case BR_ERR_X509_BAD_TIME:
  case BR_ERR_X509_TIME_UNKNOWN:
  case BR_ERR_X509_EXPIRED:
    return (Explanation){
        .what_happened = "The date of the car does not match the certificate of the site.",
        .more = "Please check the date and the time in the settings of the car.",
    };
  case BR_ERR_IO:
  case NET_ERROR_TIMEOUT:
  case 0:
    return (Explanation){
        .what_happened = "The site began to answer and then stopped.",
        .more = SIGNAL_IS_WEAK,
    };
  default:
    break;
  }
  if (error >= FIRST_CERTIFICATE_ERROR && error <= LAST_CERTIFICATE_ERROR) {
    return (Explanation){
        .what_happened = "The site answered, but it could not prove that it is the real one "
                         "(certificate).",
    };
  }
  if (error >= FIRST_ALERT && error <= LAST_ALERT) {
    return (Explanation){
        .what_happened = "The site answered, but it does not accept the kind of secure connection "
                         "that this browser offers.",
    };
  }
  return (Explanation){.what_happened = "The secure connection to the site did not work."};
}

static Explanation explain(int step, int error) {
  switch (step) {
  case STEP_START:
    if (error == REQUEST_ERROR_BAD_ADDRESS) {
      return (Explanation){.what_happened = "This does not look like the address of a web site."};
    }
    return (Explanation){.what_happened = "The browser ran out of memory."};
  case STEP_SOCKETS:
    return (Explanation){
        .what_happened = "The car did not give this app access to the network.",
        .is_about_the_car = 1,
    };
  case STEP_NAME:
    return (Explanation){
        .what_happened = "The car could not find this site.",
        .more = "Either the signal is weak or the address is spelled differently.",
    };
  default:
    break;
  }
  if (error == -WSAEACCES) {
    return (Explanation){
        .what_happened = "The car blocked the way of this app to the internet.",
        .is_about_the_car = 1,
    };
  }
  if (step == STEP_CONNECT) {
    return (Explanation){
        .what_happened = "The car found the site, but the site did not answer.",
        .more = SIGNAL_IS_WEAK,
    };
  }
  return explain_talk(error);
}

/* The line that error_page.h describes. */
static void append_details(StringBuilder *text, const HttpRequest *request, const NetTrace *trace) {
  append(text, SUPERNOVA_VERSION " | step ");
  append_int(text, request->failed_step);
  append(text, " error ");
  append_int(text, request->error);
  append(text, " | car ");
  append_int(text, trace->asked);
  append(text, " answer ");
  append_int(text, trace->answer);
  append(text, " | rule ");
  append_int(text, trace->own);
  append(text, " / ");
  append_int(text, trace->all);
  append(text, " | sockets ");
  append_int(text, trace->sockets);
  append(text, " | name ");
  append_int(text, trace->lookup);
  append(text, ", ");
  append_int(text, trace->found);
  append(text, " addresses | tried ");
  append_int(text, trace->tried);
  append(text, ": ");
  append_int(text, trace->connect);
}

/* An address must not bring HTML of its own into the page. */
static void append_address(StringBuilder *html, const char *url) {
  if (str_starts_with(url, "app://")) {
    append(html, "A page of Supernova itself");
    return;
  }
  int length = 0;
  for (; url[length] && length < LONGEST_ADDRESS; length++) {
    if (url[length] != '<' && url[length] != '\'') {
      append_char(html, url[length]);
    }
  }
  if (url[length]) {
    append(html, "...");
  }
}

/* Both pages look the same. */
typedef struct PageText {
  const char *title;
  const char *url;
  const char *what_happened;
  const char *more; /* or 0 */
  const char *advice;
  const char *details;
} PageText;

static unsigned write_page(const PageText *text, char page[ERROR_PAGE_SIZE]) {
  StringBuilder html = string_builder(page, ERROR_PAGE_SIZE);
  append(&html, "<title>");
  append(&html, text->title);
  append(&html, "</title>"
                "<body style='margin:0; padding:40px; background:#0A0A0E; color:#FFF4E6;"
                " font-family:Inter; font-size:24px'>"
                "<h1>");
  append(&html, text->title);
  append(&html, "</h1><p style='color:#A7A2B5; overflow-wrap:anywhere'>");
  append_address(&html, text->url);
  append(&html, "</p>"
                "<div style='margin:32px 0; padding:8px 28px; background:#17151F;"
                " border-left:6px solid #7738ED; border-radius:12px'>"
                "<p>");
  append(&html, text->what_happened);
  if (text->more) {
    append(&html, " ");
    append(&html, text->more);
  }
  append(&html, "</p><p style='color:#A7A2B5'>");
  append(&html, text->advice);
  append(&html, "</p></div><p style='color:#A7A2B5; font-size:18px'>");
  append(&html, text->details);
  append(&html, "</p>");
  return html.length;
}

unsigned error_page_write(const HttpRequest *request, const NetTrace *trace,
                          char page[ERROR_PAGE_SIZE]) {
  char details_buffer[300];
  StringBuilder details = string_builder(details_buffer, sizeof details_buffer);
  append(&details, "[net] no answer: ");
  unsigned prefix = details.length;
  append_details(&details, request, trace);
  service_log(details.text);

  Explanation explanation = explain(request->failed_step, request->error);
  PageText text = {
      .title = "No answer",
      .url = request->url,
      .what_happened = explanation.what_happened,
      .more = explanation.more,
      .advice = explanation.is_about_the_car
                    ? "This is not about the signal, but between the app and the car. A photo of "
                      "this page helps to fix it."
                    : "Tap the round arrow at the top to try again.",
      .details = details.text + prefix,
  };
  return write_page(&text, page);
}

unsigned error_page_write_failure(EngineFailure failure, const char *url, const char *details,
                                  char page[ERROR_PAGE_SIZE]) {
  static const char *const what_happened[] = {
      [ENGINE_ERROR] = "Supernova made a mistake with this page and had to close it.",
      [ENGINE_NO_MEMORY] = "It needs more memory than Supernova may take, so it was closed.",
      [ENGINE_NO_END] = "It kept working while it was not on the screen, so it was closed.",
  };
  PageText text = {
      .title = "This page was closed",
      .url = url,
      .what_happened = what_happened[failure],
      .more = "Everything else goes on as always.",
      .advice = "Tap the round arrow at the top to try again. If it happens every time, a photo of "
                "this page helps to fix it.",
      .details = details,
  };
  return write_page(&text, page);
}
