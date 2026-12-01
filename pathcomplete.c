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

#include "pathcomplete.h"

#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "fileops.h"

static bool path_is_ident(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

static int path_skip_spaces(const char* line, int i, int end) {
  while (i < end && (line[i] == ' ' || line[i] == '\t')) {
    ++i;
  }
  return i;
}

// `word` at column `i` of `line` (up to `end`), not followed by an identifier
// character. The column after it, or -1.
static int path_match_word(const char* line, int i, int end, const char* word) {
  const int length = (int)strlen(word);
  if (end - i < length || strncmp(&line[i], word, (size_t)length) != 0) {
    return -1;
  }
  if (i + length < end && path_is_ident(line[i + length])) {
    return -1;
  }
  return i + length;
}

// #include "... / #include <... with the cursor inside the name.
static PathContext path_include_context(const char* line, int cursor, int* start) {
  int i = path_skip_spaces(line, 0, cursor);
  if (i >= cursor || line[i] != '#') {
    return PathContext_None;
  }
  i = path_skip_spaces(line, i + 1, cursor);
  i = path_match_word(line, i, cursor, "include");
  if (i < 0) {
    return PathContext_None;
  }
  i = path_skip_spaces(line, i, cursor);
  if (i >= cursor || (line[i] != '"' && line[i] != '<')) {
    return PathContext_None;
  }
  const char close = line[i] == '"' ? '"' : '>';
  for (int j = i + 1; j < cursor; ++j) {
    if (line[j] == close) {
      return PathContext_None;  // past the name
    }
  }
  *start = i + 1;
  return close == '"' ? PathContext_IncludeQuoted : PathContext_IncludeAngled;
}

// yasc's `import a.b` with the cursor at the end of the (dotted) name.
static PathContext path_module_context(const char* line, int cursor, int* start) {
  int i = path_skip_spaces(line, 0, cursor);
  i = path_match_word(line, i, cursor, "import");
  if (i < 0 || i >= cursor || (line[i] != ' ' && line[i] != '\t')) {
    return PathContext_None;
  }
  i = path_skip_spaces(line, i, cursor);
  for (int j = i; j < cursor; ++j) {
    if (!path_is_ident(line[j]) && line[j] != '.') {
      return PathContext_None;  // `import M: x`, `import M as c`
    }
  }
  *start = i;
  return PathContext_Module;
}

// Zig's @import(" with the cursor inside the string.
static PathContext path_zig_context(const char* line, int cursor, int* start) {
  static const char opener[] = "@import(\"";
  const int length = (int)sizeof(opener) - 1;
  for (int i = cursor - length; i >= 0; --i) {
    if (strncmp(&line[i], opener, (size_t)length) != 0) {
      continue;
    }
    for (int j = i + length; j < cursor; ++j) {
      if (line[j] == '"') {
        return PathContext_None;
      }
    }
    *start = i + length;
    return PathContext_ZigImport;
  }
  return PathContext_None;
}

PathContext path_context(const char* filetype, const char* line, int len, int cursor, int* start) {
  if (filetype == NULL || line == NULL || cursor < 0 || cursor > len) {
    return PathContext_None;
  }
  if (strcmp(filetype, "c") == 0) {
    const PathContext context = path_include_context(line, cursor, start);
    return context != PathContext_None ? context : path_module_context(line, cursor, start);
  }
  if (strcmp(filetype, "zig") == 0) {
    return path_zig_context(line, cursor, start);
  }
  return PathContext_None;
}

// ---------------------------------------------------------------------------
// Candidates
// ---------------------------------------------------------------------------

typedef struct {
  CompletionList* out;
  const char* partial;
} PathCollector;

// Adds `name` unless it is there already or is what was typed. False once
// the list is full.
static bool path_add(PathCollector* collector, const char* name) {
  CompletionList* out = collector->out;
  if (out->count >= COMPLETION_MAX_ITEMS) {
    return false;
  }
  if (strcmp(name, collector->partial) == 0) {
    return true;
  }
  for (int i = 0; i < out->count; ++i) {
    if (strcmp(out->items[i], name) == 0) {
      return true;
    }
  }
  if (out->items == NULL) {
    out->items = (char**)malloc(sizeof(char*) * COMPLETION_MAX_ITEMS);
    if (out->items == NULL) {
      return false;
    }
  }
  const size_t length = strlen(name);
  char* copy = (char*)malloc(length + 1);
  if (copy == NULL) {
    return false;
  }
  memcpy(copy, name, length + 1);
  out->items[out->count++] = copy;
  return true;
}

static bool path_ends_with(const char* text, const char* suffix) {
  const size_t text_length = strlen(text);
  const size_t suffix_length = strlen(suffix);
  return text_length >= suffix_length &&
         strcmp(text + text_length - suffix_length, suffix) == 0;
}

typedef enum {
  PathFilter_Any,
  PathFilter_Headers,  // directories and .h
  PathFilter_Zig,      // directories and .zig
} PathFilter;

static bool path_filter_accepts(PathFilter filter, const char* match) {
  if (filter == PathFilter_Any || path_ends_with(match, "/")) {
    return true;
  }
  return path_ends_with(match, filter == PathFilter_Zig ? ".zig" : ".h");
}

// The files `partial` can become, taken from `base`. False once full.
static bool path_add_files(PathCollector* collector, const char* base, PathFilter filter) {
  char** matches = NULL;
  const int count = path_complete_in(base, collector->partial, &matches);
  bool more = true;
  for (int i = 0; i < count && more; ++i) {
    if (path_filter_accepts(filter, matches[i])) {
      more = path_add(collector, matches[i]);
    }
  }
  path_matches_free(matches, count);
  return more;
}

// Calls `visit` for every directory of the ':'-separated `include_path`.
// Stops when it returns false.
static bool path_for_each_include_dir(const char* include_path,
                                      bool (*visit)(PathCollector*, const char*, PathFilter),
                                      PathCollector* collector,
                                      PathFilter filter) {
  if (include_path == NULL) {
    return true;
  }
  const char* p = include_path;
  while (*p != '\0') {
    const char* colon = strchr(p, ':');
    const size_t length = colon != NULL ? (size_t)(colon - p) : strlen(p);
    if (length > 0) {
      char* dir = (char*)malloc(length + 1);
      if (dir == NULL) {
        return false;
      }
      memcpy(dir, p, length);
      dir[length] = '\0';
      const bool more = visit(collector, dir, filter);
      free(dir);
      if (!more) {
        return false;
      }
    }
    if (colon == NULL) {
      break;
    }
    p = colon + 1;
  }
  return true;
}

// A module's file name: the length of its stem when it ends in .yc or .ymi,
// else 0.
static size_t path_module_stem(const char* name) {
  if (path_ends_with(name, ".yc")) {
    return strlen(name) - 3;
  }
  if (path_ends_with(name, ".ymi")) {
    return strlen(name) - 4;
  }
  return 0;
}

// True when directory `path` holds a module (a .yc or .ymi file) itself.
static bool path_dir_has_module(const char* path) {
  DIR* dir = opendir(path);
  if (dir == NULL) {
    return false;
  }
  bool found = false;
  struct dirent* entry;
  while (!found && (entry = readdir(dir)) != NULL) {
    found = entry->d_name[0] != '.' && path_module_stem(entry->d_name) > 0;
  }
  closedir(dir);
  return found;
}

static int path_compare_names(const void* a, const void* b) {
  return strcmp(*(char* const*)a, *(char* const*)b);
}

// The modules `partial` (a.b.c: package a.b, name prefix c) can become, with
// `root` as the module root. False once full.
static bool path_add_modules(PathCollector* collector, const char* root, PathFilter filter) {
  (void)filter;
  const char* partial = collector->partial;
  const char* last_dot = strrchr(partial, '.');
  const size_t package_length = last_dot != NULL ? (size_t)(last_dot - partial) + 1 : 0;
  const char* prefix = partial + package_length;
  const size_t prefix_length = strlen(prefix);

  // root/a/b/
  const size_t root_length = strlen(root);
  char* dir_path = (char*)malloc(root_length + package_length + 2);
  if (dir_path == NULL) {
    return false;
  }
  memcpy(dir_path, root, root_length);
  dir_path[root_length] = '/';
  for (size_t i = 0; i < package_length; ++i) {
    dir_path[root_length + 1 + i] = partial[i] == '.' ? '/' : partial[i];
  }
  dir_path[root_length + 1 + package_length] = '\0';

  DIR* dir = opendir(dir_path);
  if (dir == NULL) {
    free(dir_path);
    return true;
  }
  // On the heap: vi's stack is sized to its profile (Makefile -stack-size).
  char** names = (char**)malloc(sizeof(char*) * COMPLETION_MAX_ITEMS);
  if (names == NULL) {
    closedir(dir);
    free(dir_path);
    return false;
  }
  int count = 0;
  struct dirent* entry;
  while (count < COMPLETION_MAX_ITEMS && (entry = readdir(dir)) != NULL) {
    const char* name = entry->d_name;
    if (name[0] == '.' || strncmp(name, prefix, prefix_length) != 0) {
      continue;
    }
    size_t stem = path_module_stem(name);
    bool package = false;
    if (stem == 0) {
      // A directory that holds modules: a package, completed with its '.'.
      char* full = path_join(dir_path, name);
      struct stat st;
      package = full != NULL && stat(full, &st) == 0 && S_ISDIR(st.st_mode) &&
                path_dir_has_module(full);
      free(full);
      if (!package) {
        continue;
      }
      stem = strlen(name);
    }
    char* candidate = (char*)malloc(package_length + stem + 2);
    if (candidate == NULL) {
      break;
    }
    memcpy(candidate, partial, package_length);
    memcpy(candidate + package_length, name, stem);
    candidate[package_length + stem] = package ? '.' : '\0';
    candidate[package_length + stem + 1] = '\0';
    names[count++] = candidate;
  }
  closedir(dir);
  free(dir_path);

  qsort(names, (size_t)count, sizeof(names[0]), path_compare_names);
  bool more = true;
  for (int i = 0; i < count; ++i) {
    if (more) {
      more = path_add(collector, names[i]);
    }
    free(names[i]);
  }
  free(names);
  return more;
}

void path_collect(CompletionList* out,
                  PathContext context,
                  const char* partial,
                  const char* file_dir,
                  const char* include_path) {
  out->items = NULL;
  out->count = 0;
  if (partial == NULL || context == PathContext_None) {
    return;
  }
  PathCollector collector = {out, partial};
  const char* here = file_dir != NULL && file_dir[0] != '\0' ? file_dir : ".";
  switch (context) {
    case PathContext_IncludeQuoted:
      if (path_add_files(&collector, here, PathFilter_Any)) {
        path_for_each_include_dir(include_path, path_add_files, &collector, PathFilter_Headers);
      }
      break;
    case PathContext_IncludeAngled:
      path_for_each_include_dir(include_path, path_add_files, &collector, PathFilter_Headers);
      break;
    case PathContext_Module:
      if (path_add_modules(&collector, here, PathFilter_Any)) {
        path_for_each_include_dir(include_path, path_add_modules, &collector, PathFilter_Any);
      }
      break;
    case PathContext_ZigImport:
      path_add_files(&collector, here, PathFilter_Zig);
      break;
    case PathContext_None:
      break;
  }
}
