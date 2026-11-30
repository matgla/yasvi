/*
 Copyright (c) 2025 Mateusz Stadnik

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

#include "c.h"

#include <stdbool.h>
#include <string.h>

// .yc: yasc sources (tinycc docs/yasc_modules.md, "File names")
static const char* c_extensions[] = {".c", ".yc", ".h", ".cpp", ".hpp", ".cc", ".cxx", NULL};

// C keywords
static const char* keywords_1[] = {
  "if",       "else",     "while",    "for",      "return",   "break",
  "continue", "switch",   "case",     "default",  "do",       "goto",
  "typedef",  "struct",   "union",    "static",   "extern",   "inline",
  "const",    "volatile", "enum",     "register", "restrict", "sizeof",
  "auto",     "_Alignas", "_Alignof", "_Atomic",  "_Generic", "_Noreturn",
  "_Static_assert",       "_Thread_local",        "alignas",  "alignof",
  "constexpr",            "static_assert",        "thread_local",
  "typeof",   "typeof_unqual",        "asm",      "__asm__",  "__attribute__",
  "__typeof__",           "__auto_type",
  NULL};

// C types
static const char* types[] = {
  "int",      "char",   "float",   "double",  "void",
  "bool",     "short",  "long",    "size_t",  "ssize_t",
  "int8_t",   "int16_t","int32_t", "int64_t",
  "uint8_t",  "uint16_t","uint32_t","uint64_t",
  "uintptr_t","intptr_t","off_t",  "FILE",    "ptrdiff_t",
  "unsigned", "signed", "_Bool",   "wchar_t", "va_list", NULL};

// The yasc dialect of tinycc (its default; -ccompat is regular C). tcc takes
// these words as keywords only where its parser expects them, and as names
// everywhere else, so each one is checked against its neighbours
// (yasc_word_token). The same rules as tools/vscode-yasc.
static const char* yasc_keywords[] = {
  "owned",    "view",     "out",        "drop",
  "inout",    "in",       "unused",
  "defer",    "errdefer", "try",        "catch",      "error",   "module",
  "import",   "export",   "error_name", "error_from", "move",    "borrow",
  "unsafe",   "borrows",  "takes",      "when",       "ro",      "wo",
  "w1c",      "unreachable", "cast",    "unsafe_cast", "c_api", "undefined", "as",
  "unsafe_suppress", "ok", "public", "private", "alias", NULL};

// The permissions and modifiers of cast<...> / unsafe_cast<...>: keywords only
// inside that list (int(T), float(T), enum(T) there are permissions, not types)
static const char* yasc_cast_permissions[] = {
  "as", "int", "trunc", "bits", "float", "enum", "ptr", "align", "addr", "qual", "const", "fn", NULL};

// C words after which a yasc word is not a qualifier or a register field's mark:
// `struct view`, `return ro;`, `const my_t ro;` are regular C
static const char* yasc_not_before[] = {
  "struct", "union",   "enum",     "typedef", "const",  "volatile", "static",
  "extern", "register","inline",   "restrict","return", "case",     "goto",
  "else",   "do",      "sizeof",   "typeof",  "alignof",NULL};

// lang_state bits
#define C_STATE_ERROR_SET 0x01   // inside the braces of `error Set { ... }`
#define C_STATE_ERROR_NAME 0x02  // `error Set` ended the line: a '{' may follow

// Secondary keywords/constants
static const char* keywords_2[] = {
  "false", "true", "NULL", "FALSE", "TRUE", "nullptr", NULL};

// Symbols
static const char* symbols = "+-|<>=:?!(),;/";
static const char* symbols2 = "*&{}[]";
static const char* whitespace_symbols = " \f\n\r\t\v";
static const char* include_symbols = "\"<>";
static const char* string_symbols = "\"'";

static bool is_token(const char** array, const char* word, int n) {
  for (const char** kw = array; *kw != NULL; ++kw) {
    if ((int)strlen(*kw) != n) {
      continue;
    }
    if (strncmp(*kw, word, n) == 0) {
      return true;
    }
  }
  return false;
}

static bool is_ident_start(char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

static bool is_ident_char(char c) {
  return is_ident_start(c) || (c >= '0' && c <= '9');
}

static bool is_space(char c) {
  return c == ' ' || c == '\t';
}

static bool word_is(const char* line, int start, int end, const char* word) {
  const int n = (int)strlen(word);
  return end - start == n && strncmp(&line[start], word, n) == 0;
}

// The first non-blank position at or after `i` (ctx->len at the end)
static int skip_blanks(const HighlightContext* ctx, int i) {
  while (i < ctx->len && is_space(ctx->line[i])) {
    ++i;
  }
  return i;
}

// The last non-blank position before `i` (-1 at the start of the line)
static int skip_blanks_back(const HighlightContext* ctx, int i) {
  --i;
  while (i >= 0 && is_space(ctx->line[i])) {
    --i;
  }
  return i;
}

// The end of the word that starts at `i`
static int word_end(const HighlightContext* ctx, int i) {
  while (i < ctx->len && is_ident_char(ctx->line[i])) {
    ++i;
  }
  return i;
}

// The word that ends just before `end` (blanks skipped): its start, or -1
static int word_before(const HighlightContext* ctx, int end, int* word_stop) {
  const int last = skip_blanks_back(ctx, end);
  if (last < 0 || !is_ident_char(ctx->line[last])) {
    return -1;
  }
  int start = last;
  while (start > 0 && is_ident_char(ctx->line[start - 1])) {
    --start;
  }
  *word_stop = last + 1;
  return start;
}

// `s.word`, `p->word`: a member, never a keyword
static bool after_member_access(const HighlightContext* ctx, int start) {
  const int p = skip_blanks_back(ctx, start);
  return p >= 0 && (ctx->line[p] == '.' || (ctx->line[p] == '>' && p > 0 && ctx->line[p - 1] == '-'));
}

static bool is_qualifier_after_star(const char* line, int start, int end) {
  return word_is(line, start, end, "owned") || word_is(line, start, end, "view");
}

// What may stand in a parameter array's brackets beside a pointer qualifier
static bool is_bracket_word(const char* line, int start, int end) {
  return is_qualifier_after_star(line, start, end) || word_is(line, start, end, "restrict") ||
         word_is(line, start, end, "const") || word_is(line, start, end, "volatile") ||
         word_is(line, start, end, "static");
}

// `char *view argv[owned]`, `int a[?4]`: a parameter array's
// brackets qualify the pointer it becomes, as C99's `a[const]` -- after
// `name[` and other such words, with only words and numbers up to the ']'
static bool in_param_brackets(const HighlightContext* ctx, int start, int end) {
  const char* line = ctx->line;
  int p = skip_blanks_back(ctx, start);
  if (p >= 0 && line[p] == '?') {
    p = skip_blanks_back(ctx, p);  // `[?view]`
  }
  while (p >= 0 && is_ident_char(line[p])) {
    int stop = 0;
    const int w = word_before(ctx, p + 1, &stop);
    if (w < 0 || !is_bracket_word(line, w, stop)) {
      return false;
    }
    p = skip_blanks_back(ctx, w);
  }
  if (p < 0 || line[p] != '[') {
    return false;
  }
  const int q = skip_blanks_back(ctx, p);
  if (q < 0 || !is_ident_char(line[q])) {
    return false;
  }
  for (int i = end; i < ctx->len; ++i) {
    if (line[i] == ']') {
      return true;
    }
    if (!is_ident_char(line[i]) && !is_space(line[i])) {
      return false;
    }
  }
  return false;
}

// owned(dealloc), borrows(x, ...), takes(p), c_api(T): the qualifiers with a list
static bool is_qualifier_with_list(const char* line, int start, int end) {
  return word_is(line, start, end, "owned") || word_is(line, start, end, "borrows") ||
         word_is(line, start, end, "takes") || word_is(line, start, end, "c_api");
}

// The position just after the ')' closing the '(' at `open` (no nesting), or -1
static int list_end(const HighlightContext* ctx, int open) {
  for (int i = open + 1; i < ctx->len; ++i) {
    if (ctx->line[i] == '(') {
      return -1;
    }
    if (ctx->line[i] == ')') {
      return i + 1;
    }
  }
  return -1;
}

// In a pointer's `*@( ... )` (or `*?@( ... )`): the words of one '*', after
// the '(' or a ',' at its level
static bool in_star_group(const HighlightContext* ctx, int start) {
  const char* line = ctx->line;
  int depth = 0;
  for (int i = start - 1; i >= 0; --i) {
    if (line[i] == ')') {
      ++depth;
    } else if (line[i] == '(') {
      if (depth > 0) {
        --depth;
        continue;
      }
      return i >= 2 && line[i - 1] == '@' &&
             (line[i - 2] == '*' || (line[i - 2] == '?' && i >= 3 && line[i - 3] == '*'));
    } else if (depth == 0 && !is_ident_char(line[i]) && !is_space(line[i]) && line[i] != ',') {
      return false;
    }
  }
  return false;
}

// A pointer qualifier may come here: against a '*' (after its '?'), in its
// @( ), after owned / view, or after the list of owned(...) / borrows(...) /
// takes(...)
static bool in_qualifier_position(const HighlightContext* ctx, int start) {
  const char* line = ctx->line;
  if (start >= 2 && line[start - 1] == '?' && line[start - 2] == '*') {
    return true;
  }
  if (in_star_group(ctx, start)) {
    return true;
  }
  const int p = skip_blanks_back(ctx, start);
  if (p < 0) {
    return false;
  }
  if (line[p] == '*') {
    return true;
  }
  if (line[p] == ')') {
    int open = p - 1;
    while (open >= 0 && line[open] != '(' && line[open] != ')') {
      --open;
    }
    if (open < 0 || line[open] != '(') {
      return false;
    }
    int stop = 0;
    const int w = word_before(ctx, open, &stop);
    return w >= 0 && is_qualifier_with_list(line, w, stop) && !after_member_access(ctx, w);
  }
  int stop = 0;
  const int w = word_before(ctx, start, &stop);
  return w >= 0 && is_qualifier_after_star(line, w, stop);
}

// A name (not a number, not a C keyword) just before `start`, after a blank:
// a type in `int view fd`, `int ?owned(close) fd`, `regex_t owned(regfree) re`,
// `struct t borrows(x) {`
static bool after_type_name(const HighlightContext* ctx, int start) {
  int stop = 0;
  if (start >= 2 && ctx->line[start - 1] == '?' && is_space(ctx->line[start - 2])) {
    --start;
  }
  const int w = word_before(ctx, start, &stop);
  if (w < 0 || stop == start || !is_ident_start(ctx->line[w])) {
    return false;
  }
  return !is_token(yasc_not_before, &ctx->line[w], stop - w) &&
         !is_token(keywords_1, &ctx->line[w], stop - w) && !after_member_access(ctx, w);
}

// After a qualifier's list a declaration goes on: a name, '*', '{' (a struct's
// borrows(x)), or the end of the line
static bool declaration_follows_list(const HighlightContext* ctx, int open) {
  const int e = list_end(ctx, open);
  if (e < 0) {
    return false;
  }
  const int n = skip_blanks(ctx, e);
  return n == ctx->len || is_ident_start(ctx->line[n]) || ctx->line[n] == '*' ||
         ctx->line[n] == '{';
}

// `uint32_t status w1c;`: ro / wo / w1c after a member's declarator -- a name
// after a type (not `int ro;`, `struct s ro;`, `return ro;`), `*p`, a bit-field
// width (`irq:1`) or an array (`fifo[4]`)
static bool after_member_declarator(const HighlightContext* ctx, int start) {
  const char* line = ctx->line;
  const int p = skip_blanks_back(ctx, start);
  if (p < 0 || p == start - 1) {
    return false;
  }
  if (line[p] == ']') {
    return true;
  }
  int stop = 0;
  const int w = word_before(ctx, start, &stop);
  if (w < 0) {
    return false;
  }
  const int before = skip_blanks_back(ctx, w);
  if (!is_ident_start(line[w])) {
    return before >= 0 && line[before] == ':';  // irq:1 w1c
  }
  if (is_token(yasc_not_before, &line[w], stop - w) || is_token(keywords_1, &line[w], stop - w) ||
      is_token(types, &line[w], stop - w)) {
    return false;
  }
  if (before >= 0 && line[before] == '*') {
    return true;
  }
  int stop2 = 0;
  const int w2 = word_before(ctx, w, &stop2);
  return w2 >= 0 && stop2 < w && is_ident_start(line[w2]) &&
         !is_token(yasc_not_before, &line[w2], stop2 - w2);
}

// `error` (not a member) just before `start`, as in `error Set` or `error.Name`
static bool error_keyword_before(const HighlightContext* ctx, int start, char sep) {
  int p = sep == '.' ? start - 1 : start;
  if (sep == '.') {
    if (p < 0 || ctx->line[p] != '.') {
      return false;
    }
  }
  int stop = 0;
  const int w = word_before(ctx, p, &stop);
  if (w < 0 || (sep == '.' && stop != p) || !word_is(ctx->line, w, stop, "error")) {
    return false;
  }
  return !after_member_access(ctx, w);
}

static bool only_blanks_before(const HighlightContext* ctx, int start) {
  return skip_blanks_back(ctx, start) < 0;
}

// The module name after `module` / `import` (ends at `end`): where the blanks
// after it end, or -1 when no name follows
static int module_name_end(const HighlightContext* ctx, int end) {
  int i = skip_blanks(ctx, end);
  if (i == end || i == ctx->len || !is_ident_start(ctx->line[i])) {
    return -1;
  }
  while (i < ctx->len && (is_ident_char(ctx->line[i]) || ctx->line[i] == '.')) {
    ++i;
  }
  return skip_blanks(ctx, i);
}

static bool is_visibility_word(const HighlightContext* ctx, int start) {
  const int end = word_end(ctx, start);
  return word_is(ctx->line, start, end, "public") || word_is(ctx->line, start, end, "private");
}

// After `export` (ends at `end`): an export block's '{', a declaration, or
// `public` / `private` and one of those
static bool export_follows(const HighlightContext* ctx, int end) {
  int i = skip_blanks(ctx, end);
  if (i < ctx->len && ctx->line[i] == '{') {
    return true;
  }
  if (i == end || i == ctx->len || !is_ident_start(ctx->line[i])) {
    return false;
  }
  if (is_visibility_word(ctx, i)) {
    const int w = word_end(ctx, i);
    const int n = skip_blanks(ctx, w);
    return n < ctx->len && (ctx->line[n] == '{' || (n > w && is_ident_start(ctx->line[n])));
  }
  return true;
}

// `module a.b;` / `import a.b;`, for module also `module a.b export
// [public | private] {` (no module is named public or private: tcc module.c
// yasc_module_decl), for import also `import a.b as c;`, `import a.b *;` and
// `import a.b: x, y;`: the rest of the line after the keyword
static bool module_name_follows(const HighlightContext* ctx, int end, bool is_import) {
  if (!is_import && is_visibility_word(ctx, skip_blanks(ctx, end))) {
    return false;
  }
  int i = module_name_end(ctx, end);
  if (i < 0 || i == ctx->len) {
    return false;
  }
  if (!is_import && word_is(ctx->line, i, word_end(ctx, i), "export")) {
    const int w = word_end(ctx, i);
    int n = skip_blanks(ctx, w);
    if (n < ctx->len && is_visibility_word(ctx, n)) {
      n = skip_blanks(ctx, word_end(ctx, n));
    }
    return n < ctx->len && ctx->line[n] == '{';
  }
  if (is_import && ctx->line[i] == '*') {
    i = skip_blanks(ctx, i + 1);
  } else if (is_import && word_is(ctx->line, i, word_end(ctx, i), "as")) {
    const int alias = skip_blanks(ctx, i + 2);
    if (alias == i + 2 || alias == ctx->len || !is_ident_start(ctx->line[alias])) {
      return false;
    }
    i = skip_blanks(ctx, word_end(ctx, alias));
  } else if (is_import && ctx->line[i] == ':') {
    // one or more names, comma separated
    int name = skip_blanks(ctx, i + 1);
    for (;;) {
      if (name == ctx->len || !is_ident_start(ctx->line[name])) {
        return false;
      }
      i = skip_blanks(ctx, word_end(ctx, name));
      if (i == ctx->len || ctx->line[i] != ',') {
        break;
      }
      name = skip_blanks(ctx, i + 1);
    }
  }
  return i < ctx->len && ctx->line[i] == ';';
}

// The `as` of `import a.b as c;` starts at `start`
static bool import_word_at(const HighlightContext* ctx, int start) {
  const int first = skip_blanks(ctx, 0);
  const int kw_end = word_end(ctx, first);
  return word_is(ctx->line, first, kw_end, "import") && module_name_end(ctx, kw_end) == start &&
         module_name_follows(ctx, kw_end, true);
}

// The `export` at `start` begins a declaration or an export block: first on
// the line, or after `module a.b`
static bool export_word_at(const HighlightContext* ctx, int start) {
  const int first = skip_blanks(ctx, 0);
  const int kw_end = word_end(ctx, first);
  if (first == start) {
    return export_follows(ctx, word_end(ctx, start));
  }
  return word_is(ctx->line, first, kw_end, "module") && module_name_end(ctx, kw_end) == start &&
         module_name_follows(ctx, kw_end, false);
}

// The `alias` at `start` begins a declaration: first on the line, or after
// `export`, `export public`, `export private`
static bool alias_word_at(const HighlightContext* ctx, int start) {
  int i = skip_blanks(ctx, 0);
  if (i == start) {
    return true;
  }
  int e = word_end(ctx, i);
  if (!word_is(ctx->line, i, e, "export")) {
    return false;
  }
  i = skip_blanks(ctx, e);
  if (i == start) {
    return true;
  }
  e = word_end(ctx, i);
  return (word_is(ctx->line, i, e, "public") || word_is(ctx->line, i, e, "private")) && skip_blanks(ctx, e) == start;
}

// The `public` / `private` of `export public {` starts at `start`
static bool export_level_at(const HighlightContext* ctx, int start) {
  int e = start;
  while (e > 0 && (ctx->line[e - 1] == ' ' || ctx->line[e - 1] == '\t')) {
    --e;
  }
  int w = e;
  while (w > 0 && is_ident_char(ctx->line[w - 1])) {
    --w;
  }
  return e < start && word_is(ctx->line, w, e, "export") && export_word_at(ctx, w) && export_follows(ctx, e);
}

// The token of a yasc word in this position, or -1 when it is a name here
// A cast permission: one of yasc_cast_permissions at `start`, followed by
// '(', ',' or '>'
static bool is_cast_permission_at(const HighlightContext* ctx, int start, int* stop) {
  const int end = word_end(ctx, start);
  if (end == start || !is_token(yasc_cast_permissions, &ctx->line[start], end - start)) {
    return false;
  }
  const int next = skip_blanks(ctx, end);
  if (stop != NULL) {
    *stop = end;
  }
  return next < ctx->len && strchr("(,>", ctx->line[next]) != NULL;
}

// cast< / unsafe_cast< opening a permission list: the word ends at `end`, a
// '<' and a permission follow (`cast < 3` compares a variable named cast)
static bool cast_list_follows(const HighlightContext* ctx, int end) {
  const int lt = skip_blanks(ctx, end);
  if (lt >= ctx->len || ctx->line[lt] != '<') {
    return false;
  }
  return is_cast_permission_at(ctx, skip_blanks(ctx, lt + 1), NULL);
}

// The word at [start, end) is a permission in a cast's list: right after
// `cast<` / `unsafe_cast<`, or after a ',' at parenthesis depth 0 of that list
static bool in_cast_list(const HighlightContext* ctx, int start, int end) {
  const char* line = ctx->line;
  if (!is_cast_permission_at(ctx, start, NULL) || word_end(ctx, start) != end) {
    return false;
  }
  int depth = 0;
  for (int i = skip_blanks_back(ctx, start); i >= 0; --i) {
    const char c = line[i];
    if (c == ')') {
      ++depth;
    } else if (c == '(') {
      if (--depth < 0) {
        return false;
      }
    } else if (strchr(";{}>\"'", c) != NULL) {
      return false;
    } else if (c == '<' && depth == 0) {
      int stop = 0;
      const int w = word_before(ctx, i, &stop);
      return w >= 0 && (word_is(line, w, stop, "cast") || word_is(line, w, stop, "unsafe_cast")) &&
             cast_list_follows(ctx, stop);
    }
  }
  return false;
}

static bool is_param_word(const char* line, int start, int end) {
  return word_is(line, start, end, "out") || word_is(line, start, end, "drop") ||
         word_is(line, start, end, "inout") || word_is(line, start, end, "in") ||
         word_is(line, start, end, "unused");
}

// In takes(...)'s list (`takes(p, ok: 0)`): the '(' before START at its level
// follows the word takes
static bool in_takes_list(const HighlightContext* ctx, int start) {
  const char* line = ctx->line;
  for (int i = start - 1; i >= 0; --i) {
    if (line[i] == ')') {
      return false;
    }
    if (line[i] == '(') {
      int stop = 0;
      const int w = word_before(ctx, i, &stop);
      return w >= 0 && word_is(line, w, stop, "takes");
    }
  }
  return false;
}

static int yasc_word_token(const HighlightContext* ctx, int start, int end) {
  const char* line = ctx->line;
  if (after_member_access(ctx, start)) {
    return -1;
  }
  const int next_at = skip_blanks(ctx, end);
  const char next = next_at < ctx->len ? line[next_at] : '\0';
  const bool eol = next_at == ctx->len;

  // `takes(p, ok: 0)`: the status that means p was taken
  if (word_is(line, start, end, "ok")) {
    return next == ':' && in_takes_list(ctx, start) ? EHighlightToken_Keyword : -1;
  }

  // owned / view qualify a pointer: against its '*' (after its ?, in its @( )
  // qualifier); owned(dealloc), borrows(x), takes(p) there too
  const bool listed = next == '(' && is_qualifier_with_list(line, start, end);
  if (is_qualifier_after_star(line, start, end) || listed) {
    if (in_qualifier_position(ctx, start)) {
      if (listed) {
        return EHighlightToken_Keyword;
      }
      if (word_is(line, start, end, "takes") || word_is(line, start, end, "borrows") ||
          word_is(line, start, end, "c_api")) {
        return -1;
      }
      return eol || is_ident_start(next) || next == '*' || next == ')' || next == ',' || next == '['
                 ? EHighlightToken_Keyword
                 : -1;
    }
    if (!listed && in_param_brackets(ctx, start, end)) {
      return EHighlightToken_Keyword;
    }
    // after a type: int handles (`int view fd`, `int ?owned(close) fd`),
    // owned objects (`regex_t owned(regfree) re`), `struct t borrows(text) {`
    if (!after_type_name(ctx, start) || word_is(line, start, end, "c_api")) {
      return -1;
    }
    // `!void takes(p) f(...)`, `int takes(p, ok: 0) f(...)`: the function's
    // name follows (`int takes(int v);` declares a function called takes)
    if (word_is(line, start, end, "takes")) {
      const int e = listed ? list_end(ctx, next_at) : -1;
      const int n = e < 0 ? -1 : skip_blanks(ctx, e);
      return n >= 0 && n < ctx->len && is_ident_start(line[n]) ? EHighlightToken_Keyword : -1;
    }
    if (listed) {
      return declaration_follows_list(ctx, next_at) ? EHighlightToken_Keyword : -1;
    }
    return next_at > end && is_ident_start(next) && !word_is(line, start, end, "borrows")
               ? EHighlightToken_Keyword
               : -1;
  }
  if (word_is(line, start, end, "borrows") || word_is(line, start, end, "takes") ||
      word_is(line, start, end, "c_api")) {
    return -1;
  }
  // unsafe { ... }, unsafe(expr)
  if (word_is(line, start, end, "unsafe")) {
    return next == '{' || next == '(' ? EHighlightToken_Keyword : -1;
  }
  // `long i when(V_INT);` in a tagged union: after a member's name (not
  // `#define when(e)`)
  if (word_is(line, start, end, "when")) {
    const int p = skip_blanks_back(ctx, start);
    if (next != '(' || p < 0 || p == start - 1) {
      return -1;
    }
    int stop = 0;
    const int w = word_before(ctx, start, &stop);
    return line[p] == ']' || (w >= 0 && !is_token(yasc_not_before, &line[w], stop - w) &&
                              !is_token(keywords_1, &line[w], stop - w) &&
                              !word_is(line, w, stop, "define"))
               ? EHighlightToken_Keyword
               : -1;
  }
  // register fields: `uint32_t irq:1 w1c;`, `volatile uint32_t id ro;`
  if (word_is(line, start, end, "ro") || word_is(line, start, end, "wo") ||
      word_is(line, start, end, "w1c")) {
    return (next == ';' || next == ',') && after_member_declarator(ctx, start)
               ? EHighlightToken_Keyword
               : -1;
  }
  // the statements `unused(a, b);` and `unsafe_suppress(leak, p);`: at a
  // statement's start
  if ((word_is(line, start, end, "unused") || word_is(line, start, end, "unsafe_suppress")) && next == '(') {
    const int p = skip_blanks_back(ctx, start);
    return p < 0 || strchr(";{}", line[p]) != NULL ? EHighlightToken_Keyword : -1;
  }
  // out / inout / in / drop / unused: where a parameter's declaration starts
  // -- after '(' or ',' (or first on a line: the parameters go on) or another
  // of them -- with its type after them; out / inout / drop also after an int
  // handle's type, before owned / view (`int drop ?owned(close) fd`).
  // Names everywhere else, as the compiler reads them: `out char *out`,
  // `FILE *in`, `in = 0`, `int unused)`, `struct out x`.
  if (is_param_word(line, start, end)) {
    // `?out T *p` (out that need not write on every return): the '?' glued to
    // `out`, the pair after '(' or ',' (or first on a line), a type after it
    if (start > 0 && line[start - 1] == '?') {
      if (!word_is(line, start, end, "out") || next_at == end || !is_ident_start(next)) {
        return -1;
      }
      const int p = skip_blanks_back(ctx, start - 1);
      return p < 0 || line[p] == '(' || line[p] == ',' ? EHighlightToken_Keyword : -1;
    }
    if (next == '?' && next_at + 1 < ctx->len && is_ident_start(line[next_at + 1]) &&
        !word_is(line, start, end, "in") && !word_is(line, start, end, "unused")) {
      const int w_end = word_end(ctx, next_at + 1);
      if (word_is(line, next_at + 1, w_end, "owned") || word_is(line, next_at + 1, w_end, "view")) {
        return EHighlightToken_Keyword;  // `int drop ?owned(close) fd`
      }
    }
    if (next_at == end || !is_ident_start(next)) {
      return -1;
    }
    const int next_end = word_end(ctx, next_at);
    if (!word_is(line, start, end, "in") && !word_is(line, start, end, "unused") &&
        (word_is(line, next_at, next_end, "owned") || word_is(line, next_at, next_end, "view"))) {
      return EHighlightToken_Keyword;
    }
    const int p = skip_blanks_back(ctx, start);
    if (p < 0 || line[p] == '(' || line[p] == ',') {
      return EHighlightToken_Keyword;
    }
    int stop = 0;
    const int w = word_before(ctx, start, &stop);
    return w >= 0 && is_param_word(line, w, stop) ? EHighlightToken_Keyword : -1;
  }
  if (word_is(line, start, end, "defer") || word_is(line, start, end, "errdefer")) {
    return eol || is_ident_start(next) || next == '*' || next == '{' || next == '('
               ? EHighlightToken_Keyword
               : -1;
  }
  if (word_is(line, start, end, "try")) {
    return is_ident_start(next) || next == '(' || next == '*' || next == '&' ? EHighlightToken_Keyword
                                                                             : -1;
  }
  // unreachable: an expression of its own -- `unreachable;`, `default:
  // unreachable;`, `f() catch unreachable` -- not a name being declared
  // (`int unreachable;`), called (`unreachable()`) or assigned
  if (word_is(line, start, end, "unreachable")) {
    if (eol || strchr(";,)}", next) == NULL) {
      return -1;
    }
    const int p = skip_blanks_back(ctx, start);
    if (p < 0 || strchr(";{}:)", line[p]) != NULL) {
      return EHighlightToken_Keyword;
    }
    int stop = 0;
    const int w = word_before(ctx, start, &stop);
    return w >= 0 && (word_is(line, w, stop, "else") || word_is(line, w, stop, "catch")) ? EHighlightToken_Keyword
                                                                                          : -1;
  }
  // `T x = undefined;` / `int a = undefined, b = 1;`: a whole initializer, a
  // value like nullptr -- not `x == undefined`, `x += undefined`, `undefined;`
  // or `int undefined;`
  if (word_is(line, start, end, "undefined")) {
    if (eol || (next != ';' && next != ',')) {
      return -1;
    }
    const int p = skip_blanks_back(ctx, start);
    return p >= 0 && line[p] == '=' && (p == 0 || strchr("=!<>+-*/%&|^", line[p - 1]) == NULL)
               ? EHighlightToken_Keyword2
               : -1;
  }
  // f() catch X, catch |e| {...}: after the end of an expression, or first on a
  // continuation line
  if (word_is(line, start, end, "catch")) {
    if (next == '|' || next == '{') {
      return EHighlightToken_Keyword;
    }
    if (eol || strchr(";,=)].:", next) != NULL) {
      return -1;
    }
    const int p = skip_blanks_back(ctx, start);
    if (p < 0) {
      return next != '(' ? EHighlightToken_Keyword : -1;
    }
    return is_ident_char(line[p]) || strchr(")]\"'", line[p]) != NULL ? EHighlightToken_Keyword : -1;
  }
  // error.Name, error Set { ... }, error Set e, error any
  if (word_is(line, start, end, "error")) {
    if (next_at == end && next == '.' && end + 1 < ctx->len && line[end + 1] >= 'A' &&
        line[end + 1] <= 'Z') {
      return EHighlightToken_Keyword;
    }
    return next_at > end && is_ident_start(next) ? EHighlightToken_Keyword : -1;
  }
  // cast<PERMISSION(T), MODIFIER...>(x), unsafe_cast<...>(x)
  if (word_is(line, start, end, "cast") || word_is(line, start, end, "unsafe_cast")) {
    return cast_list_follows(ctx, end) ? EHighlightToken_Keyword : -1;
  }
  if (word_is(line, start, end, "error_name") || word_is(line, start, end, "error_from") ||
      word_is(line, start, end, "move") || word_is(line, start, end, "borrow")) {
    return next == '(' ? EHighlightToken_Keyword : -1;
  }
  // module a.b [export [public | private] {]; import a.b [as c | * | : x, y];
  // export [public | private] DECL or { -- at the start of a declaration
  if (word_is(line, start, end, "module") || word_is(line, start, end, "import")) {
    return only_blanks_before(ctx, start) && module_name_follows(ctx, end, line[start] == 'i')
               ? EHighlightToken_Keyword
               : -1;
  }
  if (word_is(line, start, end, "as")) {
    return import_word_at(ctx, start) ? EHighlightToken_Keyword : -1;
  }
  if (word_is(line, start, end, "public") || word_is(line, start, end, "private")) {
    return export_level_at(ctx, start) ? EHighlightToken_Keyword : -1;
  }
  // `alias T f(params) = target;`: a declaration's first word (after `export
  // [public | private]`), a type after it; a name anywhere else
  if (word_is(line, start, end, "alias")) {
    return is_ident_start(next) && alias_word_at(ctx, start) ? EHighlightToken_Keyword : -1;
  }
  if (word_is(line, start, end, "export")) {
    return export_word_at(ctx, start) ? EHighlightToken_Keyword : -1;
  }
  return -1;
}

// A word after a yasc `error`: the name in error.Name, the set's name in
// `error Set`, or a member of the set being declared
static int yasc_error_word_token(HighlightContext* ctx, int start, int end) {
  if (ctx->lang_state & C_STATE_ERROR_SET) {
    return EHighlightToken_Keyword2;
  }
  if (start > 0 && ctx->line[start - 1] == '.' && ctx->line[start] >= 'A' && ctx->line[start] <= 'Z' &&
      error_keyword_before(ctx, start, '.')) {
    return EHighlightToken_Keyword2;
  }
  if (error_keyword_before(ctx, start, ' ')) {
    const int next_at = skip_blanks(ctx, end);
    if (next_at < ctx->len && ctx->line[next_at] == '{') {
      ctx->lang_state |= C_STATE_ERROR_SET;  // the set's members follow
      return EHighlightToken_Type;
    }
    if (next_at == ctx->len) {
      ctx->lang_state |= C_STATE_ERROR_NAME;  // the set's '{' may start the next line
      return EHighlightToken_Type;
    }
    if (is_ident_start(ctx->line[next_at]) || ctx->line[next_at] == '*') {
      return EHighlightToken_Type;
    }
  }
  return -1;
}

// `!T`: a `!` before a type is an error union (no expression puts one there):
// `!int`, `!struct s * owned`, or `!name name(` -- a function returning
// `!typedef_t`
static bool is_error_union_bang(const HighlightContext* ctx, int i) {
  static const char* type_words[] = {"struct", "union", "enum", "const", "volatile", NULL};
  int w = skip_blanks(ctx, i + 1);
  if (w == ctx->len || !is_ident_start(ctx->line[w])) {
    return false;
  }
  int e = word_end(ctx, w);
  if (is_token(types, &ctx->line[w], e - w) || is_token(type_words, &ctx->line[w], e - w)) {
    return true;
  }
  if (word_is(ctx->line, w, e, "sizeof") || word_is(ctx->line, w, e, "defined") ||
      word_is(ctx->line, w, e, "return")) {
    return false;
  }
  // name, then '*' and pointer qualifiers, then blanks, a name and '('
  int j = e;
  for (;;) {
    const int k = skip_blanks(ctx, j);
    if (k < ctx->len && ctx->line[k] == '*') {
      j = k + 1;
      continue;
    }
    if (k < ctx->len && is_ident_start(ctx->line[k])) {
      const int ke = word_end(ctx, k);
      const int open = skip_blanks(ctx, ke);
      if (open < ctx->len && ctx->line[open] == '(' && is_qualifier_with_list(ctx->line, k, ke)) {
        const int le = list_end(ctx, open);
        if (le > 0) {
          j = le;
          continue;
        }
      }
      if (is_qualifier_after_star(ctx->line, k, ke)) {
        j = ke;
        continue;
      }
    }
    break;
  }
  const int name = skip_blanks(ctx, j);
  if (name == j && (j == e || ctx->line[j - 1] != '*')) {
    return false;  // no blank between the type and the name
  }
  if (name == ctx->len || !is_ident_start(ctx->line[name])) {
    return false;
  }
  const int paren = skip_blanks(ctx, word_end(ctx, name));
  return paren < ctx->len && ctx->line[paren] == '(';
}

// `[]T`, `[:0]T`, `[][]T`: a slice prefix goes before the type, as `!T`. The
// end of the brackets, or -1. A '[' after a name, ')', ']' or a quote indexes
// (`int a[] __attribute__((x))`), except after a storage-class word
// (`static []const char s`); a type name must follow.
static int slice_type_end(const HighlightContext* ctx, int i) {
  static const char* storage_words[] = {"static", "extern", "register", "typedef", "inline",
                                        "auto", "constexpr", "_Thread_local", "thread_local",
                                        NULL};
  const char* line = ctx->line;
  const int prev = skip_blanks_back(ctx, i);
  if (prev >= 0 && (is_ident_char(line[prev]) || strchr(")]\"'", line[prev]) != NULL)) {
    int stop = 0;
    const int w = word_before(ctx, i, &stop);
    if (w < 0 || !is_token(storage_words, &line[w], stop - w)) {
      return -1;
    }
  }
  int end = -1;
  int j = i;
  while (j < ctx->len && line[j] == '[') {
    int k = skip_blanks(ctx, j + 1);
    if (k < ctx->len && line[k] == ':') {
      k = skip_blanks(ctx, k + 1);
      if (k >= ctx->len || line[k] != '0') {
        break;
      }
      k = skip_blanks(ctx, k + 1);
    }
    if (k >= ctx->len || line[k] != ']') {
      break;
    }
    end = k + 1;
    j = skip_blanks(ctx, end);
  }
  if (end < 0 || j >= ctx->len || !is_ident_start(line[j])) {
    return -1;
  }
  return end;
}

// tcc's '@' words (any C file), the '@' against the name. Builtins take a
// '(': @min( @max( @bswap( @src( @assert( @discard(. Declaration words: @noreturn,
// @unimplemented and @deprecated (a ("message") may follow), and @discard
// without a '(' (the result may be dropped). The end of the name, or -1
static int at_builtin_end(const HighlightContext* ctx, int i) {
  if (ctx->line[i] != '@') {
    return -1;
  }
  const int end = word_end(ctx, i + 1);
  const char* line = ctx->line;
  if (word_is(line, i + 1, end, "noreturn") || word_is(line, i + 1, end, "unimplemented") ||
      word_is(line, i + 1, end, "deprecated") || word_is(line, i + 1, end, "discard")) {
    return end;
  }
  if (!word_is(line, i + 1, end, "min") && !word_is(line, i + 1, end, "max") &&
      !word_is(line, i + 1, end, "bswap") && !word_is(line, i + 1, end, "src") &&
      !word_is(line, i + 1, end, "assert")) {
    return -1;
  }
  const int paren = skip_blanks(ctx, end);
  return paren < ctx->len && ctx->line[paren] == '(' ? end : -1;
}

static void mark(HighlightContext* ctx, int start, int end, int token) {
  for (int j = start; j < end; ++j) {
    ctx->tokens[j] = (char)token;
  }
}

static bool highlight_token(HighlightContext* ctx, int token_start, int i) {
  const int n = i - token_start;
  int token = -1;
  if (is_token(yasc_keywords, &ctx->line[token_start], n)) {
    token = yasc_word_token(ctx, token_start, i);
  }
  if (token < 0 && in_cast_list(ctx, token_start, i)) {
    token = EHighlightToken_Keyword;
  }
  if (token < 0) {
    token = yasc_error_word_token(ctx, token_start, i);
  }
  if (token < 0 && is_token(keywords_1, &ctx->line[token_start], n)) {
    token = EHighlightToken_Keyword;
  }
  if (token < 0 && is_token(keywords_2, &ctx->line[token_start], n)) {
    token = EHighlightToken_Keyword2;
  }
  if (token < 0 && is_token(types, &ctx->line[token_start], n)) {
    token = EHighlightToken_Type;
  }
  if (token < 0) {
    return false;
  }
  if (token == EHighlightToken_Keyword && token_start > 0 && ctx->line[token_start - 1] == '?' &&
      word_is(ctx->line, token_start, i, "out")) {
    --token_start;  // `?out` is one word
  }
  mark(ctx, token_start, i, token);
  return true;
}

// A number from its first digit: 0x1F, 10u, 1.5e-3f, 0b101 (one pp-number)
static int number_end(const HighlightContext* ctx, int i) {
  ++i;
  while (i < ctx->len) {
    const char c = ctx->line[i];
    const char prev = ctx->line[i - 1];
    if (is_ident_char(c) || c == '.' || (c == '\'' && i + 1 < ctx->len && is_ident_char(ctx->line[i + 1]))) {
      ++i;
    } else if ((c == '+' || c == '-') && (prev == 'e' || prev == 'E' || prev == 'p' || prev == 'P')) {
      ++i;
    } else {
      break;
    }
  }
  return i;
}

static void c_highlight(HighlightContext* ctx) {
  if (!ctx || !ctx->line || !ctx->tokens) {
    return;
  }

  int preprocessor_started = 0;
  int include_started = 0;
  int escape_sequence_started = 0;

  bool in_string = ctx->in_string;
  bool in_comment = ctx->in_multiline_comment;
  char string_char = ctx->string_char;

  int token_start = -1;

  // `error Set` ended the line above: a '{' opening this one opens the set
  if (ctx->lang_state & C_STATE_ERROR_NAME) {
    ctx->lang_state &= ~C_STATE_ERROR_NAME;
    const int first = skip_blanks(ctx, 0);
    if (!in_comment && !in_string && first < ctx->len && ctx->line[first] == '{') {
      ctx->lang_state |= C_STATE_ERROR_SET;
    }
  }

  for (int i = 0; i < ctx->len; ++i) {
    if (in_comment) {
      if (ctx->line[i] == '/' && i > 0 && ctx->line[i - 1] == '*') {
        in_comment = false;
        ctx->in_multiline_comment = false;
      }
      ctx->tokens[i] = (char)EHighlightToken_Comment;
    } else if (in_string) {
      ctx->tokens[i] = (char)EHighlightToken_String;
      if (ctx->line[i] == '\\') {
        ctx->tokens[i] = (char)EHighlightToken_Digit;
        escape_sequence_started = 1;
      } else if (escape_sequence_started) {
        escape_sequence_started = 0;
        ctx->tokens[i] = (char)EHighlightToken_Digit;
      } else if (ctx->line[i] == string_char) {
        in_string = false;
        ctx->in_string = false;
        ctx->string_char = 0;
      }
    } else if (include_started) {
      if (strspn(&ctx->line[i], include_symbols) != 0) {
        ++include_started;
      }
      if (include_started == 3) {
        include_started = 0;
      }
      ctx->tokens[i] = (char)EHighlightToken_String;
    } else if (preprocessor_started) {
      if (strchr(whitespace_symbols, ctx->line[i]) != NULL) {
        ctx->tokens[i] = (char)EHighlightToken_Normal;
        if (strstr(&ctx->line[preprocessor_started], "include") ==
            &ctx->line[preprocessor_started]) {
          include_started = 1;
        }
        preprocessor_started = 0;
      } else {
        ctx->tokens[i] = (char)EHighlightToken_Preprocessor;
      }
    } else if (strchr(string_symbols, ctx->line[i]) != NULL) {
      string_char = ctx->line[i];
      in_string = true;
      ctx->in_string = true;
      ctx->string_char = string_char;
      ctx->tokens[i] = (char)EHighlightToken_String;
    } else if (ctx->line[i] == '#') {
      preprocessor_started = i + 1;
      ctx->tokens[i] = (char)EHighlightToken_Preprocessor;
    } else if (ctx->line[i] == '/') {
      if (i > 0) {
        if (ctx->line[i - 1] == '/') {
          // Single-line comment - mark rest of line
          for (int j = i - 1; j < ctx->len; ++j) {
            ctx->tokens[j] = (char)EHighlightToken_Comment;
          }
          break;  // Done with this line
        } else if (ctx->line[i - 1] == '*') {
          ctx->tokens[i] = (char)EHighlightToken_Comment;
          ctx->tokens[i - 1] = (char)EHighlightToken_Comment;
          ctx->in_multiline_comment = false;
          in_comment = false;
        } else {
          ctx->tokens[i] = (char)EHighlightToken_Symbol;
        }
      } else {
        ctx->tokens[i] = (char)EHighlightToken_Symbol;
      }
    } else if (ctx->line[i] == '*') {
      if (i > 0 && ctx->line[i - 1] == '/') {
        ctx->tokens[i] = (char)EHighlightToken_Comment;
        ctx->tokens[i - 1] = (char)EHighlightToken_Comment;
        in_comment = true;
        ctx->in_multiline_comment = true;
      } else {
        if (token_start != -1) {
          highlight_token(ctx, token_start, i);
          token_start = -1;
        }
        ctx->tokens[i] = (char)EHighlightToken_Symbol2;
      }
    } else if (ctx->line[i] == '\\') {
      ctx->tokens[i] = (char)EHighlightToken_Digit;
    } else {
      // Default to Normal
      ctx->tokens[i] = (char)EHighlightToken_Normal;

      if ((ctx->line[i] >= 'A' && ctx->line[i] <= 'Z') ||
          (ctx->line[i] >= 'a' && ctx->line[i] <= 'z') || (ctx->line[i] == '_') ||
          (ctx->line[i] >= '0' && ctx->line[i] <= '9')) {
        // Token character
        if (token_start == -1) {
          // Start of new token
          if (ctx->line[i] >= '0' && ctx->line[i] <= '9') {
            const int end = number_end(ctx, i);
            mark(ctx, i, end, EHighlightToken_Digit);
            i = end - 1;
            continue;
          }
          token_start = i;
        }
      } else if (token_start != -1) {
        // End of token
        highlight_token(ctx, token_start, i);
        token_start = -1;
      }

      if (token_start == -1) {
        const int at_end = at_builtin_end(ctx, i);
        if (at_end > 0) {
          mark(ctx, i, at_end, EHighlightToken_Keyword);
          i = at_end - 1;
          continue;
        }
        const int slice_end = ctx->line[i] == '[' ? slice_type_end(ctx, i) : -1;
        if (slice_end > 0) {
          mark(ctx, i, slice_end, EHighlightToken_Type);
          i = slice_end - 1;
          continue;
        }
        if (ctx->line[i] == '}') {
          ctx->lang_state &= ~C_STATE_ERROR_SET;
        }
        if (ctx->line[i] == '!' && is_error_union_bang(ctx, i)) {
          ctx->tokens[i] = (char)EHighlightToken_Type;
        } else if (strchr(symbols, ctx->line[i]) != NULL) {
          ctx->tokens[i] = (char)EHighlightToken_Symbol;
        } else if (strchr(symbols2, ctx->line[i]) != NULL) {
          ctx->tokens[i] = (char)EHighlightToken_Symbol2;
        }
      }
    }
  }

  // Handle token at end of line
  if (token_start != -1) {
    highlight_token(ctx, token_start, ctx->len);
  }

  // Propagate multiline states back to context
  ctx->in_multiline_comment = in_comment;
  ctx->in_string = in_string;
  ctx->string_char = string_char;
}

static const Highlighter c_highlighter = {
  .name = "c",
  .highlight_line = c_highlight,
};

static const char** completion_words[] = {keywords_1, types, keywords_2,
                                          yasc_keywords, NULL};

const Filetype g_filetype_c = {
  .name = "c",
  .extensions = c_extensions,
  .shebangs = NULL,  // C doesn't use shebangs
  .highlighter = &c_highlighter,
  .completion_words = completion_words,
};
