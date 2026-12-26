// SPDX-License-Identifier: MIT
#include "desktop/curl_stream.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "desktop/app_files.h"
#include "desktop/basic_host.h"
#include "desktop/curl.h"

using std::string;

namespace {

// Shared by the player and the thread that listens to curl; the last of the two deletes it.
struct Answer {
  std::mutex mutex; // for everything below
  std::condition_variable changed;
  int status = 0;
  string headers;
  string body;
  size_t read = 0;        // bytes of the body
  bool finished = false;  // nothing more will come
  bool complete = false;  // and nothing is missing
  bool abandoned = false; // the player has closed the stream
};

using AnswerPtr = std::shared_ptr<Answer>;

} // namespace

static void (*notify_waiting)();
static bool log_requests;

// ---- listening to curl ----

// The value of the header Content-Length, or -1.
static long long content_length(string headers) {
  for (char &c : headers) {
    c = (char)tolower(c);
  }
  size_t at = headers.find("\ncontent-length:");
  return at == string::npos ? -1 : atoll(headers.c_str() + at + strlen("\ncontent-length:"));
}

// Splits what has come so far when the headers are complete. Returns false otherwise.
static bool read_headers(Answer *answer, const string &received) {
  size_t headers_end = received.find("\r\n\r\n");
  if (headers_end == string::npos) {
    return false;
  }
  answer->headers = received.substr(0, headers_end + 2);
  answer->body = received.substr(headers_end + 4);
  size_t space = received.find(' '); // HTTP/1.1 200 OK
  answer->status = space == string::npos ? 0 : atoi(received.c_str() + space);
  return true;
}

// The thread of one request.
static void listen_to_curl(AnswerPtr answer, string command) {
  FILE *output = popen(command.c_str(), "r");
  string beginning;
  bool has_headers = false;
  long long length = -1;
  long long received = 0;
  char buffer[16384];
  size_t count;
  while (output && (count = fread(buffer, 1, sizeof buffer, output)) > 0) {
    std::lock_guard<std::mutex> lock(answer->mutex);
    if (answer->abandoned) {
      break; // curl ends when nobody takes its output
    }
    if (has_headers) {
      answer->body.append(buffer, count);
      received += (long long)count;
    } else {
      beginning.append(buffer, count);
      has_headers = read_headers(answer.get(), beginning);
      if (has_headers) {
        length = content_length(answer->headers);
        received = (long long)answer->body.size();
      }
    }
    answer->changed.notify_all();
  }
  if (output) {
    pclose(output);
  }
  std::lock_guard<std::mutex> lock(answer->mutex);
  answer->finished = true;
  answer->complete = has_headers && (length < 0 || received >= length);
  answer->changed.notify_all();
}

// ---- requests ----

// A file of the app itself needs no network.
static void answer_with_file(Answer *answer, const string &name, long long from, long long end) {
  answer->finished = true;
  answer->complete = true;
  string content;
  if (!app_file_read(name, &content)) {
    answer->status = 404;
    answer->headers = "HTTP/1.1 404 Not Found\r\n";
    return;
  }
  long long size = (long long)content.size();
  if (end < 0 || end > size) {
    end = size;
  }
  answer->status = 206;
  answer->headers = "HTTP/1.1 206 Partial Content\r\nContent-Range: bytes " + std::to_string(from) +
                    "-" + std::to_string(end - 1) + "/" + std::to_string(size) + "\r\n";
  if (from < end) {
    answer->body = content.substr((size_t)from, (size_t)(end - from));
  }
}

static string curl_command(const char *url, const char *headers, long long from, long long end) {
  string command = "exec " + CURL_PROGRAM + " -s -N -i --suppress-connect-headers --max-time 60";
  command += " -A 'Mozilla/5.0 Supernova' ";
  if (from || end >= 0) {
    string last = end >= 0 ? std::to_string(end - 1) : "";
    command += "-H 'Range: bytes=" + std::to_string(from) + "-" + last + "' ";
  }
  return command + curl_header_options(headers) + "-- " + shell_quote(url);
}

static AnswerPtr &answer_of(void *stream) {
  return *static_cast<AnswerPtr *>(stream);
}

static void *stream_open(const char *url, const char *headers, long long from, long long end) {
  AnswerPtr answer = std::make_shared<Answer>();
  string file = app_file_of_url(url);
  if (!file.empty()) {
    answer_with_file(answer.get(), file, from, end);
    return new AnswerPtr(answer);
  }
  if (log_requests) {
    fprintf(stderr, "  request %s %lld..%lld\n", url, from, end);
  }
  std::thread(listen_to_curl, answer, curl_command(url, headers, from, end)).detach();
  return new AnswerPtr(answer);
}

static void stream_close(void *stream) {
  AnswerPtr *answer = static_cast<AnswerPtr *>(stream);
  {
    std::lock_guard<std::mutex> lock((*answer)->mutex);
    (*answer)->abandoned = true;
  }
  delete answer;
}

// ---- reading ----

// The bytes that can be read now, or MEDIA_STREAM_... The mutex of the answer has to be held.
static int available_bytes(const Answer &answer) {
  size_t count = answer.body.size() - answer.read;
  if (count) {
    return (int)count;
  }
  if (!answer.finished) {
    return 0;
  }
  return answer.complete ? MEDIA_STREAM_END : MEDIA_STREAM_CUT;
}

static int stream_available(void *stream, int *status, const char **headers) {
  Answer &answer = *answer_of(stream);
  std::lock_guard<std::mutex> lock(answer.mutex);
  *status = answer.status;
  *headers = answer.status ? answer.headers.c_str() : nullptr;
  return available_bytes(answer);
}

static int stream_finished(void *stream) {
  Answer &answer = *answer_of(stream);
  std::lock_guard<std::mutex> lock(answer.mutex);
  return answer.finished;
}

static int stream_read(void *stream, void *to, int size, int wait_ms) {
  notify_waiting();
  if (!stream) { // the player only wants to rest
    std::this_thread::sleep_for(std::chrono::milliseconds(wait_ms));
    return 0;
  }
  Answer &answer = *answer_of(stream);
  std::unique_lock<std::mutex> lock(answer.mutex);
  answer.changed.wait_for(lock, std::chrono::milliseconds(wait_ms),
                          [&] { return available_bytes(answer) != 0; });
  int available = available_bytes(answer);
  if (available <= 0) {
    return available;
  }
  int count = std::min(available, size);
  if (count) {
    memcpy(to, answer.body.data() + answer.read, (size_t)count);
    answer.read += (size_t)count;
  }
  const size_t much = 1 << 20;
  if (answer.read > much) {
    answer.body.erase(0, answer.read);
    answer.read = 0;
  }
  return count;
}

void set_stream_functions(MediaHost *host, void (*on_wait)(), bool log) {
  notify_waiting = on_wait;
  log_requests = log;
  host->stream_open = stream_open;
  host->stream_available = stream_available;
  host->stream_finished = stream_finished;
  host->stream_read = stream_read;
  host->stream_close = stream_close;
}
