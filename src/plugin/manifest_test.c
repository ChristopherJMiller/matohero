/* manifest_test.c: plugin.toml parsing, the load order and config files (manifest.c), without the game. sdk/check.sh builds it
 * for i686-unknown-linux-gnu and runs it; exit status 0 = all pass. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"

static int failures;

#define CHECK(cond)                                                    \
    do {                                                               \
        if (!(cond)) {                                                 \
            printf("manifest_test.c:%d: failed: %s\n", __LINE__, #cond); \
            failures++;                                                \
        }                                                              \
    } while (0)

static int warnings;
static void warn(void *ctx, const char *line) {
    (void)ctx;
    (void)line;
    warnings++;
}

static int parse(const char *text, bh_manifest *m, char *err) {
    return bh_manifest_parse(text, m, err, 200, warn, NULL);
}

static bh_manifest mk(const char *id, int priority, const char *after, const char *before) {
    bh_manifest m;
    memset(&m, 0, sizeof m);
    strcpy(m.id, id);
    m.priority = priority;
    if (after != NULL) strcpy(m.after[m.n_after++], after);
    if (before != NULL) strcpy(m.before[m.n_before++], before);
    return m;
}

static const char *cfg_value(const bh_config *cfg, const char *key, unsigned int type) {
    const bh_config_entry *e = bh_config_find(cfg, key, (unsigned int)strlen(key));
    return e != NULL && e->type == type ? e->value : NULL;
}

static void cfg_free(bh_config *cfg) {
    int i;
    for (i = 0; i < cfg->n; i++) free(cfg->e[i].value);
    cfg->n = 0;
}

int main(void) {
    bh_manifest m, ms[6];
    char err[200], cycle[200];
    int order[6], refused[6], n, keys, overrides;
    static bh_config cfg;
    const char *v;

    /* The example manifest's shape, with comments, an escape, a list over lines and an unknown key. */
    CHECK(parse("# comment\nid = \"hello\"\nname = \"He said \\\"hi\\\"\" # trailing\nversion = \"0.1.0\"\n"
                "abi = \"0.1\"\nlibrary = \"hello\"\nafter = [\n  \"a\", # first\n  \"b\",\n]\nbefore = []\n"
                "priority = -3\nincompatible = [\"x\"]\nfuture = 5\n",
                &m, err) == 0);
    CHECK(strcmp(m.id, "hello") == 0 && strcmp(m.name, "He said \"hi\"") == 0 && strcmp(m.library, "hello") == 0);
    CHECK(m.has_library && m.abi_major == 0 && m.abi_minor == 1 && m.priority == -3);
    CHECK(m.n_after == 2 && strcmp(m.after[1], "b") == 0 && m.n_before == 0 && m.n_incompatible == 1);
    CHECK(warnings == 1);
    /* No library: a data-only plugin. */
    CHECK(parse("id = \"data\"\nabi = \"0.1\"\n", &m, err) == 0 && !m.has_library);
    /* Refusals, each with its line. */
    CHECK(parse("id = \"Hello\"\nabi = \"0.1\"\n", &m, err) != 0 && strstr(err, "line 1") != NULL);
    CHECK(parse("id = \"x\"\n[table]\n", &m, err) != 0 && strstr(err, "tables") != NULL);
    CHECK(parse("id = \"x\"\nabi = \"1\"\n", &m, err) != 0 && strstr(err, "MAJOR.MINOR") != NULL);
    CHECK(parse("id = \"x\"\n", &m, err) != 0 && strstr(err, "no abi") != NULL);
    CHECK(parse("abi = \"0.1\"\n", &m, err) != 0 && strstr(err, "no id") != NULL);
    CHECK(parse("id = \"x\"\nabi = \"0.1\"\nlibrary = \"../evil\"\n", &m, err) != 0);
    CHECK(parse("id = \"x\" junk\n", &m, err) != 0);
    CHECK(parse("id = \"x\nabi = \"0.1\"\n", &m, err) != 0 && strstr(err, "unterminated") != NULL);

    /* Order: hard edges first, then priority, then id; a cycle refuses its members and is named. */
    ms[0] = mk("zeta", 0, NULL, NULL);
    ms[1] = mk("alpha", 0, "zeta", NULL); /* after zeta, though it sorts first */
    ms[2] = mk("beta", -1, NULL, NULL);   /* lower priority first */
    ms[3] = mk("c1", 0, "c2", NULL);
    ms[4] = mk("c2", 0, NULL, "c1");      /* c2 before c1 ... */
    ms[5] = mk("c3", 0, NULL, NULL);
    strcpy(ms[3].before[ms[3].n_before++], "c2"); /* ... and c1 before c2 */
    n = bh_manifest_sort(ms, 6, order, refused, cycle, sizeof cycle);
    CHECK(n == 4);
    CHECK(n == 4 && strcmp(ms[order[0]].id, "beta") == 0 && strcmp(ms[order[1]].id, "c3") == 0 &&
          strcmp(ms[order[2]].id, "zeta") == 0 && strcmp(ms[order[3]].id, "alpha") == 0);
    CHECK(refused[3] && refused[4] && !refused[0] && !refused[5]);
    CHECK(strcmp(cycle, "c1 -> c2 -> c1") == 0 || strcmp(cycle, "c2 -> c1 -> c2") == 0);
    /* An id that isn't installed is no edge. */
    ms[0] = mk("solo", 0, "missing", "missing-too");
    CHECK(bh_manifest_sort(ms, 1, order, refused, cycle, sizeof cycle) == 1 && cycle[0] == '\0');

    /* ABI 0.2: requires is a list and a hard edge, as after. */
    CHECK(parse("id = \"x\"\nabi = \"0.2\"\nrequires = [\"base\", \"lib\"]\n", &m, err) == 0);
    CHECK(m.n_requires == 2 && strcmp(m.requires[1], "lib") == 0);
    ms[0] = mk("aaa", 0, NULL, NULL);
    strcpy(ms[0].requires[ms[0].n_requires++], "zzz");
    ms[1] = mk("zzz", 0, NULL, NULL);
    CHECK(bh_manifest_sort(ms, 2, order, refused, cycle, sizeof cycle) == 2 && order[0] == 1 && order[1] == 0);

    /* Config files: types, tables as dotted keys, the user's file on top. */
    CHECK(bh_config_parse("# halve-damage\npercent = 50\nscale = -1.5e2\non = true\nname = \"Le\\\"wa\" # c\n"
                          "\n[display]\ncolour = \"green\"\n",
                          "config.toml", &cfg, &keys, &overrides, err, sizeof err) == 0);
    CHECK(keys == 5 && overrides == 0);
    CHECK((v = cfg_value(&cfg, "percent", BH_CFG_INTEGER)) != NULL && strcmp(v, "50") == 0);
    CHECK((v = cfg_value(&cfg, "scale", BH_CFG_FLOAT)) != NULL && strtod(v, NULL) == -150.0);
    CHECK((v = cfg_value(&cfg, "on", BH_CFG_BOOLEAN)) != NULL && strcmp(v, "true") == 0);
    CHECK((v = cfg_value(&cfg, "name", BH_CFG_STRING)) != NULL && strcmp(v, "Le\"wa") == 0);
    CHECK((v = cfg_value(&cfg, "display.colour", BH_CFG_STRING)) != NULL && strcmp(v, "green") == 0);
    CHECK(bh_config_find(&cfg, "colour", 6) == NULL);
    overrides = 0;
    CHECK(bh_config_parse("percent = 25\nextra = false\n", "user.toml", &cfg, &keys, &overrides, err, sizeof err) == 0);
    CHECK(keys == 2 && overrides == 1 && cfg.n == 6);
    CHECK((v = cfg_value(&cfg, "percent", BH_CFG_INTEGER)) != NULL && strcmp(v, "25") == 0);
    /* Errors name the file and line; the keys before the error stay. */
    CHECK(bh_config_parse("a = 1\nb = [1, 2]\n", "bad.toml", &cfg, &keys, NULL, err, sizeof err) != 0 &&
          strstr(err, "bad.toml") != NULL && strstr(err, "line 2") != NULL && keys == 1);
    CHECK(bh_config_parse("c = 1_000\n", "bad.toml", &cfg, &keys, NULL, err, sizeof err) != 0);
    CHECK(bh_config_parse("d = \"open\n", "bad.toml", &cfg, &keys, NULL, err, sizeof err) != 0);
    CHECK(bh_config_parse("e = 1 2\n", "bad.toml", &cfg, &keys, NULL, err, sizeof err) != 0);
    cfg_free(&cfg);

    if (failures == 0) printf("manifest_test: all passed\n");
    return failures != 0;
}
