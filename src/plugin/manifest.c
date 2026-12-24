/* manifest.c: plugin.toml (docs/plugins.md 4.5), the load order (2.5) and the plugins' config files. No
 * dependency: a TOML subset of `key = value` lines, where a value is a basic string ("..." with \" \\ \n
 * \t escapes), an integer, or an array of strings (which may span lines); `#` comments and blank lines.
 * In plugin.toml, tables and other value types are errors, because a manifest that uses them was written
 * for a later host. A config file (bh_config_parse) also has `[table]` headers, floats and booleans, and
 * no arrays. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"

typedef struct {
    const char *p;
    int line;
    char *err;
    unsigned int errcap;
    const char *file; /* for messages */
} parser;

static int fail(parser *ps, const char *what) {
    snprintf(ps->err, ps->errcap, "%s line %d: %s", ps->file, ps->line, what);
    return -1;
}

/* Skips spaces, tabs, comments and (if nl) newlines. */
static void skip(parser *ps, int nl) {
    for (;;) {
        if (*ps->p == ' ' || *ps->p == '\t' || *ps->p == '\r') {
            ps->p++;
        } else if (*ps->p == '#') {
            while (*ps->p != '\0' && *ps->p != '\n') ps->p++;
        } else if (nl && *ps->p == '\n') {
            ps->p++;
            ps->line++;
        } else {
            return;
        }
    }
}

static int parse_string(parser *ps, char *out, unsigned int cap) {
    unsigned int n = 0;
    if (*ps->p != '"') return fail(ps, "expected a \"string\"");
    ps->p++;
    while (*ps->p != '"') {
        char c = *ps->p++;
        if (c == '\0' || c == '\n') return fail(ps, "unterminated string");
        if (c == '\\') {
            c = *ps->p++;
            switch (c) {
            case '"': case '\\': break;
            case 'n': c = '\n'; break;
            case 't': c = '\t'; break;
            default: return fail(ps, "unsupported escape in a string");
            }
        }
        if (n + 1 >= cap) return fail(ps, "string too long");
        out[n++] = c;
    }
    ps->p++;
    out[n] = '\0';
    return 0;
}

static int parse_int(parser *ps, int *out) {
    char *end;
    long v = strtol(ps->p, &end, 10);
    if (end == ps->p) return fail(ps, "expected a value (string, integer or array of strings)");
    if (v < -1000000000L || v > 1000000000L) return fail(ps, "integer out of range");
    ps->p = end;
    *out = (int)v;
    return 0;
}

/* An array of strings into list (cap entries of BH_MF_IDLEN) */
static int parse_list(parser *ps, char list[][BH_MF_IDLEN], int cap, int *n) {
    char tmp[256];
    *n = 0;
    ps->p++; /* [ */
    for (;;) {
        skip(ps, 1);
        if (*ps->p == ']') {
            ps->p++;
            return 0;
        }
        if (parse_string(ps, tmp, sizeof tmp)) return -1;
        if (list != NULL) {
            if (*n == cap) return fail(ps, "too many entries in a list (16 at most)");
            if (strlen(tmp) >= BH_MF_IDLEN) return fail(ps, "id in a list too long");
            strcpy(list[*n], tmp);
        }
        (*n)++;
        skip(ps, 1);
        if (*ps->p == ',') {
            ps->p++;
        } else if (*ps->p != ']') {
            return fail(ps, "expected , or ] in a list");
        }
    }
}

static int valid_id(const char *id) {
    const char *c;
    if (*id == '\0') return 0;
    for (c = id; *c != '\0'; c++) {
        if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '_' || *c == '-')) return 0;
    }
    return 1;
}

static int parse_abi(const char *s, unsigned int *major, unsigned int *minor) {
    char *end;
    unsigned long a, b;
    a = strtoul(s, &end, 10);
    if (end == s || *end != '.') return -1;
    s = end + 1;
    b = strtoul(s, &end, 10);
    if (end == s || *end != '\0') return -1;
    *major = (unsigned int)a;
    *minor = (unsigned int)b;
    return 0;
}

int bh_manifest_parse(const char *text, bh_manifest *m, char *err, unsigned int errcap,
                      void (*warn)(void *ctx, const char *line), void *ctx) {
    parser ps;
    char key[64], abi[32];
    int have_id = 0, have_abi = 0;

    memset(m, 0, sizeof *m);
    ps.p = text;
    ps.line = 1;
    ps.err = err;
    ps.errcap = errcap;
    ps.file = "plugin.toml";
    abi[0] = '\0';
    for (;;) {
        unsigned int n = 0;
        skip(&ps, 1);
        if (*ps.p == '\0') break;
        if (*ps.p == '[') return fail(&ps, "tables are not supported by this host");
        while ((*ps.p >= 'a' && *ps.p <= 'z') || (*ps.p >= 'A' && *ps.p <= 'Z') || (*ps.p >= '0' && *ps.p <= '9') ||
               *ps.p == '_' || *ps.p == '-') {
            if (n + 1 >= sizeof key) return fail(&ps, "key too long");
            key[n++] = *ps.p++;
        }
        key[n] = '\0';
        if (n == 0) return fail(&ps, "expected a key");
        skip(&ps, 0);
        if (*ps.p != '=') return fail(&ps, "expected =");
        ps.p++;
        skip(&ps, 0);
#define STR(field) (parse_string(&ps, m->field, sizeof m->field))
#define LIST(field) (*ps.p == '[' ? parse_list(&ps, m->field, BH_MF_MAXLIST, &m->n_##field) : fail(&ps, "expected a list"))
        if (strcmp(key, "id") == 0) {
            if (STR(id)) return -1;
            if (!valid_id(m->id)) return fail(&ps, "id must be [a-z0-9_-]+");
            have_id = 1;
        } else if (strcmp(key, "name") == 0) {
            if (STR(name)) return -1;
        } else if (strcmp(key, "version") == 0) {
            if (STR(version)) return -1;
        } else if (strcmp(key, "abi") == 0) {
            if (parse_string(&ps, abi, sizeof abi)) return -1;
            if (parse_abi(abi, &m->abi_major, &m->abi_minor)) return fail(&ps, "abi must be \"MAJOR.MINOR\"");
            have_abi = 1;
        } else if (strcmp(key, "library") == 0) {
            if (STR(library)) return -1;
            if (m->library[0] == '\0' || strpbrk(m->library, "/\\:") != NULL) {
                return fail(&ps, "library must be a file name without extension or folder");
            }
            m->has_library = 1;
        } else if (strcmp(key, "priority") == 0) {
            if (parse_int(&ps, &m->priority)) return -1;
        } else if (strcmp(key, "after") == 0) {
            if (LIST(after)) return -1;
        } else if (strcmp(key, "before") == 0) {
            if (LIST(before)) return -1;
        } else if (strcmp(key, "incompatible") == 0) {
            if (LIST(incompatible)) return -1;
        } else if (strcmp(key, "requires") == 0) {
            if (LIST(requires)) return -1;
        } else {
            /* A key a later host may know: skip its value, say so. */
            char line[160], tmp[256];
            int dummy;
            if (*ps.p == '"') {
                if (parse_string(&ps, tmp, sizeof tmp)) return -1;
            } else if (*ps.p == '[') {
                if (parse_list(&ps, NULL, 0, &dummy)) return -1;
            } else if (parse_int(&ps, &dummy)) {
                return -1;
            }
            if (warn != NULL) {
                snprintf(line, sizeof line, "plugin.toml line %d: unknown key \"%s\" ignored", ps.line, key);
                warn(ctx, line);
            }
        }
#undef STR
#undef LIST
        skip(&ps, 0);
        if (*ps.p != '\n' && *ps.p != '\0') return fail(&ps, "expected the end of the line");
    }
    if (!have_id) {
        snprintf(err, errcap, "plugin.toml: no id");
        return -1;
    }
    if (!have_abi) {
        snprintf(err, errcap, "plugin.toml: no abi");
        return -1;
    }
    return 0;
}

/* True if a must come before b: b lists a in after or requires, or a lists b in before. */
static int edge(const bh_manifest *m, int a, int b) {
    int k;
    for (k = 0; k < m[b].n_after; k++) {
        if (strcmp(m[b].after[k], m[a].id) == 0) return 1;
    }
    for (k = 0; k < m[b].n_requires; k++) {
        if (strcmp(m[b].requires[k], m[a].id) == 0) return 1;
    }
    for (k = 0; k < m[a].n_before; k++) {
        if (strcmp(m[a].before[k], m[b].id) == 0) return 1;
    }
    return 0;
}

static int less(const bh_manifest *m, int a, int b) {
    if (m[a].priority != m[b].priority) return m[a].priority < m[b].priority;
    return strcmp(m[a].id, m[b].id) < 0;
}

int bh_manifest_sort(const bh_manifest *m, int n, int *order, int *refused, char *cycle, unsigned int cyclecap) {
    int *placed = (int *)calloc((size_t)(n > 0 ? n : 1), sizeof(int));
    int count = 0, i, j;

    if (cycle != NULL && cyclecap > 0) cycle[0] = '\0';
    for (i = 0; i < n; i++) refused[i] = 0;
    for (;;) {
        /* Kahn's algorithm: of the manifests whose predecessors are all placed, the least. */
        int best = -1;
        for (i = 0; i < n; i++) {
            int ready = 1;
            if (placed[i]) continue;
            for (j = 0; j < n && ready; j++) {
                if (j != i && !placed[j] && edge(m, j, i)) ready = 0;
            }
            if (ready && (best < 0 || less(m, i, best))) best = i;
        }
        if (best < 0) break;
        placed[best] = 1;
        order[count++] = best;
    }
    if (count < n) {
        /* What is left is in a cycle or after one. Every manifest left has a predecessor left, so
         * following the first one (pred) from the least for n steps lands on a cycle; name it. */
        int *ring = (int *)calloc((size_t)n, sizeof(int));
        int start = -1, cur, k, len = 0;
        size_t used = 0;
        for (i = 0; i < n; i++) {
            if (!placed[i]) refused[i] = 1;
            if (!placed[i] && (start < 0 || less(m, i, start))) start = i;
        }
#define PRED(x, out) \
    do { \
        for ((out) = 0; (out) < n; (out)++) { \
            if (!placed[(out)] && (out) != (x) && edge(m, (out), (x))) break; \
        } \
    } while (0)
        cur = start;
        for (k = 0; k < n; k++) {
            PRED(cur, j);
            cur = j;
        }
        j = cur;
        do {
            ring[len++] = j;
            PRED(j, i);
            j = i;
        } while (j != cur && len < n);
#undef PRED
        if (cycle != NULL && cyclecap > 0) {
            /* ring holds the cycle backwards: print it forwards, back to its first. */
            for (k = len - 1; k >= -1; k--) {
                int w = snprintf(cycle + used, cyclecap - used, k >= 0 ? "%s -> " : "%s", m[ring[k >= 0 ? k : len - 1]].id);
                if (w < 0 || (size_t)w >= cyclecap - used) break;
                used += (size_t)w;
            }
        }
        free(ring);
    }
    free(placed);
    return count;
}

/* ---- config files ---- */

/* A config value: a string's contents, or a literal's text. */
static int parse_value(parser *ps, char *out, unsigned int cap, unsigned int *type) {
    const char *start = ps->p;
    unsigned int n;
    if (*ps->p == '"') {
        *type = BH_CFG_STRING;
        return parse_string(ps, out, cap);
    }
    if (*ps->p == '[') return fail(ps, "arrays are not supported in config files");
    if (strncmp(ps->p, "true", 4) == 0 || strncmp(ps->p, "false", 5) == 0) {
        *type = BH_CFG_BOOLEAN;
        ps->p += *ps->p == 't' ? 4 : 5;
    } else {
        if (*ps->p == '+' || *ps->p == '-') ps->p++;
        while ((*ps->p >= '0' && *ps->p <= '9') || *ps->p == '_') ps->p++;
        *type = BH_CFG_INTEGER;
        if (*ps->p == '.' || *ps->p == 'e' || *ps->p == 'E') {
            *type = BH_CFG_FLOAT;
            if (*ps->p == '.') ps->p++;
            while (*ps->p >= '0' && *ps->p <= '9') ps->p++;
            if (*ps->p == 'e' || *ps->p == 'E') {
                ps->p++;
                if (*ps->p == '+' || *ps->p == '-') ps->p++;
                while (*ps->p >= '0' && *ps->p <= '9') ps->p++;
            }
        }
        if (ps->p == start || (ps->p == start + 1 && (*start == '+' || *start == '-'))) {
            return fail(ps, "expected a value (string, integer, float or boolean)");
        }
        if (memchr(start, '_', (size_t)(ps->p - start)) != NULL) return fail(ps, "numbers with _ are not supported");
    }
    n = (unsigned int)(ps->p - start);
    if (n + 1 > cap) return fail(ps, "value too long");
    memcpy(out, start, n);
    out[n] = '\0';
    return 0;
}

static int set_entry(bh_config *cfg, const char *key, unsigned int type, const char *value, int *overrides) {
    int i;
    char *v;
    size_t len = strlen(value);
    for (i = 0; i < cfg->n; i++) {
        if (strcmp(cfg->e[i].key, key) == 0) break;
    }
    if (i == cfg->n) {
        if (cfg->n == BH_CFG_MAX) return -1;
        cfg->n++;
        cfg->e[i].value = NULL;
        snprintf(cfg->e[i].key, sizeof cfg->e[i].key, "%s", key);
    } else if (overrides != NULL) {
        (*overrides)++;
    }
    v = (char *)malloc(len + 1);
    if (v == NULL) return -1;
    memcpy(v, value, len + 1);
    free(cfg->e[i].value);
    cfg->e[i].value = v;
    cfg->e[i].len = (unsigned int)len;
    cfg->e[i].type = type;
    return 0;
}

int bh_config_parse(const char *text, const char *file, bh_config *cfg, int *keys, int *overrides, char *err,
                    unsigned int errcap) {
    parser ps;
    char table[BH_CFG_KEYLEN], key[BH_CFG_KEYLEN], full[BH_CFG_KEYLEN], value[1024];
    ps.p = text;
    ps.line = 1;
    ps.err = err;
    ps.errcap = errcap;
    ps.file = file;
    table[0] = '\0';
    if (keys != NULL) *keys = 0;
    for (;;) {
        unsigned int n = 0, type = 0;
        int bracket;
        skip(&ps, 1);
        if (*ps.p == '\0') break;
        bracket = *ps.p == '[';
        if (bracket) {
            ps.p++;
            skip(&ps, 0);
        }
        while ((*ps.p >= 'a' && *ps.p <= 'z') || (*ps.p >= 'A' && *ps.p <= 'Z') || (*ps.p >= '0' && *ps.p <= '9') ||
               *ps.p == '_' || *ps.p == '-' || *ps.p == '.') {
            if (n + 1 >= sizeof key) return fail(&ps, "key too long");
            key[n++] = *ps.p++;
        }
        key[n] = '\0';
        if (n == 0) return fail(&ps, bracket ? "expected a table name" : "expected a key");
        skip(&ps, 0);
        if (bracket) {
            if (*ps.p != ']') return fail(&ps, "expected ]");
            ps.p++;
            snprintf(table, sizeof table, "%s", key);
        } else {
            if (*ps.p != '=') return fail(&ps, "expected =");
            ps.p++;
            skip(&ps, 0);
            if (parse_value(&ps, value, sizeof value, &type)) return -1;
            if ((size_t)snprintf(full, sizeof full, "%s%s%s", table, table[0] ? "." : "", key) >= sizeof full) {
                return fail(&ps, "key too long");
            }
            if (set_entry(cfg, full, type, value, overrides)) return fail(&ps, "too many keys (256 at most)");
            if (keys != NULL) (*keys)++;
        }
        skip(&ps, 0);
        if (*ps.p != '\n' && *ps.p != '\0') return fail(&ps, "expected the end of the line");
    }
    return 0;
}

const bh_config_entry *bh_config_find(const bh_config *cfg, const char *key, unsigned int keylen) {
    int i;
    for (i = 0; i < cfg->n; i++) {
        if (strlen(cfg->e[i].key) == keylen && memcmp(cfg->e[i].key, key, keylen) == 0) return &cfg->e[i];
    }
    return NULL;
}
