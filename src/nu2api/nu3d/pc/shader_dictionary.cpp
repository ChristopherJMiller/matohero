#include <stdio.h>
#include <string.h>

#include "shadercompiler.h"

/* The lexer's character classes (shader_lexical.cpp), read as bytes here. */
extern "C" unsigned char shader_lexical_table[128];
#ifdef __clang__
#define SHADER_CLASS(c) (*(unsigned char *)ShaderLexicalClassEntry(c)) /* the original's bytes before the table too */
#else
#define SHADER_CLASS(c) (shader_lexical_table[(c)])
#endif

/* The shader builder's dictionary (names after opensagadev/saga-pc's shader_dictionary.cpp,
 * written from our own assembly). */

// FUNCTION: BIONICLE 0x58f750
ShaderCompilerDictionary::ShaderCompilerDictionary(VirtualStackAllocator &parent, int mode) : arena_a(parent, BH_ARENA(0x3000)), arena_b(parent, BH_ARENA(0x2800)), buffer(parent, 0x50), output(0) {
    program_count = 0;
    definition_count = 0;
    unknown_7a8 = 1;
    hide_definitions = 0;
    unknown_7aa = 0;
    profile_a = 4;
    profile_b = 8;
    profile_c = 2;
    if (--mode != 0) {
        shared_uniforms = 1;
        register_semantics = 1;
        // STRING: BIONICLE 0x5f06e8
        register_format = ": register(c%d)";
    } else {
        shared_uniforms = 0;
        register_semantics = 0;
        // STRING: BIONICLE 0x5f06e0
        register_format = ": c%d";
    }
}

// FUNCTION: BIONICLE 0x58f860
ShaderCompilerDictionary::~ShaderCompilerDictionary(void) {
}

// FUNCTION: BIONICLE 0x58f8d0
void ShaderCompilerDictionary::SetProfile(int a, int b, int c) {
    profile_a = a;
    profile_b = b;
    profile_c = c;
}

// FUNCTION: BIONICLE 0x58f900
void ShaderCompilerDictionary::SetForceMode(int mode) {
    force_mode = mode;
}

/* True for an operator or `defined`. */
// FUNCTION: BIONICLE 0x58f580
int ShaderLexicalTokenPredicate::IsSpecialToken(const char *token) {
    // STRING: BIONICLE 0x5f05f0
    if ((SHADER_CLASS(*token) & 4) || strcmp(token, "defined") == 0) {
        return 1;
    }
    return 0;
}

static __inline bool IsDigitChar(char c) {
    return SHADER_CLASS(c) >> 1 & 1;
}

/* True for a token that is all digits. */
// FUNCTION: BIONICLE 0x58f9a0
bool ShaderCompilerDictionary::IsNumericToken(const char *token) {
    if (!IsDigitChar(*token)) {
        return false;
    }
    token++;
    while (*token != 0) {
        if (!IsDigitChar(*token)) {
            return false;
        }
        token++;
    }
    return true;
}


// FUNCTION: BIONICLE 0x58e090
void ShaderCompilerDictionary::ResetExpansionState(void) {
    int i;

    for (i = 0; i < definition_count; i++) {
        definitions[i]->uses = 0;
    }
}

/* Copies a string into an arena. */
// FUNCTION: BIONICLE 0x58f5c0
char *ArenaCopyString(const char *s, VirtualStackAllocator *arena) {
    int n = (int)strlen(s);
    char *p = arena->top;

    arena->top = p + n + 1;
    memcpy(p, s, n + 1);
    return p;
}

/* The name of a variable's semantic. */
// FUNCTION: BIONICLE 0x58f640
const char *ShaderSourceNode::SemanticName(void) {
    switch (semantic) {
    case 0:
        return custom_semantic;
    case 1:
        return "DEFAULT";
    case 2:
        // STRING: BIONICLE 0x5f06d4
        return "POSITION";
    case 3:
        // STRING: BIONICLE 0x5f06c8
        return "POSITION1";
    case 4:
        // STRING: BIONICLE 0x5f06c0
        return "VPOS";
    case 5:
        // STRING: BIONICLE 0x5f06b8
        return "NORMAL";
    case 6:
        // STRING: BIONICLE 0x5f06b0
        return "TANGENT";
    case 7:
        // STRING: BIONICLE 0x5f06a4
        return "BINORMAL";
    case 8:
        // STRING: BIONICLE 0x5f069c
        return "COLORX";
    case 9:
        // STRING: BIONICLE 0x5f0694
        return "COLOR0";
    case 10:
        // STRING: BIONICLE 0x5f068c
        return "COLOR1";
    case 11:
        return "FOG";
    case 12:
        // STRING: BIONICLE 0x5f0680
        return "TEXCOORDX";
    case 13:
        // STRING: BIONICLE 0x5f0674
        return "TEXCOORD0";
    case 14:
        // STRING: BIONICLE 0x5f0668
        return "TEXCOORD1";
    case 15:
        // STRING: BIONICLE 0x5f065c
        return "TEXCOORD2";
    case 16:
        // STRING: BIONICLE 0x5f0650
        return "TEXCOORD3";
    case 17:
        // STRING: BIONICLE 0x5f0644
        return "TEXCOORD4";
    case 18:
        // STRING: BIONICLE 0x5f0638
        return "TEXCOORD5";
    case 19:
        // STRING: BIONICLE 0x5f062c
        return "TEXCOORD6";
    case 20:
        // STRING: BIONICLE 0x5f0620
        return "TEXCOORD7";
    case 21:
        // STRING: BIONICLE 0x5f0610
        return "BLENDINDICES0";
    case 22:
        // STRING: BIONICLE 0x5f0600
        return "BLENDWEIGHT0";
    case 23:
        // STRING: BIONICLE 0x5f05f8
        return "INDEX";
    default:
        return "INVALID";
    }
}

/* Writes the definitions that are shown (the debug build's output). */
// FUNCTION: BIONICLE 0x58f910
void ShaderCompilerDictionary::BindOutputBuffer(ShaderCompilerBufferAllocator *out) {
    int i;
    ShaderMacroDefinition *def;
    const char *value;

    for (i = 0; i < program_count; i++) {
        def = programs[i];
        if (def->show) {
            value = def->value;
            if (value == NULL) {
                value = "";
            }
            // STRING: BIONICLE 0x5f06f8
            out->AppendText("#define ");
            out->AppendText(def->name);
            out->AppendText(" ");
            out->AppendText(value);
            out->AppendText("\r\n");
        }
    }
}

/* The components of a register a variable of `count` floats takes from the component `first`. */
// FUNCTION: BIONICLE 0x58f9f0
const char *ShaderRegisterComponents(int first, int count) {
    switch (first) {
    case 0:
        if (count == 1) {
            // STRING: BIONICLE 0x5f0744
            return ".x";
        }
        if (count == 2) {
            // STRING: BIONICLE 0x5f0740
            return ".xy";
        }
        if (count == 3) {
            // STRING: BIONICLE 0x5f0738
            return ".xyz";
        }
        if (count == 4) {
            // STRING: BIONICLE 0x5f0730
            return ".xyzw";
        }
        break;
    case 1:
        if (count == 1) {
            // STRING: BIONICLE 0x5f0724
            return ".y";
        }
        if (count == 2) {
            // STRING: BIONICLE 0x5f0720
            return ".yz";
        }
        if (count == 3) {
            // STRING: BIONICLE 0x5f0718
            return ".yzw";
        }
        return "????";
    case 2:
        if (count == 1) {
            // STRING: BIONICLE 0x5f0714
            return ".z";
        }
        if (count == 2) {
            // STRING: BIONICLE 0x5f0710
            return ".zw";
        }
        return "????";
    case 3:
        if (count == 1) {
            // STRING: BIONICLE 0x5f070c
            return ".w";
        }
        return "????";
    default:
        // STRING: BIONICLE 0x5f0704
        return "??????";
    }
    // STRING: BIONICLE 0x5f0728
    return "????";
}

/* The name a variable is defined under in the generated source (USE_..., written to the
 * dictionary's own buffer). */
// FUNCTION: BIONICLE 0x58faa0
const char *ShaderCompilerDictionary::RenderASTName(ShaderSourceNode *node) {
    buffer.length = 0;
    switch (node->kind) {
    case 0:
        // STRING: BIONICLE 0x5f0768
        buffer.AppendText("USE_");
        buffer.AppendText(node->name);
        break;
    case 1:
        buffer.AppendText("USE_");
        buffer.AppendText(node->name);
        break;
    case 2:
        buffer.AppendText("USE_");
        buffer.AppendText(node->name);
        break;
    case 3:
        // STRING: BIONICLE 0x5f0758
        buffer.AppendText("USE_attribute_");
        buffer.AppendText(node->name);
        break;
    case 4:
    case 5:
        // STRING: BIONICLE 0x5f0748
        buffer.AppendText("USE_uniform_");
        buffer.AppendText(node->name);
        break;
    default:
        break;
    }
    ShaderCompilerBufferAllocator *b = &buffer;
    if (b->length > 0 && b->buffer[b->length - 1] != 0) {
        if (b->length + 1 > b->capacity) {
            b->Resize((b->length * 3 + 3) / 2);
        }
        b->buffer[b->length] = 0;
        b->length++;
    }
    return b->buffer;
}

// FUNCTION: BIONICLE 0x58fb90
ShaderMacroDefinition *ShaderCompilerDictionary::FindDefinition(const char *name) {
    int i;

    for (i = 0; i < program_count; i++) {
        if (strcmp(programs[i]->name, name) == 0) {
            return programs[i];
        }
    }
    return NULL;
}

/* Inserts a variable before the first one that takes fewer registers. */
// FUNCTION: BIONICLE 0x58fc00
void ShaderCompilerDictionary::AddASTDefinition(ShaderSourceNode *node) {
    int i;
    int j;

    for (i = 0; i < definition_count; i++) {
        if (shader_type_order[definitions[i]->type] < shader_type_order[node->type]) {
            for (j = definition_count; j > i; j--) {
                definitions[j] = definitions[j - 1];
            }
            definitions[i] = node;
            definition_count++;
            return;
        }
    }
    definitions[definition_count] = node;
    definition_count++;
}

// FUNCTION: BIONICLE 0x58fc90
ShaderSourceNode *ShaderCompilerDictionary::FindASTExact(const char *name, int kind) {
    int i;
    ShaderSourceNode *d;

    for (i = 0; i < definition_count; i++) {
        d = definitions[i];
        if (d->kind == kind && strcmp(d->name, name) == 0) {
            return d;
        }
    }
    return NULL;
}

/* Adds a #define (or sets the value of one already there). */
static __inline char *ArenaStringInline(const char *s, VirtualStackAllocator *arena) {
    int n = (int)strlen(s);
    char *p = arena->top;

    arena->top = p + n + 1;
    memcpy(p, s, n + 1);
    return p;
}

// FUNCTION: BIONICLE 0x590150
void ShaderCompilerDictionary::AddDefinition(const char *name, const char *value, char show) {
    ShaderMacroDefinition *def;
    char *n;
    char *v;

    def = FindDefinition(name);
    if (def != NULL) {
        if (value != NULL) {
            v = ArenaStringInline(value, &arena_a);
        } else {
            v = NULL;
        }
        def->value = v;
        def->show = show;
        return;
    }
    n = ArenaStringInline(name, &arena_a);
    if (value != NULL) {
        v = ArenaStringInline(value, &arena_a);
    } else {
        v = NULL;
    }
    programs[program_count] = new (arena_a) ShaderMacroDefinition(n, v, show);
    program_count++;
}

extern "C" int NuAToI(const char *s);

/* The condition of an #if: false if it isn't something the dictionary can work out. */
// FUNCTION: BIONICLE 0x58fd10
bool ShaderCompilerDictionary::EvaluateCondition(ShaderExprNode *node, int *result) {
    ShaderMacroDefinition *last;
    int a;
    int b;
    const char *text;
    const char *value;
    ShaderMacroDefinition *def;

    while (strcmp(node->text, "defined") != 0) {
        // STRING: BIONICLE 0x5f0778
        if (strcmp(node->text, "\x80") != 0) {
            goto other;
        }
        node = node->left;
    }
    def = FindDefinition(node->left->left->text);
    *result = def != NULL;
    return true;

other:
    if (strcmp(node->text, "!") == 0) {
        if (EvaluateCondition(node->left, result)) {
            *result = *result == 0;
            return true;
        }
        return false;
    }
    // STRING: BIONICLE 0x5f0774
    if (strcmp(node->text, "&&") == 0) {
        if (EvaluateCondition(node->left, &a) && EvaluateCondition(node->right, &b)) {
            *result = a != 0 && b != 0;
            return true;
        }
        return false;
    }
    // STRING: BIONICLE 0x5f0770
    if (strcmp(node->text, "||") == 0) {
        if (EvaluateCondition(node->left, &a) && a != 0) {
            *result = a;
            return true;
        }
        if (EvaluateCondition(node->right, &b)) {
            *result = b;
            return true;
        }
        return false;
    }
    // STRING: BIONICLE 0x5dad74
    if (strcmp(node->text, "==") == 0) {
        if (EvaluateCondition(node->left, &a) && EvaluateCondition(node->right, &b)) {
            *result = a == b;
            return true;
        }
        return false;
    }
    if (strcmp(node->text, "<=") == 0) {
        if (EvaluateCondition(node->left, &a) && EvaluateCondition(node->right, &b)) {
            *result = a <= b;
            return true;
        }
        return false;
    }
    if (strcmp(node->text, ">=") == 0) {
        if (EvaluateCondition(node->left, &a) && EvaluateCondition(node->right, &b)) {
            *result = a >= b;
            return true;
        }
        return false;
    }
    if (strcmp(node->text, "<") == 0) {
        if (EvaluateCondition(node->left, &a) && EvaluateCondition(node->right, &b)) {
            *result = a < b;
            return true;
        }
        return false;
    }
    if (strcmp(node->text, ">") == 0) {
        if (EvaluateCondition(node->left, &a) && EvaluateCondition(node->right, &b)) {
            *result = a > b;
            return true;
        }
        return false;
    }
    if (strcmp(node->text, "!=") == 0) {
        if (EvaluateCondition(node->left, &a) && EvaluateCondition(node->right, &b)) {
            *result = a != b;
            return true;
        }
        return false;
    }
    ((ShaderLexicalTokenPredicate *)&reader)->IsSpecialToken(node->text);
    text = node->text;
    def = FindDefinition(text);
    if (def != NULL) {
    again:
        last = FindDefinition(def->value);
        while (last != NULL) {
            def = last;
            goto again;
        }
    }
    value = def != NULL ? def->value : text;
    if (value != NULL && IsNumericToken(value)) {
        *result = NuAToI(value);
        return true;
    }
    return false;
}

/* The uniforms (kind 4 and 5) the source uses, as #defines and declarations. */
// FUNCTION: BIONICLE 0x590270
void ShaderCompilerDictionary::EmitProgram(ShaderCompilerBufferAllocator *out) {
    char reg[64];
    char array[64];
    int i;
    ShaderSourceNode *n;
    const char *name;
    const char *shared;
    const char *colon;
    const char *semantic;
    const char *type_name;
    PCSHADERSEMANTIC *found;

    for (i = 0; i < definition_count; i++) {
        n = definitions[i];
        if (n->kind == 5 || (n->kind == 4 && n->uses > 0 && FindDefinition(n->name) == NULL)) {
            name = RenderASTName(n);
            out->AppendText("#define ");
            out->AppendText(name);
            out->AppendText("\r\n");
            AddDefinition(name, 0, 0);
            if (n->type != 14) {
                if (shared_uniforms && n->kind == 5) {
                    // STRING: BIONICLE 0x5f0798
                    shared = "shared ";
                } else {
                    shared = "";
                }
                if (n->array_size >= 0) {
                    // STRING: BIONICLE 0x5f0790
                    sprintf(array, "[%d] ", n->array_size);
                } else {
                    array[0] = 0;
                }
                if (register_semantics) {
                    // STRING: BIONICLE 0x5f078c
                    colon = ": ";
                    semantic = n->SemanticName();
                } else {
                    colon = "";
                    semantic = "";
                }
                if (n->semantic == 0 && (found = ShaderManagerFindSemanticByName(n->name)) != NULL && found->unknown_10 >= 0 && (profile_a == 4 || profile_a == 5)) {
                    sprintf(reg, register_format, found->unknown_10);
                } else {
                    reg[0] = 0;
                }
                type_name = shader_type_names[n->type];
                out->AppendText(shared);
                // STRING: BIONICLE 0x5f0780
                out->AppendText("uniform ");
                out->AppendText(type_name);
                out->AppendText(" ");
                out->AppendText(n->name);
                out->AppendText(array);
                out->AppendText(colon);
                out->AppendText(semantic);
                out->AppendText(reg);
                // STRING: BIONICLE 0x5f077c
                out->AppendText(";\r\n");
            }
        }
    }
}

/* The vertex shader's input structure. */
// FUNCTION: BIONICLE 0x5904a0
void ShaderCompilerDictionary::EmitVertexInput(ShaderCompilerBufferAllocator *out) {
    char array[64];
    int i;
    ShaderSourceNode *n;
    const char *name;

    // STRING: BIONICLE 0x5f07b4
    out->AppendText("struct VertexInput { \r\n");
    for (i = 0; i < definition_count; i++) {
        n = definitions[i];
        if (n->kind == 3 && n->uses > 0) {
            if (n->array_size >= 0) {
                sprintf(array, "[%d] ", n->array_size);
            } else {
                array[0] = 0;
            }
            name = RenderASTName(n);
            // STRING: BIONICLE 0x5f07a8
            out->AppendText("\t#define ");
            out->AppendText(name);
            out->AppendText("\r\n");
            AddDefinition(name, 0, 0);
            name = shader_type_names[n->type];
            out->AppendText("\t");
            out->AppendText(name);
            out->AppendText(" ");
            out->AppendText(n->name);
            out->AppendText(array);
            out->AppendText(": ");
            out->AppendText(n->SemanticName());
            out->AppendText(";\r\n");
        }
    }
    // STRING: BIONICLE 0x5f07a0
    out->AppendText("};\r\n");
}

// FUNCTION: BIONICLE 0x590c40
void ShaderCompilerDictionary::EmitType(ShaderCompilerBufferAllocator *out) {
    int i;
    ShaderSourceNode *n;
    const char *name;

    for (i = 0; i < definition_count; i++) {
        n = definitions[i];
        if (n->kind == 0 && n->uses > 0) {
            name = RenderASTName(n);
            out->AppendText("#define ");
            out->AppendText(name);
            out->AppendText("\r\n");
            AddDefinition(name, 0, 0);
            out->AppendText(shader_type_names[n->type]);
            out->AppendText(" ");
            out->AppendText(n->name);
            out->AppendText(";\r\n");
        }
    }
}

// FUNCTION: BIONICLE 0x590d20
void ShaderCompilerDictionary::EmitRegister(ShaderCompilerBufferAllocator *out) {
    int i;
    ShaderSourceNode *n;
    const char *name;

    for (i = 0; i < definition_count; i++) {
        n = definitions[i];
        if (n->kind == 1 && n->uses > 0) {
            name = RenderASTName(n);
            out->AppendText("#define ");
            out->AppendText(name);
            out->AppendText("\r\n");
            AddDefinition(name, 0, 0);
            out->AppendText(shader_type_names[n->type]);
            out->AppendText(" ");
            out->AppendText(n->name);
            if (n->semantic != 1) {
                // STRING: BIONICLE 0x5cf674
                out->AppendText(":");
                out->AppendText(n->SemanticName());
            }
            out->AppendText(";\r\n");
        }
    }
}

/* Walks the parsed nodes: #define and #if are worked out, text and declarations written to
 * `out`. */
// FUNCTION: BIONICLE 0x590e30
void ShaderCompilerDictionary::Expand(ShaderNode *nodes, ShaderCompilerBufferAllocator *out) {
    ShaderCompilerBufferAllocator *saved;
    saved = output;
    ShaderNode *n;
    int result;
    ShaderMacroDefinition *def;
    ShaderSourceNode *ast;
    const char *name;
    const char *value;
    int depth;

    output = out;
    if (nodes != NULL) {
    for (n = nodes;;) {
        switch (n->kind) {
        case SHNODE_BRANCH: {
            ShaderNodeBranch *b = (ShaderNodeBranch *)n;

            if (!EvaluateCondition(b->condition, &result) || result == 0) {
                if (b->if_false != NULL) {
                    Expand(b->if_false, out);
                }
            } else {
                Expand(b->if_true, out);
            }
            break;
        }
        case SHNODE_DEFINE: {
            ShaderNodeDefine *d = (ShaderNodeDefine *)n;

            AddDefinition(d->name, d->value, 0);
            if (!hide_definitions && out != NULL) {
                value = d->value ? d->value : "";
                out->AppendText("#define ");
                out->AppendText(d->name);
                out->AppendText(" ");
                out->AppendText(value);
                out->AppendText("\r\n");
            }
            break;
        }
        case SHNODE_UNDEF:
            if (out != NULL) {
                // STRING: BIONICLE 0x5f091c
                out->AppendText("#undef ");
                out->AppendText(((ShaderNodeUndef *)n)->name);
                out->AppendText("\r\n");
            }
            break;
        case SHNODE_DECLARE: {
            ShaderNodeDeclare *d = (ShaderNodeDeclare *)n;

            if (FindASTExact(d->name, d->var_kind) == NULL) {
                char *copy_name = ArenaCopyString(d->name, &arena_b);
                char *copy_sem;

                if (d->semantic != NULL) {
                    copy_sem = ArenaCopyString(d->semantic, &arena_b);
                } else {
                    copy_sem = NULL;
                }
                ShaderSourceNode *fresh = new (arena_b) ShaderSourceNode(d->var_kind, d->type, d->array_size, copy_name, d->semantic_id, copy_sem, d->unknown_20);

                AddASTDefinition(fresh);
            }
            break;
        }
        case SHNODE_USE: {
            ShaderNodeUse *u = (ShaderNodeUse *)n;

            name = u->name;
            for (depth = u->depth; depth > 0; depth--) {
                def = FindDefinition(name);
                name = def->value;
            }
            ast = FindASTExact(name, u->flags);
            if (ast == NULL && u->flags == 4) {
                ast = FindASTExact(name, 5);
            }
            if (ast != NULL) {
                ast->uses++;
                const char *rendered = RenderASTName(ast);
                AddDefinition(rendered, 0, 0);
            }
            break;
        }
        case SHNODE_SHOW:
            hide_definitions = ((ShaderNodeShow *)n)->show == 0;
            break;
        case SHNODE_EMIT:
            if (out != NULL) {
                if (((ShaderNodeEmit *)n)->flags == 4) {
                    EmitProgram(out);
                } else if (((ShaderNodeEmit *)n)->flags == 3) {
                    EmitVertexInput(out);
                } else if (((ShaderNodeEmit *)n)->flags == 2) {
                    EmitAttribute(out);
                } else if (((ShaderNodeEmit *)n)->flags == 0) {
                    EmitType(out);
                } else if (((ShaderNodeEmit *)n)->flags == 1) {
                    EmitRegister(out);
                }
            }
            break;
        case SHNODE_TEXT:
            if (out != NULL) {
                out->AppendBytes(((ShaderNodeText *)n)->text, ((ShaderNodeText *)n)->length);
            }
            break;
        }
        n = n->next;
        if (n == NULL) {
            break;
        }
    }
    }
    output = saved;
}

/* The whole of the generated declarations: #defines, the uniforms, the vertex input, the
 * attributes, the fragment output and the type and register definitions. */
// FUNCTION: BIONICLE 0x591100
void ShaderCompilerDictionary::EmitDeclarations(ShaderCompilerBufferAllocator *out) {
    int i;
    ShaderMacroDefinition *def;
    const char *value;

    for (i = 0; i < program_count; i++) {
        def = programs[i];
        value = def->value ? def->value : "";
        out->AppendText("#define ");
        out->AppendText(def->name);
        out->AppendText(" ");
        out->AppendText(value);
        out->AppendText("\r\n");
    }
    EmitProgram(out);
    EmitVertexInput(out);
    EmitAttribute(out);
    // STRING: BIONICLE 0x5f099c
    out->AppendText("struct FragmentOutput {\r\n");
    // STRING: BIONICLE 0x5f0968
    out->AppendText("\tfloat4 color[RENDER_TARGET_COUNT_VAR]\t:COLOR0;\r\n");
    out->AppendText("};\r\n");
    // STRING: BIONICLE 0x5f0954
    out->AppendText("VertexInput vin;\r\n");
    // STRING: BIONICLE 0x5f093c
    out->AppendText("VertexOutput vout;\r\n");
    // STRING: BIONICLE 0x5f0924
    out->AppendText("FragmentOutput fout;\r\n");
    EmitType(out);
    EmitRegister(out);
}

/* The vertex shader's output structure: position, colours, fog and the texture coordinate
 * registers the variables are packed into. */
// FUNCTION: BIONICLE 0x590600
void ShaderCompilerDictionary::EmitAttribute(ShaderCompilerBufferAllocator *out) {
    int slots[16] = {0};
    const char *texcoord[16];
    const char *floats[4];
    int colour;
    int count;
    bool wrapped;
    int i;
    int j;
    int slot;
    int regs;
    ShaderSourceNode *n;
    const char *name;
    const char *tname;

    colour = 0;
    count = 0;
    wrapped = false;
    // STRING: BIONICLE 0x5f08f4
    texcoord[0] = "texcoord0";
    // STRING: BIONICLE 0x5f08e8
    texcoord[1] = "texcoord1";
    // STRING: BIONICLE 0x5f08dc
    texcoord[2] = "texcoord2";
    // STRING: BIONICLE 0x5f08d0
    texcoord[3] = "texcoord3";
    // STRING: BIONICLE 0x5f08c4
    texcoord[4] = "texcoord4";
    // STRING: BIONICLE 0x5f08b8
    texcoord[5] = "texcoord5";
    // STRING: BIONICLE 0x5f08ac
    texcoord[6] = "texcoord6";
    // STRING: BIONICLE 0x5f08a0
    texcoord[7] = "texcoord7";
    // STRING: BIONICLE 0x5f0894
    texcoord[8] = "texcoord8";
    // STRING: BIONICLE 0x5f0888
    texcoord[9] = "texcoord9";
    // STRING: BIONICLE 0x5f087c
    texcoord[10] = "texcoord10";
    // STRING: BIONICLE 0x5f0870
    texcoord[11] = "texcoord11";
    // STRING: BIONICLE 0x5f0864
    texcoord[12] = "texcoord12";
    // STRING: BIONICLE 0x5f0858
    texcoord[13] = "texcoord13";
    // STRING: BIONICLE 0x5f084c
    texcoord[14] = "texcoord14";
    // STRING: BIONICLE 0x5f0840
    texcoord[15] = "texcoord15";
    // STRING: BIONICLE 0x5f0900
    out->AppendText("struct VertexOutput { \r\n");
    for (i = 0; i < definition_count; i++) {
        n = definitions[i];
        if (n->kind != 2 || n->uses <= 0) {
            continue;
        }
        name = RenderASTName(n);
        out->AppendText("\t#define ");
        out->AppendText(name);
        out->AppendText("\r\n");
        AddDefinition(name, 0, 0);
        switch (n->semantic) {
        case 0xb:
            out->AppendText("\t#define ");
            out->AppendText(n->name);
            out->AppendText(" vout._");
            out->AppendText(n->name);
            out->AppendText("\r\n");
            // STRING: BIONICLE 0x5f082c
            out->AppendText("\tfloat _");
            out->AppendText(n->name);
            // STRING: BIONICLE 0x5f0820
            out->AppendText(": FOG;\r\n");
            AddDefinition(n->name, n->name, 0);
            count++;
            break;
        case 8:
            if (colour < profile_c) {
                out->AppendText("\t#define ");
                out->AppendText(n->name);
                out->AppendText(" vout._");
                out->AppendText(n->name);
                out->AppendText("\r\n");
                tname = shader_type_names[n->type];
                out->AppendText("\t");
                out->AppendText(tname);
                // STRING: BIONICLE 0x5f081c
                out->AppendText(" _");
                out->AppendText(n->name);
                // STRING: BIONICLE 0x5f0814
                out->AppendText(": COLOR");
                out->AppendInt(colour);
                colour++;
                out->AppendText(";\r\n");
                AddDefinition(n->name, n->name, 0);
                count++;
                continue;
            }
            goto texcoord_x;
        case 0xc:
        texcoord_x:
            slot = -1;
            for (j = 0; j < profile_b; j++) {
                if (slots[j] == 0) {
                    slots[j] += shader_type_order[n->type];
                    count++;
                    slot = j;
                    break;
                }
            }
            regs = shader_type_order[n->type];
            out->AppendText("\t#define ");
            out->AppendText(n->name);
            // STRING: BIONICLE 0x5f080c
            out->AppendText(" vout.");
            out->AppendText(texcoord[slot]);
            out->AppendText(ShaderRegisterComponents(slots[slot] - regs, regs));
            out->AppendText("\r\n");
            AddDefinition(n->name, n->name, 0);
            continue;
        case 2:
            out->AppendText("\t#define ");
            out->AppendText(n->name);
            // STRING: BIONICLE 0x5f0838
            out->AppendText(" vout._");
            out->AppendText(n->name);
            out->AppendText("\r\n");
            // STRING: BIONICLE 0x5f0800
            out->AppendText("\tfloat4 _");
            out->AppendText(n->name);
            // STRING: BIONICLE 0x5f07f0
            out->AppendText(": POSITION;\r\n");
            AddDefinition(n->name, n->name, 0);
            count++;
            continue;
        case 4:
            out->AppendText("\t#define ");
            out->AppendText(n->name);
            out->AppendText(" vout._");
            out->AppendText(n->name);
            out->AppendText("\r\n");
            out->AppendText("\tfloat4 _");
            out->AppendText(n->name);
            // STRING: BIONICLE 0x5f07e4
            out->AppendText(": VPOS;\r\n");
            AddDefinition(n->name, n->name, 0);
            continue;
        default:
            continue;
        }
    }
    for (i = 0; i < definition_count; i++) {
        n = definitions[i];
        if (n->kind == 2 && n->uses > 0 && n->semantic == 1) {
            int slot = -1;
            if (!wrapped) {
                for (j = 0; j < profile_b; j++) {
                    if (slots[j] == 0) {
                        slots[j] += shader_type_order[n->type];
                        count++;
                        slot = j;
                        if (j != -1) {
                            wrapped = false;
                            if (count < 0xb) {
                                goto check_slot;
                            }
                        }
                        break;
                    }
                }
                wrapped = true;
            }
        check_slot:
            if (slot == -1) {
                for (j = 0; j < 16; j++) {
                    if (4 - slots[j] >= shader_type_order[n->type]) {
                        slots[j] += shader_type_order[n->type];
                        slot = j;
                        break;
                    }
                }
            }
            regs = shader_type_order[n->type];
            out->AppendText("\t#define ");
            out->AppendText(n->name);
            out->AppendText(" vout.");
            out->AppendText(texcoord[slot]);
            out->AppendText(ShaderRegisterComponents(slots[slot] - regs, regs));
            out->AppendText("\r\n");
            AddDefinition(n->name, texcoord[slot], 0);
        }
    }
    // STRING: BIONICLE 0x5f05a8
    floats[0] = "float1";
    // STRING: BIONICLE 0x5f05a0
    floats[1] = "float2";
    // STRING: BIONICLE 0x5f0598
    floats[2] = "float3";
    // STRING: BIONICLE 0x5f0590
    floats[3] = "float4";
    for (i = 0; i < 16; i++) {
        if (slots[i] > 0) {
            out->AppendText("\t");
            out->AppendText(floats[slots[i] - 1]);
            // STRING: BIONICLE 0x5f07d8
            out->AppendText(" texcoord");
            out->AppendInt(i);
            // STRING: BIONICLE 0x5f07cc
            out->AppendText(": TEXCOORD");
            out->AppendInt(i);
            out->AppendText(";\r\n");
        }
    }
    out->AppendText("};\r\n");
}
