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

#pragma once

#include <stdbool.h>

#include "completion.h"

/* Insert-mode completion of the names a line refers to by path, instead of
 * words: what follows
 *
 *   #include "...   files next to the edited file, then the include path
 *   #include <...   headers (and directories) on the include path
 *   import a.b      (yasc) modules: a/b.yc next to the edited file, a/b.ymi
 *                   or a/b.yc on the include path
 *   @import("...    (Zig) .zig files next to the edited file
 *
 * No editor or ncurses state: all of it runs in the host tests. */

/* The C compiler's header directories on YasOS, searched in this order. */
#ifndef YASVI_INCLUDE_PATH
#define YASVI_INCLUDE_PATH "/usr/include:/usr/lib/tcc/include"
#endif

typedef enum {
  PathContext_None,
  PathContext_IncludeQuoted,  // #include "
  PathContext_IncludeAngled,  // #include <
  PathContext_Module,         // import a.b
  PathContext_ZigImport,      // @import("
} PathContext;

/* What the text before `cursor` in `line` (of `len`) is completing, for a
 * buffer of filetype `filetype` ("c", "zig", ...; may be NULL). For anything
 * but PathContext_None, *start is the column the typed name starts at (just
 * after the quote, the < or "import "). */
PathContext path_context(const char* filetype, const char* line, int len, int cursor, int* start);

/* Fills `out` (empty or freed) with what `partial` -- the text from *start to
 * the cursor -- can become in `context`: whole names as they belong in the
 * line, a directory ending in '/' (a module package in '.'). `file_dir` is
 * the edited file's directory (NULL: the working directory), `include_path`
 * the ':'-separated header directories (YASVI_INCLUDE_PATH). */
void path_collect(CompletionList* out,
                  PathContext context,
                  const char* partial,
                  const char* file_dir,
                  const char* include_path);
