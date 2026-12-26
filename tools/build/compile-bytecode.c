/* SPDX-License-Identifier: MIT
 *
 * Turns the runtime's JavaScript into QuickJS bytecode, so that the unit does not have to compile
 * its source for every page:
 *
 *     compile-bytecode runtime.js runtime.bin
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <quickjs.h>

/* The whole file with a zero behind it. Ends the program if that fails. */
static char *read_file(const char *path, size_t *size) {
  FILE *file = fopen(path, "rb");
  if (!file) {
    perror(path);
    exit(1);
  }
  fseek(file, 0, SEEK_END);
  *size = (size_t)ftell(file);
  rewind(file);
  char *content = malloc(*size + 1);
  if (!content || fread(content, 1, *size, file) != *size) {
    fprintf(stderr, "%s: cannot be read\n", path);
    exit(1);
  }
  content[*size] = 0;
  fclose(file);
  return content;
}

int main(int argc, char **argv) {
  if (argc != 3) {
    fprintf(stderr, "usage: compile-bytecode IN.js OUT.bin\n");
    return 2;
  }
  size_t source_size;
  const char *source = read_file(argv[1], &source_size);

  JSContext *context = JS_NewContext(JS_NewRuntime());
  JSValue script = JS_Eval(context, source, source_size, "runtime.js",
                           JS_EVAL_TYPE_GLOBAL | JS_EVAL_FLAG_COMPILE_ONLY);
  if (JS_IsException(script)) {
    fprintf(stderr, "%s: %s\n", argv[1], JS_ToCString(context, JS_GetException(context)));
    return 1;
  }
  size_t size;
  const uint8_t *bytecode =
      JS_WriteObject(context, &size, script, JS_WRITE_OBJ_BYTECODE | JS_WRITE_OBJ_STRIP_SOURCE);

  FILE *file = fopen(argv[2], "wb");
  if (!bytecode || !file || fwrite(bytecode, 1, size, file) != size || fclose(file)) {
    fprintf(stderr, "%s: cannot be written\n", argv[2]);
    return 1;
  }
  printf("%s: %zu bytes\n", argv[2], size);
  return 0;
}
