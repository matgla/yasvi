/*
 Copyright (c) 2026 Mateusz Stadnik

 This program is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

// Completion of file and module names (pathcomplete.c): #include "..." and
// <...>, yasc's import a.b, Zig's @import("...").

#define _DEFAULT_SOURCE  // mkdtemp
#include "acutest.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "pathcomplete.h"

static PathContext context_of(const char* filetype, const char* line, int* start) {
  const int len = (int)strlen(line);
  return path_context(filetype, line, len, len, start);
}

void test_path_context_include(void) {
  int start = -1;
  TEST_CHECK(context_of("c", "#include <st", &start) == PathContext_IncludeAngled);
  TEST_CHECK(start == 10);
  TEST_CHECK(context_of("c", "  #  include \"sub/x", &start) == PathContext_IncludeQuoted);
  TEST_CHECK(start == 14);
  TEST_CHECK(context_of("c", "#include <", &start) == PathContext_IncludeAngled);
  TEST_CHECK(start == 10);
  // Past the closing quote, other directives, plain code: words.
  TEST_CHECK(context_of("c", "#include <stdio.h> // st", &start) == PathContext_None);
  TEST_CHECK(context_of("c", "#include \"a.h\" x", &start) == PathContext_None);
  TEST_CHECK(context_of("c", "#define X <st", &start) == PathContext_None);
  TEST_CHECK(context_of("c", "#includes <st", &start) == PathContext_None);
  TEST_CHECK(context_of("c", "x = \"st", &start) == PathContext_None);
  TEST_CHECK(context_of("shell", "#include <st", &start) == PathContext_None);
  TEST_CHECK(context_of(NULL, "#include <st", &start) == PathContext_None);
}

void test_path_context_module_and_zig(void) {
  int start = -1;
  TEST_CHECK(context_of("c", "import std", &start) == PathContext_Module);
  TEST_CHECK(start == 7);
  TEST_CHECK(context_of("c", "  import stdlib.mal", &start) == PathContext_Module);
  TEST_CHECK(start == 9);
  TEST_CHECK(context_of("c", "import ", &start) == PathContext_Module);
  TEST_CHECK(start == 7);
  TEST_CHECK(context_of("c", "import stdio: pri", &start) == PathContext_None);
  TEST_CHECK(context_of("c", "import stdio as s", &start) == PathContext_None);
  TEST_CHECK(context_of("c", "imports x", &start) == PathContext_None);
  TEST_CHECK(context_of("c", "int import_x", &start) == PathContext_None);

  TEST_CHECK(context_of("zig", "const a = @import(\"sr", &start) == PathContext_ZigImport);
  TEST_CHECK(start == 19);
  TEST_CHECK(context_of("zig", "const a = @import(\"a.zig\").x", &start) == PathContext_None);
  TEST_CHECK(context_of("c", "@import(\"x", &start) == PathContext_None);
}

/* ---- candidates from a scratch tree ------------------------------------- */

static char g_root[] = "/tmp/yasvi_pathcomplete_XXXXXX";

static void make_file(const char* relative) {
  char path[512];
  snprintf(path, sizeof(path), "%s/%s", g_root, relative);
  FILE* file = fopen(path, "w");
  TEST_ASSERT(file != NULL);
  fclose(file);
}

static void make_dir(const char* relative) {
  char path[512];
  snprintf(path, sizeof(path), "%s/%s", g_root, relative);
  TEST_ASSERT(mkdir(path, 0755) == 0);
}

static void setup_tree(void) {
  TEST_ASSERT(mkdtemp(g_root) != NULL);
  // The project: src/ holds the edited file.
  make_dir("src");
  make_file("src/main.c");
  make_file("src/state.h");
  make_file("src/stack.c");
  make_dir("src/sub");
  make_file("src/sub/inner.h");
  make_file("src/build.zig");
  make_file("src/notes.txt");
  make_dir("src/lib");
  make_file("src/lib/util.zig");
  make_file("src/mymod.yc");
  // The include path: inc1 then inc2.
  make_dir("inc1");
  make_file("inc1/stdio.h");
  make_file("inc1/stdio.ymi");
  make_file("inc1/stdlib.h");
  make_file("inc1/stdlib.ymi");
  make_file("inc1/stdint.txt");  // neither a header nor a module
  make_dir("inc1/stdlib");
  make_file("inc1/stdlib/malloc.yc");
  make_file("inc1/stdlib/qsort.ymi");
  make_dir("inc1/sys");
  make_file("inc1/sys/stat.h");
  make_dir("inc1/bits");  // a directory with no module in it
  make_file("inc1/bits/types.h");
  make_dir("inc2");
  make_file("inc2/stddef.h");
  make_file("inc2/stdio.h");  // found already in inc1
}

static void remove_tree(void) {
  char command[600];
  snprintf(command, sizeof(command), "rm -rf %s", g_root);
  TEST_CHECK(system(command) == 0);
}

static void collect(CompletionList* list, PathContext context, const char* partial) {
  char src[512];
  char include_path[1100];
  snprintf(src, sizeof(src), "%s/src", g_root);
  snprintf(include_path, sizeof(include_path), "%s/inc1::%s/inc2", g_root, g_root);
  path_collect(list, context, partial, src, include_path);
}

// The candidates joined with spaces, for one comparison.
static void joined(const CompletionList* list, char* out, size_t size) {
  out[0] = '\0';
  for (int i = 0; i < list->count; ++i) {
    if (i > 0) {
      strncat(out, " ", size - strlen(out) - 1);
    }
    strncat(out, list->items[i], size - strlen(out) - 1);
  }
}

static void check_candidates(PathContext context, const char* partial, const char* expected) {
  CompletionList list;
  collect(&list, context, partial);
  char got[1024];
  joined(&list, got, sizeof(got));
  TEST_CHECK(strcmp(got, expected) == 0);
  TEST_MSG("'%s': expected '%s', got '%s'", partial, expected, got);
  completion_list_free(&list);
}

void test_path_collect(void) {
  setup_tree();

  // <...>: headers and directories on the include path, in its order.
  check_candidates(PathContext_IncludeAngled, "std", "stdio.h stdlib.h stdlib/ stddef.h");
  check_candidates(PathContext_IncludeAngled, "sys/", "sys/stat.h");
  check_candidates(PathContext_IncludeAngled, "b", "bits/");
  check_candidates(PathContext_IncludeAngled, "nothing", "");
  // "...": next to the file first (any file), then the include path.
  check_candidates(PathContext_IncludeQuoted, "st", "stack.c state.h stdio.h stdlib.h stdlib/ stddef.h");
  check_candidates(PathContext_IncludeQuoted, "sub/", "sub/inner.h");
  // import: modules, packages with their '.', module files next to the file.
  check_candidates(PathContext_Module, "std", "stdio stdlib stdlib.");
  check_candidates(PathContext_Module, "stdlib.", "stdlib.malloc stdlib.qsort");
  check_candidates(PathContext_Module, "stdlib.q", "stdlib.qsort");
  check_candidates(PathContext_Module, "my", "mymod");
  check_candidates(PathContext_Module, "bi", "");
  // @import("...": .zig files and directories next to the file.
  check_candidates(PathContext_ZigImport, "", "build.zig lib/ sub/");
  check_candidates(PathContext_ZigImport, "lib/", "lib/util.zig");

  remove_tree();
}

TEST_LIST = {
  {"path_context_include", test_path_context_include},
  {"path_context_module_and_zig", test_path_context_module_and_zig},
  {"path_collect", test_path_collect},
  {NULL, NULL}};
