#include "ccat.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- keyword tables ---------- */

static const char *const c_kw[] = {
    "auto", "break", "case", "const", "continue", "default", "do", "else", "enum",
    "extern", "for", "goto", "if", "inline", "register", "restrict", "return",
    "sizeof", "static", "struct", "switch", "typedef", "union", "volatile", "while",
    "_Alignas", "_Alignof", "_Atomic", "_Generic", "_Noreturn", "_Static_assert",
    "_Thread_local", NULL
};
static const char *const c_ty[] = {
    "void", "char", "short", "int", "long", "float", "double", "signed", "unsigned",
    "_Bool", "bool", "size_t", "ssize_t", "ptrdiff_t", "intptr_t", "uintptr_t",
    "int8_t", "int16_t", "int32_t", "int64_t", "uint8_t", "uint16_t", "uint32_t",
    "uint64_t", "FILE", "wchar_t", "time_t", "off_t", NULL
};
static const char *const c_co[] = {"NULL", "true", "false", "EOF", NULL};

static const char *const cpp_kw[] = {
    "alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor", "break",
    "case", "catch", "class", "compl", "concept", "const", "const_cast", "consteval",
    "constexpr", "constinit", "continue", "co_await", "co_return", "co_yield",
    "decltype", "default", "delete", "do", "dynamic_cast", "else", "enum", "explicit",
    "export", "extern", "final", "for", "friend", "goto", "if", "inline", "mutable",
    "namespace", "new", "noexcept", "not", "not_eq", "operator", "or", "or_eq",
    "override", "private", "protected", "public", "register", "reinterpret_cast",
    "requires", "restrict", "return", "sizeof", "static", "static_assert",
    "static_cast", "struct", "switch", "template", "this", "thread_local", "throw",
    "try", "typedef", "typeid", "typename", "union", "using", "virtual", "volatile",
    "while", "xor", "xor_eq", NULL
};
static const char *const cpp_ty[] = {
    "void", "char", "short", "int", "long", "float", "double", "signed", "unsigned",
    "bool", "wchar_t", "char8_t", "char16_t", "char32_t", "size_t", "ssize_t",
    "ptrdiff_t", "intptr_t", "uintptr_t", "int8_t", "int16_t", "int32_t", "int64_t",
    "uint8_t", "uint16_t", "uint32_t", "uint64_t", "string", "wstring", "vector",
    "map", "unordered_map", "set", "unordered_set", "pair", "tuple", "unique_ptr",
    "shared_ptr", "weak_ptr", "optional", "variant", "string_view", "ostream",
    "istream", "cout", "cin", "cerr", "endl", "FILE", NULL
};
static const char *const cpp_co[] = {"NULL", "nullptr", "true", "false", NULL};

static const char *const py_kw[] = {
    "and", "as", "assert", "async", "await", "break", "class", "continue", "def",
    "del", "elif", "else", "except", "finally", "for", "from", "global", "if",
    "import", "in", "is", "lambda", "nonlocal", "not", "or", "pass", "raise",
    "return", "try", "while", "with", "yield", "match", "case", NULL
};
static const char *const py_ty[] = {
    "int", "float", "complex", "str", "bytes", "bytearray", "bool", "list", "tuple",
    "dict", "set", "frozenset", "object", "type", "range", "print", "len", "open",
    "input", "isinstance", "issubclass", "enumerate", "zip", "map", "filter", "sum",
    "min", "max", "abs", "sorted", "reversed", "iter", "next", "super", "property",
    "staticmethod", "classmethod", "Exception", "ValueError", "TypeError", "KeyError",
    "IndexError", "RuntimeError", "OSError", "FileNotFoundError", "NoneType", "self",
    "cls", NULL
};
static const char *const py_co[] = {
    "True", "False", "None", "NotImplemented", "Ellipsis", "__name__", "__main__", NULL
};

static const char *const js_kw[] = {
    "async", "await", "break", "case", "catch", "class", "const", "continue",
    "debugger", "default", "delete", "do", "else", "export", "extends", "finally",
    "for", "function", "if", "import", "in", "instanceof", "let", "new", "of",
    "return", "static", "super", "switch", "this", "throw", "try", "typeof", "var",
    "void", "while", "with", "yield", NULL
};
static const char *const js_ty[] = {
    "Array", "Object", "String", "Number", "Boolean", "Symbol", "BigInt", "Promise",
    "Map", "Set", "WeakMap", "WeakSet", "RegExp", "Date", "Error", "TypeError",
    "JSON", "Math", "console", "document", "window", "globalThis", "process",
    "Buffer", "module", "require", "exports", "__dirname", "__filename", "setTimeout",
    "setInterval", "clearTimeout", "clearInterval", "parseInt", "parseFloat", "isNaN",
    "isFinite", NULL
};
static const char *const js_co[] = {
    "true", "false", "null", "undefined", "NaN", "Infinity", NULL
};

static const char *const ts_kw[] = {
    "abstract", "as", "asserts", "async", "await", "break", "case", "catch", "class",
    "const", "continue", "debugger", "declare", "default", "delete", "do", "else",
    "enum", "export", "extends", "finally", "for", "from", "function", "get", "if",
    "implements", "import", "in", "infer", "instanceof", "interface", "is", "keyof",
    "let", "module", "namespace", "new", "of", "override", "private", "protected",
    "public", "readonly", "return", "satisfies", "set", "static", "super", "switch",
    "this", "throw", "try", "type", "typeof", "unique", "unknown", "using", "var",
    "void", "while", "with", "yield", NULL
};
static const char *const ts_ty[] = {
    "any", "number", "string", "boolean", "void", "object", "symbol", "bigint",
    "never", "unknown", "Array", "Object", "String", "Number", "Boolean", "Symbol",
    "BigInt", "Promise", "Map", "Set", "RegExp", "Date", "Error", "Record", "Partial",
    "Required", "Readonly", "Pick", "Omit", "Exclude", "Extract", "NonNullable",
    "ReturnType", "Parameters", "Awaited", "JSON", "Math", "console", "process",
    NULL
};
static const char *const ts_co[] = {
    "true", "false", "null", "undefined", "NaN", "Infinity", NULL
};

static const char *const rs_kw[] = {
    "as", "async", "await", "break", "const", "continue", "crate", "dyn", "else",
    "enum", "extern", "fn", "for", "if", "impl", "in", "let", "loop", "match", "mod",
    "move", "mut", "pub", "ref", "return", "self", "Self", "static", "struct",
    "super", "trait", "type", "unsafe", "use", "where", "while", "abstract",
    "become", "box", "do", "final", "macro", "override", "priv", "try", "typeof",
    "unsized", "virtual", "yield", NULL
};
static const char *const rs_ty[] = {
    "bool", "char", "str", "String", "i8", "i16", "i32", "i64", "i128", "isize",
    "u8", "u16", "u32", "u64", "u128", "usize", "f32", "f64", "Vec", "Option",
    "Result", "Box", "Rc", "Arc", "Cell", "RefCell", "HashMap", "HashSet",
    "BTreeMap", "VecDeque", "Path", "PathBuf", "Cow", "Pin", "Future", "Iterator",
    "Copy", "Clone", "Debug", "Display", "Default", "Send", "Sync", "Sized", NULL
};
static const char *const rs_co[] = {
    "true", "false", "None", "Some", "Ok", "Err", NULL
};

static const char *const go_kw[] = {
    "break", "case", "chan", "const", "continue", "default", "defer", "else",
    "fallthrough", "for", "func", "go", "goto", "if", "import", "interface", "map",
    "package", "range", "return", "select", "struct", "switch", "type", "var", NULL
};
static const char *const go_ty[] = {
    "bool", "byte", "complex64", "complex128", "error", "float32", "float64", "int",
    "int8", "int16", "int32", "int64", "rune", "string", "uint", "uint8", "uint16",
    "uint32", "uint64", "uintptr", "any", "comparable", "append", "cap", "close",
    "copy", "delete", "len", "make", "new", "panic", "recover", "print", "println",
    NULL
};
static const char *const go_co[] = {"true", "false", "nil", "iota", NULL};

static const char *const sh_kw[] = {
    "if", "then", "else", "elif", "fi", "for", "while", "until", "do", "done",
    "case", "esac", "in", "function", "select", "time", "coproc", "break",
    "continue", "return", NULL
};
static const char *const sh_ty[] = {
    "echo", "printf", "read", "cd", "pwd", "export", "local", "declare", "typeset",
    "readonly", "set", "unset", "shift", "source", "alias", "unalias", "eval",
    "exec", "exit", "test", "trap", "umask", "wait", "kill", "jobs", "bg", "fg",
    "command", "builtin", "type", "hash", "getopts", "let", "mapfile", "readarray",
    NULL
};
static const char *const sh_co[] = {"true", "false", NULL};

static const char *const java_kw[] = {
    "abstract", "assert", "break", "case", "catch", "class", "const", "continue",
    "default", "do", "else", "enum", "extends", "final", "finally", "for", "goto",
    "if", "implements", "import", "instanceof", "interface", "native", "new",
    "package", "private", "protected", "public", "return", "static", "strictfp",
    "super", "switch", "synchronized", "this", "throw", "throws", "transient",
    "try", "volatile", "while", "var", "record", "sealed", "permits", "yield", NULL
};
static const char *const java_ty[] = {
    "boolean", "byte", "char", "short", "int", "long", "float", "double", "void",
    "String", "Object", "Integer", "Long", "Double", "Float", "Boolean", "Character",
    "Byte", "Short", "List", "ArrayList", "Map", "HashMap", "Set", "HashSet",
    "Optional", "Stream", "System", "Math", "Arrays", "Collections", "StringBuilder",
    "Exception", "RuntimeException", "Thread", NULL
};
static const char *const java_co[] = {"true", "false", "null", NULL};

static const char *const rb_kw[] = {
    "alias", "and", "begin", "break", "case", "class", "def", "defined?", "do",
    "else", "elsif", "end", "ensure", "for", "if", "in", "module", "next", "not",
    "or", "redo", "rescue", "retry", "return", "self", "super", "then", "undef",
    "unless", "until", "when", "while", "yield", "require", "require_relative",
    "include", "extend", "attr_reader", "attr_writer", "attr_accessor", NULL
};
static const char *const rb_ty[] = {
    "String", "Integer", "Float", "Array", "Hash", "Symbol", "Proc", "Lambda",
    "Object", "Class", "Module", "NilClass", "TrueClass", "FalseClass", "Range",
    "Regexp", "Time", "File", "IO", "Kernel", "Struct", NULL
};
static const char *const rb_co[] = {"true", "false", "nil", NULL};

static const char *const yaml_co[] = {
    "true", "false", "null", "yes", "no", "on", "off", "~", NULL
};

static const char *const toml_co[] = {"true", "false", NULL};

static const char *const mk_kw[] = {
    "include", "-include", "sinclude", "define", "endef", "ifeq", "ifneq", "ifdef",
    "ifndef", "else", "endif", "override", "export", "unexport", "vpath", NULL
};

static const char *const sql_kw[] = {
    "select", "from", "where", "insert", "into", "values", "update", "set", "delete",
    "create", "table", "drop", "alter", "add", "index", "view", "join", "inner",
    "left", "right", "full", "outer", "on", "and", "or", "not", "null", "is", "in",
    "like", "between", "order", "by", "group", "having", "limit", "offset", "union",
    "all", "distinct", "as", "case", "when", "then", "else", "end", "begin",
    "commit", "rollback", "primary", "key", "foreign", "references", "default",
    "unique", "check", "constraint", "if", "exists", "asc", "desc", NULL
};
static const char *const sql_ty[] = {
    "int", "integer", "bigint", "smallint", "varchar", "char", "text", "date",
    "timestamp", "boolean", "decimal", "numeric", "real", "float", "double",
    "serial", "uuid", "json", "jsonb", "blob", NULL
};
static const char *const sql_co[] = {"true", "false", "null", NULL};
static const char *const json_co[] = {"true", "false", "null", NULL};

/* ---------- language registry ---------- */

static LangDef langs[] = {
    {
        .name = "c", .mode = LM_GENERIC,
        .exts = {"c", "h", NULL},
        .line_comment = "//", .block_start = "/*", .block_end = "*/",
        .keywords = c_kw, .types = c_ty, .constants = c_co,
        .hash_preproc = true,
    },
    {
        .name = "cpp", .mode = LM_GENERIC,
        .exts = {"cpp", "cc", "cxx", "c++", "hpp", "hh", "hxx", "h++", NULL},
        .line_comment = "//", .block_start = "/*", .block_end = "*/",
        .keywords = cpp_kw, .types = cpp_ty, .constants = cpp_co,
        .hash_preproc = true,
    },
    {
        .name = "python", .mode = LM_GENERIC,
        .exts = {"py", "pyw", "pyi", NULL},
        .shebangs = {"python", NULL},
        .line_comment = "#",
        .keywords = py_kw, .types = py_ty, .constants = py_co,
        .triple_quotes = true,
    },
    {
        .name = "javascript", .mode = LM_GENERIC,
        .exts = {"js", "mjs", "cjs", "jsx", NULL},
        .shebangs = {"node", "deno", "bun", NULL},
        .line_comment = "//", .block_start = "/*", .block_end = "*/",
        .keywords = js_kw, .types = js_ty, .constants = js_co,
        .backtick_string = true,
    },
    {
        .name = "typescript", .mode = LM_GENERIC,
        .exts = {"ts", "tsx", "mts", "cts", NULL},
        .line_comment = "//", .block_start = "/*", .block_end = "*/",
        .keywords = ts_kw, .types = ts_ty, .constants = ts_co,
        .backtick_string = true,
    },
    {
        .name = "json", .mode = LM_GENERIC,
        .exts = {"json", "jsonc", NULL},
        .line_comment = "//", .block_start = "/*", .block_end = "*/",
        .constants = json_co,
        .double_quotes_only = true,
    },
    {
        .name = "rust", .mode = LM_GENERIC,
        .exts = {"rs", NULL},
        .line_comment = "//", .block_start = "/*", .block_end = "*/",
        .keywords = rs_kw, .types = rs_ty, .constants = rs_co,
        .nested_block = true, .rust_lifetime = true,
    },
    {
        .name = "go", .mode = LM_GENERIC,
        .exts = {"go", NULL},
        .line_comment = "//", .block_start = "/*", .block_end = "*/",
        .keywords = go_kw, .types = go_ty, .constants = go_co,
        .backtick_string = true, .backtick_raw = true,
    },
    {
        .name = "shell", .mode = LM_GENERIC,
        .exts = {"sh", "bash", "zsh", "ksh", NULL},
        .files = {".bashrc", ".zshrc", ".profile", ".bash_profile", ".zprofile", NULL},
        .shebangs = {"bash", "zsh", "ksh", "dash", "sh", NULL},
        .line_comment = "#",
        .keywords = sh_kw, .types = sh_ty, .constants = sh_co,
        .backtick_string = true, .single_raw = true, .multiline_quotes = true,
        .dollar_var = true,
    },
    {
        .name = "java", .mode = LM_GENERIC,
        .exts = {"java", NULL},
        .line_comment = "//", .block_start = "/*", .block_end = "*/",
        .keywords = java_kw, .types = java_ty, .constants = java_co,
    },
    {
        .name = "ruby", .mode = LM_GENERIC,
        .exts = {"rb", "rake", "gemspec", NULL},
        .files = {"Rakefile", "Gemfile", NULL},
        .shebangs = {"ruby", NULL},
        .line_comment = "#",
        .keywords = rb_kw, .types = rb_ty, .constants = rb_co,
        .single_raw = true, .multiline_quotes = true,
    },
    {
        .name = "html", .mode = LM_MARKUP,
        .exts = {"html", "htm", "xml", "svg", "xhtml", NULL},
        .block_start = "<!--", .block_end = "-->",
    },
    {
        .name = "css", .mode = LM_GENERIC,
        .exts = {"css", "scss", "less", NULL},
        .block_start = "/*", .block_end = "*/",
        .css = true,
    },
    {
        .name = "yaml", .mode = LM_GENERIC,
        .exts = {"yaml", "yml", NULL},
        .line_comment = "#",
        .constants = yaml_co,
        .yaml_key = true,
    },
    {
        .name = "toml", .mode = LM_GENERIC,
        .exts = {"toml", NULL},
        .line_comment = "#",
        .constants = toml_co,
        .toml_key = true,
    },
    {
        .name = "makefile", .mode = LM_GENERIC,
        .exts = {"mk", "mak", NULL},
        .files = {"Makefile", "makefile", "GNUmakefile", "BSDmakefile", NULL},
        .line_comment = "#",
        .keywords = mk_kw,
        .dollar_var = true, .make = true,
    },
    {
        .name = "markdown", .mode = LM_MARKDOWN,
        .exts = {"md", "markdown", "mkd", NULL},
    },
    {
        .name = "sql", .mode = LM_GENERIC,
        .exts = {"sql", NULL},
        .line_comment = "--", .block_start = "/*", .block_end = "*/",
        .keywords = sql_kw, .types = sql_ty, .constants = sql_co,
        .ci_keywords = true,
    },
};

#define NLANG ((int)(sizeof langs / sizeof langs[0]))

const LangDef *lang_by_name(const char *name) {
    if (!name) return NULL;
    if (strcmp(name, "none") == 0 || strcmp(name, "plain") == 0 || strcmp(name, "text") == 0) return NULL;
    if (strcmp(name, "js") == 0) name = "javascript";
    else if (strcmp(name, "ts") == 0) name = "typescript";
    else if (strcmp(name, "py") == 0) name = "python";
    else if (strcmp(name, "rb") == 0) name = "ruby";
    else if (strcmp(name, "rs") == 0) name = "rust";
    else if (strcmp(name, "yml") == 0) name = "yaml";
    else if (strcmp(name, "md") == 0) name = "markdown";
    else if (strcmp(name, "sh") == 0) name = "shell";
    else if (strcmp(name, "xml") == 0) name = "html";
    else if (strcmp(name, "c++") == 0) name = "cpp";
    else if (strcmp(name, "make") == 0) name = "makefile";
    for (int i = 0; i < NLANG; i++) {
        if (strcmp(langs[i].name, name) == 0) return &langs[i];
    }
    return NULL;
}

static bool ascii_ieq(const char *a, const char *b) {
    for (;; a++, b++) {
        unsigned char ca = (unsigned char)*a;
        unsigned char cb = (unsigned char)*b;
        if (ca >= 'A' && ca <= 'Z') ca = (unsigned char)(ca + 32);
        if (cb >= 'A' && cb <= 'Z') cb = (unsigned char)(cb + 32);
        if (ca != cb) return false;
        if (ca == 0) return true;
    }
}

const LangDef *lang_by_filename(const char *path) {
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;

    for (int i = 0; i < NLANG; i++) {
        for (int j = 0; langs[i].files[j]; j++) {
            if (ascii_ieq(base, langs[i].files[j])) return &langs[i];
        }
    }

    const char *dot = strrchr(base, '.');
    if (dot && dot != base) {
        const char *ext = dot + 1;
        for (int i = 0; i < NLANG; i++) {
            for (int j = 0; langs[i].exts[j]; j++) {
                if (ascii_ieq(ext, langs[i].exts[j])) return &langs[i];
            }
        }
    }
    return NULL;
}

static bool shebang_match(const char *line, size_t len, const char *name) {
    size_t n = strlen(name);
    if (n == 0 || n > len) return false;
    for (size_t i = 0; i + n <= len; i++) {
        if (memcmp(line + i, name, n) != 0) continue;
        char prev = i ? line[i - 1] : '\0';
        char next = (i + n < len) ? line[i + n] : '\0';
        bool prev_ok = (i == 0 || prev == '/' || prev == ' ' || prev == '\t' || prev == '!');
        bool next_ok = (next == '\0' || next == ' ' || next == '\t' || next == '\r' ||
                        next == '\n' || (next >= '0' && next <= '9') || next == '.');
        if (prev_ok && next_ok) return true;
    }
    return false;
}

const LangDef *lang_by_shebang(const char *line, size_t len) {
    if (len < 2 || line[0] != '#' || line[1] != '!') return NULL;
    for (int i = 0; i < NLANG; i++) {
        for (int j = 0; langs[i].shebangs[j]; j++) {
            if (shebang_match(line, len, langs[i].shebangs[j])) return &langs[i];
        }
    }
    return NULL;
}

/* ---------- keyword hash (built lazily, per language) ---------- */

static void kw_insert(LangDef *L, const char *w, TokenKind k) {
    size_t cap = L->kw_cap;
    size_t wlen = strlen(w);
    unsigned char first = (unsigned char)w[0];
    unsigned char last = (unsigned char)w[wlen - 1];
    uint32_t sig = kw_hash(first, last, wlen);
    uint32_t h = sig & (uint32_t)(cap - 1);
    while (L->kw[h].word) {
        if (strcmp(L->kw[h].word, w) == 0) return;
        h = (h + 1) & (uint32_t)(cap - 1);
    }
    L->kw[h].word = w;
    L->kw[h].len = (uint16_t)wlen;
    L->kw[h].kind = (uint8_t)k;
    uint32_t i1 = kw_idx1(sig);
    uint32_t i2 = kw_idx2(sig);
    L->kw_filter[i1 >> 6] |= 1ull << (i1 & 63);
    L->kw_filter[4 + (i2 >> 6)] |= 1ull << (i2 & 63);
}

static void kw_build(LangDef *L) {
    size_t total = 0;
    if (L->keywords) for (const char *const *p = L->keywords; *p; p++) total++;
    if (L->types) for (const char *const *p = L->types; *p; p++) total++;
    if (L->constants) for (const char *const *p = L->constants; *p; p++) total++;
    if (total == 0) return;

    size_t cap = 16;
    while (cap < total * 4 + 4) cap <<= 1;
    L->kw = calloc(cap, sizeof(KwSlot));
    if (!L->kw) return;
    L->kw_cap = cap;

    if (L->keywords) for (const char *const *p = L->keywords; *p; p++) kw_insert(L, *p, TOK_KEYWORD);
    if (L->types) for (const char *const *p = L->types; *p; p++) kw_insert(L, *p, TOK_TYPE);
    if (L->constants) for (const char *const *p = L->constants; *p; p++) kw_insert(L, *p, TOK_CONSTANT);
}

void lang_kw_init(const LangDef *lang) {
    LangDef *L = (LangDef *)lang;
    if (!L->kw && (L->keywords || L->types || L->constants)) kw_build(L);
}

void lang_list(void) {
    for (int i = 0; i < NLANG; i++) {
        printf("%-12s", langs[i].name);
        bool first = true;
        for (int j = 0; langs[i].exts[j]; j++) {
            printf("%s%s", first ? " " : ", ", langs[i].exts[j]);
            first = false;
        }
        for (int j = 0; langs[i].files[j]; j++) {
            printf("%s%s", first ? " " : ", ", langs[i].files[j]);
            first = false;
        }
        printf("\n");
    }
}
