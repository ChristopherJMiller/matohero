/* bhdx9 (docs/linux.md 2.2): an fx_2_0 effect from HLSL text when vkd3d-shader 2.1 can't write all of it. Our own
 * code.
 *
 * The game compiles one effect from text, ShaderGen's "faceon" (shadergen.cpp's ShaderGenCompile through
 * ID3DXEffectCompiler::CompileEffect). vkd3d-shader's fx_2_0 writer refuses three things in it: entry points
 * named VertexShader and PixelShader (keywords to vkd3d), sampler_state initialisers, and passes' `VertexShader =
 * compile vs_2_0 f();` assignments. So the text is split at its top level:
 *
 * - the effect text: the declarations and the techniques, without the functions, the samplers and the compile
 *   assignments; vkd3d-shader writes its fx_2_0 binary (the parameters with their types, semantics, shared flags
 *   and annotations, and the techniques and passes with their constant states);
 * - the shader text: everything but the techniques, each sampler_state initialiser cut to a plain declaration,
 *   each entry point renamed bhdx9_NAME; D3DXCompileShader (compile.c) compiles each pass's shaders from it.
 *
 * Then the binary gets what vkd3d-shader left out, in the layout Wine's parser reads (effect.c's
 * d3dx_parse_effect): the samplers as parameters after vkd3d's, with their states (Texture as a reference to the
 * texture parameter by name, the others as constants), and in each pass a VertexShader and PixelShader state
 * holding the bytecode, as resources at the end. Anything else it doesn't know (compile assignments with
 * arguments, shader variables) fails the compile, as it did. */
#include <stdio.h>

#include <d3dx9.h>
#include <vkd3d_shader.h>

#include "wine/debug.h"

int bhdx9_vkd3d_fx(const char *src, size_t size, struct vkd3d_shader_code *code, char **messages);
int bhdx9_effect_state_index(const char *name);

#define FX2_MAX_STATES 16
#define FX2_MAX_SAMPLERS 16
#define FX2_MAX_PASSES 32
#define FX2_MAX_TECHNIQUES 8

struct text
{
    char *p;
    size_t n, cap;
};

struct fx2_state
{
    char name[64];
    char value[128];
};

struct fx2_sampler
{
    char type[32];
    char name[64];
    struct fx2_state states[FX2_MAX_STATES];
    unsigned int count;
};

struct fx2_shader
{
    char profile[16];
    char entry[64];
    int pixel;
};

struct fx2_pass
{
    struct fx2_shader shaders[2];
    unsigned int count;
};

struct fx2
{
    struct fx2_sampler samplers[FX2_MAX_SAMPLERS];
    unsigned int sampler_count;
    struct fx2_pass passes[FX2_MAX_PASSES];
    unsigned int pass_count;
    unsigned int technique_passes[FX2_MAX_TECHNIQUES];
    unsigned int technique_count;
};

static int text_add(struct text *t, const void *p, size_t n)
{
    if (t->n + n + 1 > t->cap)
    {
        size_t cap = t->cap ? t->cap * 2 : 4096;
        char *q;

        while (cap < t->n + n + 1)
            cap *= 2;
        if (!(q = realloc(t->p, cap)))
            return 0;
        t->p = q;
        t->cap = cap;
    }
    memcpy(t->p + t->n, p, n);
    t->n += n;
    t->p[t->n] = 0;
    return 1;
}

static int is_ident(char c)
{
    return isalnum((unsigned char)c) || c == '_';
}

/* Past the space and comments at s. */
static const char *skip_space(const char *s, const char *end)
{
    for (;;)
    {
        while (s < end && isspace((unsigned char)*s))
            s++;
        if (s + 1 < end && s[0] == '/' && s[1] == '/')
        {
            while (s < end && *s != '\n')
                s++;
        }
        else if (s + 1 < end && s[0] == '/' && s[1] == '*')
        {
            for (s += 2; s + 1 < end && !(s[0] == '*' && s[1] == '/'); s++)
                ;
            s = s + 2 <= end ? s + 2 : end;
        }
        else
            return s;
    }
}

/* Past a comment or string at s, or s. */
static const char *skip_lexeme(const char *s, const char *end)
{
    if (s + 1 < end && s[0] == '/' && (s[1] == '/' || s[1] == '*'))
        return skip_space(s, end);
    if (*s == '"')
    {
        for (s++; s < end && *s != '"'; s++)
            if (*s == '\\')
                s++;
        return s < end ? s + 1 : end;
    }
    return s;
}

static int word_is(const char *s, size_t n, const char *w)
{
    return strlen(w) == n && !strncasecmp(s, w, n);
}

static void copy_word(char *out, size_t size, const char *s, size_t n)
{
    n = n < size - 1 ? n : size - 1;
    memcpy(out, s, n);
    out[n] = 0;
}

enum item_kind
{
    ITEM_DECLARATION,
    ITEM_FUNCTION,
    ITEM_TECHNIQUE,
    ITEM_SAMPLER,
    ITEM_DIRECTIVE,
};

/* A top-level item starting at s (past any space): its end and kind. A function or a technique ends at the brace
 * closing its body; a declaration (with a struct, an initialiser list or a sampler_state block) at its ';'. */
static const char *item_end(const char *s, const char *end, enum item_kind *kind)
{
    const char *last_word = NULL, *first_word = s;
    size_t last_len = 0, first_len = 0;
    int braces = 0, parens = 0, angles = 0, saw_paren = 0, saw_equals = 0;

    *kind = ITEM_DECLARATION;
    if (*s == '#')
    {
        *kind = ITEM_DIRECTIVE;
        while (s < end && *s != '\n')
            s++;
        return s;
    }
    while (s + first_len < end && is_ident(s[first_len]))
        first_len++;
    while (s < end)
    {
        const char *next = skip_lexeme(s, end);

        if (next != s)
        {
            s = next;
            continue;
        }
        if (is_ident(*s))
        {
            const char *w = s;

            while (s < end && is_ident(*s))
                s++;
            if (!braces)
            {
                last_word = w;
                last_len = s - w;
            }
            continue;
        }
        switch (*s)
        {
            case '(':
                parens++;
                if (!braces)
                    saw_paren = 1;
                break;
            case ')':
                parens--;
                break;
            case '<':
                if (!braces && !parens)
                    angles++;
                break;
            case '>':
                if (!braces && !parens && angles)
                    angles--;
                break;
            case '=':
                if (!braces && !parens && !angles)
                    saw_equals = 1;
                break;
            case '{':
                if (!braces++)
                {
                    if (word_is(first_word, first_len, "technique") || word_is(first_word, first_len, "technique9"))
                        *kind = ITEM_TECHNIQUE;
                    else if (last_word && word_is(last_word, last_len, "sampler_state"))
                        *kind = ITEM_SAMPLER;
                    else if (saw_paren && !saw_equals)
                        *kind = ITEM_FUNCTION;
                }
                break;
            case '}':
                if (!--braces && (*kind == ITEM_FUNCTION || *kind == ITEM_TECHNIQUE))
                    return s + 1;
                break;
            case ';':
                if (!braces && !parens && !angles)
                    return s + 1;
                break;
        }
        s++;
    }
    return end;
}

/* The next ';'-terminated statement in [s, end) at depth 0: returns its end (past the ';'), or NULL. */
static const char *statement_end(const char *s, const char *end)
{
    int depth = 0;

    while (s < end)
    {
        const char *next = skip_lexeme(s, end);

        if (next != s)
        {
            s = next;
            continue;
        }
        if (*s == '(' || *s == '{' || *s == '[')
            depth++;
        else if (*s == ')' || *s == '}' || *s == ']')
            depth--;
        else if (*s == ';' && !depth)
            return s + 1;
        s++;
    }
    return NULL;
}

/* `Name = Value;` (Value an identifier, a number, <name> or (name)) into state. */
static int parse_assignment(const char *s, const char *end, struct fx2_state *state)
{
    const char *w;

    s = skip_space(s, end);
    for (w = s; s < end && is_ident(*s); s++)
        ;
    copy_word(state->name, sizeof(state->name), w, s - w);
    s = skip_space(s, end);
    if (s < end && *s == '[')
    {
        while (s < end && *s != ']')
            s++;
        s = skip_space(s + 1, end);
    }
    if (s >= end || *s != '=')
        return 0;
    s = skip_space(s + 1, end);
    while (end > s && (end[-1] == ';' || isspace((unsigned char)end[-1])))
        end--;
    if (s < end && (*s == '<' || *s == '('))
    {
        s = skip_space(s + 1, end);
        while (end > s && (end[-1] == '>' || end[-1] == ')' || isspace((unsigned char)end[-1])))
            end--;
    }
    copy_word(state->value, sizeof(state->value), s, end - s);
    return state->name[0] && state->value[0];
}

/* `sampler name [: register(s0)] = sampler_state { states };`: the sampler, and its declaration without the
 * initialiser into the shader text. */
static int parse_sampler(struct fx2 *fx, const char *s, const char *end, struct text *shader_text)
{
    struct fx2_sampler *sampler;
    const char *p = s, *eq = NULL, *open, *close, *w;
    int depth = 0;

    if (fx->sampler_count == FX2_MAX_SAMPLERS)
        return 0;
    sampler = &fx->samplers[fx->sampler_count++];
    memset(sampler, 0, sizeof(*sampler));
    for (p = s; p < end && !eq; p++)
    {
        if (*p == '(')
            depth++;
        else if (*p == ')')
            depth--;
        else if (*p == '=' && !depth)
            eq = p;
    }
    if (!eq || !(open = memchr(eq, '{', end - eq)))
        return 0;
    for (close = end; close > open && *close != '}'; close--)
        ;
    /* The type (sampler, sampler2D, ...) and the name after it. */
    for (p = s; p < eq;)
    {
        p = skip_space(p, eq);
        for (w = p; p < eq && is_ident(*p); p++)
            ;
        if (p == w)
            break;
        if (!strncasecmp(w, "sampler", 7) && !sampler->type[0])
            copy_word(sampler->type, sizeof(sampler->type), w, p - w);
        else if (sampler->type[0])
        {
            copy_word(sampler->name, sizeof(sampler->name), w, p - w);
            break;
        }
    }
    if (!sampler->type[0] || !sampler->name[0])
        return 0;
    for (p = open + 1; p < close;)
    {
        const char *e = statement_end(p, close);

        if (!e)
            break;
        if (sampler->count == FX2_MAX_STATES || !parse_assignment(p, e, &sampler->states[sampler->count++]))
            return 0;
        p = e;
    }
    return text_add(shader_text, s, eq - s) && text_add(shader_text, ";", 1);
}

/* A technique: its passes' compile assignments recorded and blanked out of the copy in the effect text. */
static int parse_technique(struct fx2 *fx, char *s, char *end)
{
    char *p = memchr(s, '{', end - s), *body, *body_end;

    if (!p || fx->technique_count == FX2_MAX_TECHNIQUES)
        return 0;
    fx->technique_passes[fx->technique_count++] = 0;
    for (p++; p < end;)
    {
        const char *w;
        int depth = 0;

        p = (char *)skip_space(p, end);
        for (w = p; p < end && is_ident(*p); p++)
            ;
        if (!word_is(w, p - w, "pass"))
            break;
        if (!(body = memchr(p, '{', end - p)) || fx->pass_count == FX2_MAX_PASSES)
            return 0;
        for (body_end = body; body_end < end; body_end++)
        {
            if (*body_end == '{')
                depth++;
            else if (*body_end == '}' && !--depth)
                break;
        }
        fx->technique_passes[fx->technique_count - 1]++;
        memset(&fx->passes[fx->pass_count], 0, sizeof(fx->passes[0]));
        for (p = body + 1; p < body_end;)
        {
            char *e = (char *)statement_end(p, body_end), *q;
            struct fx2_pass *pass = &fx->passes[fx->pass_count];
            struct fx2_state state;

            if (!e)
                break;
            if (parse_assignment(p, e, &state) && !strncasecmp(state.value, "compile", 7)
                    && isspace((unsigned char)state.value[7]))
            {
                struct fx2_shader *shader;
                char *v = state.value + 8, *args;

                if (pass->count == 2)
                    return 0;
                shader = &pass->shaders[pass->count++];
                shader->pixel = !strcasecmp(state.name, "PixelShader");
                if (!shader->pixel && strcasecmp(state.name, "VertexShader"))
                    return 0;
                while (isspace((unsigned char)*v))
                    v++;
                for (q = v; is_ident(*q); q++)
                    ;
                copy_word(shader->profile, sizeof(shader->profile), v, q - v);
                while (isspace((unsigned char)*q))
                    q++;
                for (v = q; is_ident(*q); q++)
                    ;
                copy_word(shader->entry, sizeof(shader->entry), v, q - v);
                /* No uniform arguments: compile f() only. */
                if (!(args = strchr(q, '(')) || *skip_space(args + 1, args + strlen(args)) != ')')
                    return 0;
                memset(p, ' ', e - p);
            }
            p = e;
        }
        fx->pass_count++;
        p = body_end + 1;
    }
    return 1;
}

/* Every whole-word `from` in t to `prefix` `from`. */
static int prefix_word(struct text *t, const char *from, const char *prefix)
{
    struct text out = {0};
    size_t n = strlen(from), i = 0;

    while (i < t->n)
    {
        if (!strncmp(t->p + i, from, n) && (i == 0 || !is_ident(t->p[i - 1])) && !is_ident(t->p[i + n]))
        {
            if (!text_add(&out, prefix, strlen(prefix)) || !text_add(&out, from, n))
                goto fail;
            i += n;
        }
        else if (!text_add(&out, t->p + i++, 1))
            goto fail;
    }
    free(t->p);
    *t = out;
    return 1;
fail:
    free(out.p);
    return 0;
}

static uint32_t put(struct text *t, uint32_t v)
{
    size_t offset = t->n;

    text_add(t, &v, 4);
    return (uint32_t)offset;
}

/* A u32 size and the bytes, padded to 4. */
static uint32_t put_blob(struct text *t, const void *p, uint32_t size)
{
    static const char zero[4];
    uint32_t offset = put(t, size);

    text_add(t, p, size);
    text_add(t, zero, (4 - (size & 3)) & 3);
    return offset;
}

static uint32_t put_string(struct text *t, const char *s)
{
    return put_blob(t, s, (uint32_t)strlen(s) + 1);
}

/* A typedef with no name in the data section. */
static uint32_t put_type(struct text *t, D3DXPARAMETER_TYPE type, D3DXPARAMETER_CLASS class)
{
    uint32_t offset = put(t, type);

    put(t, class);
    put(t, 0);
    put(t, 0);
    put(t, 0);
    if (class != D3DXPC_OBJECT)
    {
        put(t, 1);
        put(t, 1);
    }
    return offset;
}

/* A sampler state's constant value: D3D's enumerations by their effect names, or a number. */
static int state_value(const char *v, D3DXPARAMETER_TYPE *type, uint32_t *value)
{
    static const struct
    {
        const char *name;
        uint32_t value;
    }
    names[] =
    {
        {"none", D3DTEXF_NONE}, {"point", D3DTEXF_POINT}, {"linear", D3DTEXF_LINEAR},
        {"anisotropic", D3DTEXF_ANISOTROPIC}, {"pyramidalquad", D3DTEXF_PYRAMIDALQUAD},
        {"gaussianquad", D3DTEXF_GAUSSIANQUAD}, {"wrap", D3DTADDRESS_WRAP}, {"mirror", D3DTADDRESS_MIRROR},
        {"clamp", D3DTADDRESS_CLAMP}, {"border", D3DTADDRESS_BORDER}, {"mirroronce", D3DTADDRESS_MIRRORONCE},
        {"true", 1}, {"false", 0},
    };
    unsigned int i;
    char *e;

    for (i = 0; i < ARRAY_SIZE(names); i++)
    {
        if (!strcasecmp(v, names[i].name))
        {
            *type = D3DXPT_INT;
            *value = names[i].value;
            return 1;
        }
    }
    *type = D3DXPT_INT;
    *value = (uint32_t)strtol(v, &e, 0);
    if (*e == '.' || *e == 'f' || *e == 'e')
    {
        float f = strtof(v, &e);

        *type = D3DXPT_FLOAT;
        memcpy(value, &f, 4);
    }
    return *e == 0 || *e == 'f';
}

static D3DXPARAMETER_TYPE sampler_type(const char *type)
{
    if (!strcasecmp(type, "sampler1D"))
        return D3DXPT_SAMPLER1D;
    if (!strcasecmp(type, "sampler2D"))
        return D3DXPT_SAMPLER2D;
    if (!strcasecmp(type, "sampler3D"))
        return D3DXPT_SAMPLER3D;
    if (!strcasecmp(type, "samplerCUBE"))
        return D3DXPT_SAMPLERCUBE;
    return D3DXPT_SAMPLER;
}

/* vkd3d-shader's binary with the samplers and the passes' shaders added (the comment at the top). */
static HRESULT assemble(const struct fx2 *fx, const struct vkd3d_shader_code *code, ID3DXBuffer *const *shaders,
                        ID3DXBuffer **effect)
{
    const uint32_t *in = code->code, *s;
    size_t words = code->size / 4, pos, tail, count;
    uint32_t param_count, object_id, i, j, k, shader_index = 0, pass_index = 0;
    struct text data = {0}, structured = {0}, resources = {0}, out = {0};
    uint32_t *sampler_type_offsets, *sampler_value_offsets;
    unsigned int resource_count = 0;
    ID3DXBuffer *buffer;
    HRESULT hr = E_FAIL;

    if (words < 6 || in[0] != 0xfeff0901 || in[1] % 4 || 2 + in[1] / 4 + 6 > words)
        return E_FAIL;
    text_add(&data, in + 2, in[1]);
    s = in + 2 + in[1] / 4;
    count = words - 2 - in[1] / 4;
    param_count = s[0];
    object_id = s[3];
    if (s[1] != fx->technique_count)
    {
        WARN("vkd3d wrote %u techniques, the text has %u.\n", s[1], fx->technique_count);
        goto done;
    }
    for (pos = 4, i = 0; i < param_count; i++)
    {
        if (pos + 4 > count)
            goto done;
        pos += 4 + 2 * s[pos + 3];
    }

    sampler_type_offsets = calloc(fx->sampler_count + 1, sizeof(uint32_t));
    sampler_value_offsets = calloc(fx->sampler_count + 1, sizeof(uint32_t));
    if (!sampler_type_offsets || !sampler_value_offsets)
    {
        free(sampler_type_offsets);
        free(sampler_value_offsets);
        hr = E_OUTOFMEMORY;
        goto done;
    }
    /* The samplers: name, typedef, the states' typedefs and values, then the state list. */
    for (i = 0; i < fx->sampler_count; i++)
    {
        const struct fx2_sampler *sampler = &fx->samplers[i];
        uint32_t name = put_string(&data, sampler->name), state_types[FX2_MAX_STATES], state_values[FX2_MAX_STATES];
        int ops[FX2_MAX_STATES];

        sampler_type_offsets[i] = put(&data, sampler_type(sampler->type));
        put(&data, D3DXPC_OBJECT);
        put(&data, name);
        put(&data, 0);
        put(&data, 0);
        for (j = 0; j < sampler->count; j++)
        {
            const struct fx2_state *state = &sampler->states[j];

            if ((ops[j] = bhdx9_effect_state_index(state->name)) < 0)
            {
                WARN("Unknown sampler state %s.\n", debugstr_a(state->name));
                goto free_offsets;
            }
            if (!strcasecmp(state->name, "Texture"))
            {
                state_types[j] = put_type(&data, D3DXPT_TEXTURE, D3DXPC_OBJECT);
                state_values[j] = put(&data, object_id);
                put(&resources, 0xffffffff);
                put(&resources, param_count + i);
                put(&resources, 0xffffffff);
                put(&resources, j);
                put(&resources, 1);
                put_string(&resources, state->value);
                resource_count++;
                object_id++;
            }
            else
            {
                D3DXPARAMETER_TYPE type;
                uint32_t value;

                if (!state_value(state->value, &type, &value))
                {
                    WARN("Unknown value %s for sampler state %s.\n", debugstr_a(state->value), debugstr_a(state->name));
                    goto free_offsets;
                }
                state_types[j] = put_type(&data, type, D3DXPC_SCALAR);
                state_values[j] = put(&data, value);
            }
        }
        sampler_value_offsets[i] = put(&data, sampler->count);
        for (j = 0; j < sampler->count; j++)
        {
            put(&data, ops[j]);
            put(&data, 0);
            put(&data, state_types[j]);
            put(&data, state_values[j]);
        }
    }

    put(&structured, param_count + fx->sampler_count);
    put(&structured, s[1]);
    put(&structured, s[2]);
    put(&structured, 0); /* the object count, below */
    text_add(&structured, s + 4, (pos - 4) * 4);
    for (i = 0; i < fx->sampler_count; i++)
    {
        put(&structured, sampler_type_offsets[i]);
        put(&structured, sampler_value_offsets[i]);
        put(&structured, 0);
        put(&structured, 0);
    }

    /* The techniques, each pass with its shader states added. */
    for (i = 0; i < s[1]; i++)
    {
        uint32_t passes;

        if (pos + 3 > count || s[pos + 2] != fx->technique_passes[i])
        {
            WARN("Technique %u: vkd3d wrote a different pass count.\n", i);
            goto free_offsets;
        }
        passes = s[pos + 2];
        text_add(&structured, s + pos, (3 + 2 * s[pos + 1]) * 4);
        pos += 3 + 2 * s[pos + 1];
        for (j = 0; j < passes; j++, pass_index++)
        {
            const struct fx2_pass *pass = &fx->passes[pass_index];
            uint32_t annotations, states;

            if (pos + 3 > count)
                goto free_offsets;
            annotations = s[pos + 1];
            states = s[pos + 2];
            put(&structured, s[pos]);
            put(&structured, annotations);
            put(&structured, states + pass->count);
            text_add(&structured, s + pos + 3, (2 * annotations + 4 * states) * 4);
            pos += 3 + 2 * annotations + 4 * states;
            for (k = 0; k < pass->count; k++, shader_index++)
            {
                const struct fx2_shader *shader = &pass->shaders[k];
                D3DXPARAMETER_TYPE type = shader->pixel ? D3DXPT_PIXELSHADER : D3DXPT_VERTEXSHADER;

                put(&structured, bhdx9_effect_state_index(shader->pixel ? "Pixelshader" : "Vertexshader"));
                put(&structured, 0);
                put(&structured, put_type(&data, type, D3DXPC_OBJECT));
                put(&structured, put(&data, object_id));
                put(&resources, i);
                put(&resources, j);
                put(&resources, 0);
                put(&resources, states + k);
                put(&resources, 0);
                put_blob(&resources, ID3DXBuffer_GetBufferPointer(shaders[shader_index]),
                         ID3DXBuffer_GetBufferSize(shaders[shader_index]));
                resource_count++;
                object_id++;
            }
        }
    }

    /* The strings (vkd3d's objects) and the resources (its none, and ours). */
    tail = pos;
    if (tail + 2 > count || s[tail + 1] != 0)
        goto free_offsets;
    put(&structured, s[tail]);
    put(&structured, resource_count);
    text_add(&structured, s + tail + 2, (count - tail - 2) * 4);
    text_add(&structured, resources.p, resources.n);
    memcpy(structured.p + 12, &object_id, 4);

    put(&out, 0xfeff0901);
    put(&out, (uint32_t)data.n);
    text_add(&out, data.p, data.n);
    text_add(&out, structured.p, structured.n);
    if (FAILED(hr = D3DXCreateBuffer((DWORD)out.n, &buffer)))
        goto free_offsets;
    memcpy(ID3DXBuffer_GetBufferPointer(buffer), out.p, out.n);
    *effect = buffer;
    hr = D3D_OK;

free_offsets:
    free(sampler_type_offsets);
    free(sampler_value_offsets);
done:
    free(data.p);
    free(structured.p);
    free(resources.p);
    free(out.p);
    return hr;
}

HRESULT bhdx9_fx2_build(const char *src, UINT size, DWORD flags, ID3DXBuffer **effect, ID3DXBuffer **errors)
{
    struct text effect_text = {0}, shader_text = {0};
    ID3DXBuffer *shaders[2 * FX2_MAX_PASSES] = {0};
    struct vkd3d_shader_code code = {0};
    unsigned int shader_count = 0, i, j;
    char *copy, *s, *end, *messages = NULL;
    struct fx2 *fx;
    HRESULT hr = E_FAIL;

    if (!(fx = calloc(1, sizeof(*fx))) || !(copy = malloc(size + 1)))
    {
        free(fx);
        return E_OUTOFMEMORY;
    }
    memcpy(copy, src, size);
    copy[size] = 0;
    end = copy + strnlen(copy, size);

    for (s = (char *)skip_space(copy, end); s < end; s = (char *)skip_space(s, end))
    {
        enum item_kind kind;
        char *e = (char *)item_end(s, end, &kind);
        int ok = 1;

        switch (kind)
        {
            case ITEM_DIRECTIVE:
            case ITEM_DECLARATION:
                ok = text_add(&effect_text, s, e - s) && text_add(&effect_text, "\n", 1)
                     && text_add(&shader_text, s, e - s) && text_add(&shader_text, "\n", 1);
                break;
            case ITEM_FUNCTION:
                ok = text_add(&shader_text, s, e - s) && text_add(&shader_text, "\n", 1);
                break;
            case ITEM_SAMPLER:
                ok = parse_sampler(fx, s, e, &shader_text) && text_add(&shader_text, "\n", 1);
                break;
            case ITEM_TECHNIQUE:
                ok = parse_technique(fx, s, e) && text_add(&effect_text, s, e - s) && text_add(&effect_text, "\n", 1);
                break;
        }
        if (!ok)
        {
            WARN("Can't split the effect text at offset %u.\n", (unsigned int)(s - copy));
            goto done;
        }
        s = e;
    }
    if (!fx->technique_count || !effect_text.p || !shader_text.p)
        goto done;

    /* Entry points to bhdx9_NAME (VertexShader and PixelShader are keywords to vkd3d). */
    for (i = 0; i < fx->pass_count; i++)
    {
        for (j = 0; j < fx->passes[i].count; j++)
        {
            const char *entry = fx->passes[i].shaders[j].entry;
            unsigned int k, l, seen = 0;

            for (k = 0; k <= i && !seen; k++)
                for (l = 0; l < (k == i ? j : fx->passes[k].count); l++)
                    seen |= !strcmp(fx->passes[k].shaders[l].entry, entry);
            if (!seen && !prefix_word(&shader_text, entry, "bhdx9_"))
                goto done;
        }
    }

    if (bhdx9_vkd3d_fx(effect_text.p, effect_text.n, &code, &messages) < 0)
    {
        WARN("The effect text without functions, samplers and shaders:\n%s", messages ? messages : "");
        if (errors && messages && *messages && SUCCEEDED(D3DXCreateBuffer(strlen(messages) + 1, errors)))
            memcpy(ID3DXBuffer_GetBufferPointer(*errors), messages, strlen(messages) + 1);
        goto done;
    }
    for (i = 0; i < fx->pass_count; i++)
    {
        for (j = 0; j < fx->passes[i].count; j++)
        {
            const struct fx2_shader *shader = &fx->passes[i].shaders[j];
            char entry[80];

            snprintf(entry, sizeof(entry), "bhdx9_%s", shader->entry);
            if (FAILED(hr = D3DXCompileShader(shader_text.p, shader_text.n, NULL, NULL, entry, shader->profile, flags,
                                              &shaders[shader_count], errors, NULL)))
                goto done;
            shader_count++;
        }
    }
    hr = assemble(fx, &code, shaders, effect);
    if (SUCCEEDED(hr))
        TRACE("%u samplers, %u passes, %u shaders added.\n", fx->sampler_count, fx->pass_count, shader_count);

done:
    for (i = 0; i < shader_count; i++)
        ID3DXBuffer_Release(shaders[i]);
    vkd3d_shader_free_shader_code(&code);
    vkd3d_shader_free_messages(messages);
    free(effect_text.p);
    free(shader_text.p);
    free(copy);
    free(fx);
    return hr;
}
