/* manifest.c: plugin.toml (docs/plugins.md 4.5) and the load order (2.5). No dependency: a TOML subset
 * of `key = value` lines, where a value is a basic string ("..." with \" \\ \n \t escapes), an integer,
 * or an array of strings (which may span lines); `#` comments and blank lines. Tables and other value
 * types are errors, because a manifest that uses them was written for a later host. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"

typedef struct {
    const char *p;
    int line;
    char *err;
    unsigned int errcap;
} parser;

static int fail(parser *ps, const char *what) {
    snprintf(ps->err, ps->errcap, "plugin.toml line %d: %s", ps->line, what);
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

/* True if a must come before b: b lists a in after, or a lists b in before. */
static int edge(const bh_manifest *m, int a, int b) {
    int k;
    for (k = 0; k < m[b].n_after; k++) {
        if (strcmp(m[b].after[k], m[a].id) == 0) return 1;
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
