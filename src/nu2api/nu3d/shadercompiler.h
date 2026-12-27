#ifndef SHADERCOMPILER_H
#define SHADERCOMPILER_H

#include <stddef.h>
#include <vector>

#include <string.h>

#include "nushader.h"

/* The shader builder (the compiler and its dictionary, parser and lexer) and the manager
 * that owns one. Names after opensagadev/saga-pc's shader_compiler.cpp, shader_dictionary.cpp,
 * shader_parser.cpp and shader_lexical.cpp; layouts ours, from the PC build's assembly. */

/* The character class table the lexer uses (shader_lexical.cpp, 0x594060). */
void ShaderLexicalClassesInit(void);

#ifdef __clang__
/* A character's entry in that table where the original's layout has it, the bytes before the table
 * included (port builds; shader_lexical.cpp, docs/linux.md 1.22). */
signed char *ShaderLexicalClassEntry(int c);
#endif

/* A piece of the shader source: not terminated. */
struct ShaderLexicalSlice {
    const char *text;
    int length;

    bool Equals(const char *s);
    char *HeapCopy(void);
    char *ArenaCopy(VirtualStackAllocator *arena);
    int AsInteger(void);
};

/* Splits the source into tokens (the position is the caller's). Constructing one makes
 * sure the character classes are set up. */
struct ShaderLexicalReader {
    ShaderLexicalReader(void) {
        ShaderLexicalClassesInit();
    }
    /* The next token of the source from the position (the position moves past it); false at
     * the end. */
    bool Next(ShaderLexicalSlice *source, int *pos, ShaderLexicalSlice *token);
};

/* Placement new over the builder's arena. */
#ifdef __clang__ /* cl 7.1 takes a static operator new at namespace scope; clang wants it extern (inline) */
__inline void *operator new(size_t size, VirtualStackAllocator &arena) {
#else
static __inline void *operator new(size_t size, VirtualStackAllocator &arena) {
#endif
    char *p = arena.top;

    arena.top = p + size;
    return p;
}

/* Empty, and called from the unwind funclets of `new (arena)` expressions (the original's is
 * the exe-wide empty function). */
inline __declspec(noinline) void operator delete(void *p, VirtualStackAllocator &arena) {
}


/* How tightly a condition's operator binds (shader_lexical.cpp). */
int ShaderConditionPrecedence(const char *op);

/* The semantic a declaration's keyword names (0 for none). */
int ShaderDeclarationSemantic(ShaderLexicalSlice *s);

struct ShaderLexicalTokenPredicate {
    int IsSpecialToken(const char *token);
};

struct ShaderNode;

/* A #define of the shader being built: its name, value (NULL for none) and whether it is
 * written out with the shader's text. */
struct ShaderMacroDefinition {
    char *name;
    char *value;
    char show;

    ShaderMacroDefinition(char *n, char *v, char s) : name(n), value(v), show(s) {
    }
};

/* A variable of the shader's source (a declaration the dictionary kept): kind 0 to 5 (0 and 1
 * the fragment-side ones, 2 vertex output, 3 vertex input, 4 and 5 uniforms), its type (an index
 * into shader_type_names), array size (-1 for none) and register semantic. */
struct ShaderSourceNode {
    int kind;
    int type;
    int array_size;
    char *name;
    int semantic;
    char *custom_semantic; /* the semantic's name when it has none of its own */
    int unknown_18;
    int uses; /* how often the shader's source refers to it */

    // FUNCTION: BIONICLE 0x58f600
    ShaderSourceNode(int k, int t, int a, char *n, int s, char *c, int u) : kind(k), type(t), array_size(a), name(n), semantic(s), custom_semantic(c), unknown_18(u), uses(0) {
    }
    const char *SemanticName(void);
};

/* The shader source's #if conditions: a tree of operators and operands. */
struct ShaderExprNode {
    ShaderExprNode *left;
    ShaderExprNode *right;
    char *text;

    ShaderExprNode(char *t) : left(0), right(0), text(t) {
    }
    ShaderExprNode *AppendOperand(ShaderExprNode *operand);
};

char *ArenaCopyString(const char *s, VirtualStackAllocator *arena);
extern const char *shader_type_names[]; /* 0x638f88 */
extern int shader_type_order[];         /* 0x5f05c4: the registers a type takes */

/* The definitions a shader's source is expanded with. */
struct ShaderCompilerDictionary {
    ShaderMacroDefinition *programs[300];
    int program_count; /* 0x4b0 */
    ShaderSourceNode *definitions[180]; /* 0x4b4 */
    int definition_count; /* 0x784 */
    VirtualStackAllocator arena_a; /* 0x788: 0x3000 bytes (macros and names) */
    VirtualStackAllocator arena_b; /* 0x798: 0x2800 bytes (the variables) */
    char unknown_7a8;
    char hide_definitions; /* 0x7a9: #define nodes are not written out */
    char unknown_7aa;
    char shared_uniforms; /* 0x7ab: uniforms of kind 5 are `shared` */
    char register_semantics; /* 0x7ac: variables have the semantic written out */
    const char *register_format; /* 0x7b0: sprintf format for a register number */
    int force_mode; /* 0x7b4 */
    int profile_a;  /* 0x7b8: SetProfile's arguments (the shader model) */
    int profile_b;  /* the interpolators */
    int profile_c;  /* the colour interpolators */
    ShaderCompilerBufferAllocator buffer; /* 0x7c4: 0x50 bytes */
    ShaderCompilerBufferAllocator *output; /* 0x7d4: what Expand writes to */
    ShaderLexicalReader reader; /* 0x7d8 */

    ShaderCompilerDictionary(VirtualStackAllocator &parent, int mode);
    ~ShaderCompilerDictionary(void);
    void SetProfile(int a, int b, int c);
    void SetForceMode(int mode);
    bool IsNumericToken(const char *token);
    void ResetExpansionState(void);
    void BindOutputBuffer(ShaderCompilerBufferAllocator *out);
    const char *RenderASTName(ShaderSourceNode *node);
    ShaderMacroDefinition *FindDefinition(const char *name);
    void AddASTDefinition(ShaderSourceNode *node);
    ShaderSourceNode *FindASTExact(const char *name, int kind);
    bool EvaluateCondition(ShaderExprNode *node, int *result);
    void AddDefinition(const char *name, const char *value, char show);
    void EmitProgram(ShaderCompilerBufferAllocator *out);
    void EmitVertexInput(ShaderCompilerBufferAllocator *out);
    void EmitAttribute(ShaderCompilerBufferAllocator *out);
    void EmitType(ShaderCompilerBufferAllocator *out);
    void EmitRegister(ShaderCompilerBufferAllocator *out);
    void Expand(ShaderNode *nodes, ShaderCompilerBufferAllocator *out);
    void EmitDeclarations(ShaderCompilerBufferAllocator *out);
};

/* What the parser makes of a shader source: a list of nodes in the parser's arena. */
enum ShaderNodeKind {
    SHNODE_BRANCH = 0,
    SHNODE_DEFINE = 1,
    SHNODE_UNDEF = 2,
    SHNODE_DECLARE = 3,
    SHNODE_USE = 4,
    SHNODE_SHOW = 5,
    SHNODE_EMIT = 6,
    SHNODE_TEXT = 7,
};

struct ShaderNode {
    int kind;
    ShaderNode *next;

    ShaderNode(void) {
    }
    /* Kind and next link first, as the original's node constructors store them. */
    ShaderNode(int k) : kind(k), next(0) {
    }
};

/* #if: the nodes of the branch taken and not taken, and the condition's expression. */
struct ShaderNodeBranch : ShaderNode {
    ShaderNode *if_true;  /* 0x08 */
    ShaderNode *if_false; /* 0x0c */
    ShaderExprNode *condition; /* 0x10 */

    ShaderNodeBranch(ShaderExprNode *cond) : if_true(0), if_false(0), condition(cond) {
        kind = SHNODE_BRANCH;
        next = 0;
    }
};

struct ShaderNodeDefine : ShaderNode {
    char *name;  /* 0x08 */
    char *value; /* 0x0c: NULL for none */

    ShaderNodeDefine(char *n, char *v) : ShaderNode(SHNODE_DEFINE), name(n), value(v) {
    }
};

struct ShaderNodeUndef : ShaderNode {
    char *name; /* 0x08 */

    ShaderNodeUndef(char *n) : ShaderNode(SHNODE_UNDEF), name(n) {
    }
};

struct ShaderNodeDeclare : ShaderNode {
    int var_kind; /* 0x08: as ShaderSourceNode's */
    int type;
    int array_size;
    char *name; /* 0x14 */
    int semantic_id;
    char *semantic; /* 0x1c: NULL for none */
    int unknown_20;

    ShaderNodeDeclare(int a, int b, int c, char *n, int d, char *sem, int e) : ShaderNode(SHNODE_DECLARE), var_kind(a), type(b), array_size(c), name(n), semantic_id(d), semantic(sem), unknown_20(e) {
    }
};

struct ShaderNodeUse : ShaderNode {
    int flags;  /* 0x08 */
    int depth;  /* 0x0c */
    char *name; /* 0x10 */

    ShaderNodeUse(int f, int d, char *n) : ShaderNode(SHNODE_USE), flags(f), depth(d), name(n) {
    }
};

struct ShaderNodeShow : ShaderNode {
    char show; /* 0x08 */

    ShaderNodeShow(char s) : ShaderNode(SHNODE_SHOW), show(s) {
    }
};

struct ShaderNodeEmit : ShaderNode {
    int flags; /* 0x08 */

    ShaderNodeEmit(int f) : ShaderNode(SHNODE_EMIT), flags(f) {
    }
};

struct ShaderNodeText : ShaderNode {
    char *text; /* 0x08 */
    int length; /* 0x0c */

    ShaderNodeText(char *t, int n) : text(t), length(n) {
        kind = SHNODE_TEXT;
        next = 0;
    }
};

/* A file #include has read: its name and its text. */
struct ShaderIncludeFile {
    char *name;
    ShaderCompilerBufferAllocator data;

    ShaderIncludeFile(const char *n, int size) : name(_strdup(n)), data(size, true) {
    }
    /* Frees the name, then destructs the text. */
    void Release(void);
};

/* Turns the source (with #define, #if, ... lines and nu2_ declarations) into nodes. */
struct ShaderCompilerParser {
    char include_dirs[0x100];
    std::vector<ShaderCompilerBufferAllocator *> includes; /* 0x100 */
    ShaderLexicalReader reader; /* 0x110 */
    ShaderNode *head;      /* 0x114: the first node */
    ShaderNode **tail;     /* 0x118: where the next node's pointer goes */
    VirtualStackAllocator *arena; /* 0x11c */
    char emit;             /* 0x120: copy lines that aren't directives into the text */
    ShaderCompilerBufferAllocator text; /* 0x124: the text since the last node */
    ShaderNode *branches[100]; /* 0x134 */
    int branch_count;      /* 0x2c4 */
    ShaderNode *scopes[100];   /* 0x2c8 */
    int scope_count;       /* 0x458 */

    ShaderCompilerParser(void);
    ~ShaderCompilerParser(void);
    void SetIncludeDirectories(const char *dirs);
    void ClearIncludes(void);
    ShaderNode *Parse(ShaderCompilerBufferAllocator *source, int offset, char emit_text, VirtualStackAllocator *memory);
    void LoadSourceLines(ShaderCompilerBufferAllocator *source, int offset);
    void FlushText(void);
    void DefineMacro(const char *name, const char *value);
    void UndefineMacro(const char *name);
    void BeginIf(ShaderExprNode *condition);
    void BeginElse(void);
    void BeginElseIf(ShaderExprNode *condition);
    void EndIf(void);
    void SetShowDefinitions(int show);
    void UseDeclaration(int flags, int depth, const char *name);
    void AddDeclaration(int a, int b, int c, const char *name, int d, const char *semantic, int e);
    void EmitDeclarations(int flags);
    void ProcessDirective(ShaderCompilerBufferAllocator *line, int *pos);
    ShaderExprNode *ParseExpression(ShaderCompilerBufferAllocator *line, int *pos);
    void ParseDeclaration(ShaderCompilerBufferAllocator *line, int *pos);
    ShaderCompilerBufferAllocator *LoadInclude(const char *name);
};

/* The shader compiler: a dictionary and the buffers the source is built in. */
// VTABLE: BIONICLE 0x5ef764
struct ShaderCompilerBase {
    char unknown_04;
    char save_dir[0x100]; /* 0x05 */
    char include_dirs[0x103];
    int unknown_208;
    NUSHADER_INTPTR unknown_20c; /* the parsed nodes (a ShaderNode *) */
    ShaderCompilerDictionary dict; /* 0x210 */
    ShaderCompilerBufferAllocator out;  /* 0x9ec */
    VirtualStackAllocator stack;        /* 0x9fc */
    ShaderCompilerBufferAllocator text; /* 0xa0c */

    ShaderCompilerBase(VirtualStackAllocator &arena, bool owns, int mode);
    virtual ~ShaderCompilerBase(void);
    virtual void SetIncludeDirectories(const char *dirs);
    virtual void SetSaveDirectory(const char *dir);
    virtual void SetProfile(int a, int b, int c);
    virtual void SetForceMode(int mode);
    /* Makes a filter view of the description and has Configure fill the dictionary for it. */
    virtual void Prepare(struct nushadermtldesc_s *desc, ShaderCompilerDictionary *definitions);
    /* Adds the definitions a shader of the filter view needs. */
    virtual void Configure(PC_SHADER_MATERIAL_FILTER_VIEW *filter, ShaderCompilerDictionary *definitions);
    const char *CompileEffect(PC_SHADER_MATERIAL_FILTER_VIEW *filter, int *length);
    bool LoadFile(const char *data, int length);
    ShaderNode *ParseFile(const char *data, int length, ShaderCompilerBufferAllocator *buffer, int offset, VirtualStackAllocator *arena);
    int CompileToBuffer(const char *source, int length, NUSHADER_INTPTR a, int b); /* a: the buffer */
    /* Writes the default value of one of a description's shader parameters (by number) as HLSL. */
    void ShaderParameterDefault(struct nushadermtldesc_s *desc, int id, char *out, int unused);
};

/* The Direct3D 9 builder: the shaders are HLSL (vtable 0x5ef780). */
// VTABLE: BIONICLE 0x5ef780
struct ShaderCompilerHLSLPc : ShaderCompilerBase {
    ShaderCompilerHLSLPc(VirtualStackAllocator &arena, bool owns, int mode) : ShaderCompilerBase(arena, owns, mode) {
    }
    virtual void Configure(PC_SHADER_MATERIAL_FILTER_VIEW *filter, ShaderCompilerDictionary *definitions);
    virtual void Build(PC_SHADER_MATERIAL_FILTER_VIEW *filter, NUSHADER_INTPTR a, int *result, int c, int d);
};

/* The shader cache with the shader builder behind it (vtable 0x5ef800). */
// VTABLE: BIONICLE 0x5ef800
struct ShaderManagerHLSLPc : PC_SHADER_MANAGER_VIEW {
    ShaderCompilerHLSLPc *hlsl; /* 0x9c40c */

    ShaderManagerHLSLPc(VirtualStackAllocator *arena);
    virtual ~ShaderManagerHLSLPc(void);
    virtual bool CreateShader(NUSHADER_INTPTR a, NUSHADER_INTPTR b, int c, PCSHADEROBJECT *slot);
    virtual void AdaptDescriptor(NUSHADER_INTPTR desc);
    void SetUniformValues(int semantic, const float *values);
};

/* The index of the shader parameter with a name, or NULL (a pointer into the table). */
PCSHADERSEMANTIC *ShaderManagerFindSemanticByName(const char *name);

#endif
