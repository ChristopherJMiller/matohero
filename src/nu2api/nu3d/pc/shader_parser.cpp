#include <stdlib.h>
#include <string.h>

extern "C" {
#include "nufile.h"
#include "nustring.h"
}
#include "shadercompiler.h"

/* The shader builder's parser (names after opensagadev/saga-pc's shader_parser.cpp, written
 * from our own assembly). */

// FUNCTION: BIONICLE 0x591960
void ShaderCompilerBufferAllocator::Release(void) {
    if (buffer != NULL) {
        free(buffer);
        buffer = NULL;
    }
    this->~ShaderCompilerBufferAllocator();
}

// FUNCTION: BIONICLE 0x5915d0
void ShaderCompilerParser::SetIncludeDirectories(const char *dirs) {
    strcpy(include_dirs, dirs);
}

/* Frees the files #include has read. */
// FUNCTION: BIONICLE 0x5932e0
void ShaderCompilerParser::ClearIncludes(void) {
    typedef std::vector<ShaderCompilerBufferAllocator *> IncludeList;
    IncludeList::iterator it;

    for (it = includes.begin(); it < includes.end(); it++) {
        ShaderCompilerBufferAllocator *file = *it;
        if (file != NULL) {
            file->Release();
            operator delete(file);
        }
    }
    includes.~IncludeList();
}

// FUNCTION: BIONICLE 0x593790
ShaderCompilerParser::ShaderCompilerParser(void) : text(0x800, true) {
    include_dirs[0] = 0;
    head = NULL;
    tail = NULL;
    emit = 0;
    arena = NULL;
    memset(branches, 0, sizeof(branches));
    branch_count = 0;
    memset(scopes, 0, sizeof(scopes));
    scope_count = 0;
}

// FUNCTION: BIONICLE 0x5933f0
ShaderCompilerParser::~ShaderCompilerParser(void) {
    ClearIncludes();
}

/* Moves the text read since the last node into a node of its own. */
// FUNCTION: BIONICLE 0x591b10
void ShaderCompilerParser::FlushText(void) {
    int length = text.length;
    char *copy;
    ShaderNodeText *node;

    if (length > 0) {
        copy = arena->top;
        arena->top = copy + length;
        memcpy(copy, text.buffer, length);
        node = new (*arena) ShaderNodeText(copy, length);
        if (tail == NULL) {
            text.length = 0;
            head = node;
            tail = &node->next;
            return;
        }
        *tail = node;
        text.length = 0;
        tail = &node->next;
    }
}

/* Parses a source into nodes (the list's head), reading from the offset. */
// FUNCTION: BIONICLE 0x591be0
ShaderNode *ShaderCompilerParser::Parse(ShaderCompilerBufferAllocator *source, int offset, char emit_text, VirtualStackAllocator *memory) {
    arena = memory;
    emit = emit_text;
    head = NULL;
    tail = NULL;
    branch_count = 0;
    scope_count = 0;
    LoadSourceLines(source, offset);
    FlushText();
    arena = NULL;
    emit = 0;
    return head;
}

/* Reads the source a line at a time: directives are handled, the rest is text. */
// FUNCTION: BIONICLE 0x591990
void ShaderCompilerParser::LoadSourceLines(ShaderCompilerBufferAllocator *source, int pos) {
    char block[300];
    VirtualStackAllocator scratch(block, 300);
    ShaderCompilerBufferAllocator line(scratch, 300);
    const char *p;
    const char *end;
    int n;
    int i;
    int hash;

    for (;;) {
        if (pos >= source->length) {
            break;
        }
        p = source->buffer + pos;
        end = source->buffer + source->length;
        n = 0;
        while (p < end) {
            n++;
            if (*p == '\n') {
                break;
            }
            p++;
        }
        line.AppendBytes(source->buffer + pos, n);
        pos += n;
        hash = 0;
        for (i = 0; i < line.length; i++) {
            char c = line.buffer[i];

            if (c != ' ' && c != '\t') {
                if (c == '#') {
                    hash = i + 1;
                    ProcessDirective(&line, &hash);
                    line.length = 0;
                    goto next;
                }
                break;
            }
        }
        if (emit) {
            text.AppendBytes(line.buffer, line.length);
        }
        line.length = 0;
    next:;
    }
}

/* Copies a string into the parser's arena. */
static __inline char *ArenaString(VirtualStackAllocator *arena, const char *s) {
    int n = (int)strlen(s) + 1;
    char *p = arena->top;

    arena->top = p + n;
    memcpy(p, s, n);
    return p;
}

// FUNCTION: BIONICLE 0x591c50
void ShaderCompilerParser::DefineMacro(const char *name, const char *value) {
    char *n;
    char *v;
    ShaderNodeDefine *node;

    FlushText();
    n = ArenaString(arena, name);
    if (value == NULL) {
        v = NULL;
    } else {
        v = ArenaString(arena, value);
    }
    node = new (*arena) ShaderNodeDefine(n, v);
    if (tail != NULL) {
        *tail = node;
        tail = &node->next;
        return;
    }
    head = node;
    tail = &node->next;
}

// FUNCTION: BIONICLE 0x591d40
void ShaderCompilerParser::UndefineMacro(const char *name) {
    char *n;
    ShaderNodeUndef *node;

    FlushText();
    n = ArenaString(arena, name);
    node = new (*arena) ShaderNodeUndef(n);
    if (tail == NULL) {
        head = node;
        tail = &node->next;
        return;
    }
    *tail = node;
    tail = &node->next;
}

// FUNCTION: BIONICLE 0x591de0
void ShaderCompilerParser::BeginIf(ShaderExprNode *condition) {
    ShaderNodeBranch *node;

    FlushText();
    node = new (*arena) ShaderNodeBranch(condition);
    if (tail == NULL) {
        head = node;
        tail = &node->next;
    } else {
        *tail = node;
        tail = &node->next;
    }
    branches[branch_count] = node;
    branch_count++;
    scopes[scope_count] = node;
    scope_count++;
    tail = &node->if_true;
}

// FUNCTION: BIONICLE 0x591e80
void ShaderCompilerParser::BeginElse(void) {
    FlushText();
    tail = &((ShaderNodeBranch *)branches[branch_count - 1])->if_false;
}

// FUNCTION: BIONICLE 0x591ea0
void ShaderCompilerParser::BeginElseIf(ShaderExprNode *condition) {
    ShaderNodeBranch *node;

    FlushText();
    tail = &((ShaderNodeBranch *)branches[branch_count - 1])->if_false;
    node = new (*arena) ShaderNodeBranch(condition);
    if (tail == NULL) {
        head = node;
        tail = &node->next;
    } else {
        *tail = node;
        tail = &node->next;
    }
    branches[branch_count] = node;
    branch_count++;
    tail = &node->if_true;
}

// FUNCTION: BIONICLE 0x591f40
void ShaderCompilerParser::EndIf(void) {
    FlushText();
    if (branches[branch_count - 1] != scopes[scope_count - 1]) {
        do {
            branch_count--;
        } while (branches[branch_count - 1] != scopes[scope_count - 1]);
    }
    branch_count--;
    tail = &branches[branch_count]->next;
    scope_count--;
}

// FUNCTION: BIONICLE 0x591fc0
void ShaderCompilerParser::SetShowDefinitions(char show) {
    ShaderNodeShow *node;

    FlushText();
    node = new (*arena) ShaderNodeShow(show);
    if (tail == NULL) {
        head = node;
        tail = &node->next;
        return;
    }
    *tail = node;
    tail = &node->next;
}

// FUNCTION: BIONICLE 0x592020
void ShaderCompilerParser::UseDeclaration(int flags, int depth, const char *name) {
    char *n;
    ShaderNodeUse *node;

    FlushText();
    n = ArenaString(arena, name);
    node = new (*arena) ShaderNodeUse(flags, depth, n);
    if (tail == NULL) {
        head = node;
        tail = &node->next;
        return;
    }
    *tail = node;
    tail = &node->next;
}

// FUNCTION: BIONICLE 0x5920d0
void ShaderCompilerParser::AddDeclaration(int a, int b, int c, const char *name, int d, const char *semantic, int e) {
    char *n;
    char *sem;
    ShaderNodeDeclare *node;

    FlushText();
    n = ArenaString(arena, name);
    if (semantic == NULL) {
        sem = NULL;
    } else {
        sem = ArenaString(arena, semantic);
    }
    node = new (*arena) ShaderNodeDeclare(a, b, c, n, d, sem, e);
    if (tail != NULL) {
        *tail = node;
        tail = &node->next;
        return;
    }
    head = node;
    tail = &node->next;
}

// FUNCTION: BIONICLE 0x5921e0
void ShaderCompilerParser::EmitDeclarations(int flags) {
    ShaderNodeEmit *node;

    FlushText();
    node = new (*arena) ShaderNodeEmit(flags);
    if (tail == NULL) {
        head = node;
        tail = &node->next;
        return;
    }
    *tail = node;
    tail = &node->next;
}

/* Reads a #pragma's declaration into the node it makes: nu2_use, nu2_declare, nu2_anchorPoint
 * and nu2_showDefine, each with its arguments in brackets (the state is where in the
 * arguments it is). */
// FUNCTION: BIONICLE 0x592700
void ShaderCompilerParser::ParseDeclaration(ShaderCompilerBufferAllocator *line, int *pos) {
    char block[200];
    VirtualStackAllocator scratch(block, 200);
    char buf[16];
    ShaderLexicalSlice token;
    int state = 0;
    int type = 0;
    int kind;
    int depth = 0;
    int array_size = -1;
    int semantic_id = 1;
    int unknown = -1;
    char *name = NULL;
    char *semantic = NULL;

    token.text = NULL;
    token.length = 0;
reset:
    kind = 4;
    for (;;) {
        if (!reader.Next((ShaderLexicalSlice *)line, pos, &token)) {
            return;
        }
        switch (state) {
        case 0:
            // STRING: BIONICLE 0x5f0c4c
            if (token.Equals("nu2_use")) {
                state = 2;
                continue;
            }
            // STRING: BIONICLE 0x5f0c40
            if (token.Equals("nu2_declare")) {
                state = 7;
                continue;
            }
            // STRING: BIONICLE 0x5f0c30
            if (token.Equals("nu2_anchorPoint")) {
                state = 0x16;
                continue;
            }
            // STRING: BIONICLE 0x5f0c20
            if (token.Equals("nu2_showDefine")) {
                state = 1;
                continue;
            }
            // STRING: BIONICLE 0x5f0bc8
            token.Equals("nu2_debug");
            return;
        case 1:
            if (token.Equals("true")) {
                array_size = (array_size & ~0xff) | 1;
                SetShowDefinitions((char)array_size);
            } else {
                if (token.Equals("false")) {
                    array_size &= ~0xff;
                }
                SetShowDefinitions((char)array_size);
            }
            return;
        case 2:
            if (!token.Equals("(")) {
                return;
            }
            state = 3;
            continue;
        case 3:
            // STRING: BIONICLE 0x5f0c14
            if (token.Equals("vs_local")) {
                kind = 0;
                state = 4;
                continue;
            }
            // STRING: BIONICLE 0x5f0c08
            if (token.Equals("fs_local")) {
                kind = 1;
                state = 4;
                continue;
            }
            // STRING: BIONICLE 0x5f0c00
            if (token.Equals("varying")) {
                kind = 2;
                state = 4;
                continue;
            }
            // STRING: BIONICLE 0x5f0bf4
            if (token.Equals("attribute")) {
                kind = 3;
                state = 4;
                continue;
            }
            // STRING: BIONICLE 0x5f0bec
            if (!token.Equals("uniform")) {
                return;
            }
            state = 4;
            goto reset;
        case 4:
            token.Equals(",");
            state = 5;
            continue;
        case 5:
            // STRING: BIONICLE 0x5cfd2c
            if (token.Equals("*")) {
                depth++;
            } else {
                name = token.ArenaCopy(&scratch);
                state = 6;
            }
            continue;
        case 6:
            if (token.Equals(")")) {
                UseDeclaration(kind, depth, name);
            }
            return;
        case 7:
            token.Equals("(");
            state = 8;
            continue;
        case 8:
            if (token.Equals("vs_local")) {
                kind = 0;
                state = 10;
            } else if (token.Equals("fs_local")) {
                kind = 1;
                state = 10;
            } else if (token.Equals("varying")) {
                kind = 2;
                state = 10;
            } else if (token.Equals("attribute")) {
                kind = 3;
                state = 10;
            } else if (token.Equals("uniform")) {
                state = 10;
                goto reset;
            } else {
                // STRING: BIONICLE 0x5f0be4
                if (!token.Equals("shared")) {
                    return;
                }
                state = 9;
            }
            continue;
        case 9:
            if (!token.Equals("uniform")) {
                return;
            }
            kind = 5;
            state = 10;
            continue;
        case 10:
            token.Equals(",");
            state = 11;
            continue;
        case 11:
            type = 0;
            if (token.Equals("1")) {
                type = 1;
            } else if (token.Equals("2")) {
                type = 3;
                // STRING: BIONICLE 0x5d05bc
            } else if (token.Equals("3")) {
                type = 4;
                // STRING: BIONICLE 0x5d05b8
            } else if (token.Equals("4")) {
                type = 5;
                // STRING: BIONICLE 0x5f05b0
            } else if (token.Equals("float")) {
                type = 1;
            } else if (token.Equals("float1")) {
                type = 2;
            } else if (token.Equals("float2")) {
                type = 3;
            } else if (token.Equals("float3")) {
                type = 4;
            } else if (token.Equals("float4")) {
                type = 5;
                // STRING: BIONICLE 0x5f0584
            } else if (token.Equals("float3x3")) {
                type = 6;
                // STRING: BIONICLE 0x5f0578
            } else if (token.Equals("float4x4")) {
                type = 7;
                // STRING: BIONICLE 0x5f0570
            } else if (token.Equals("bool")) {
                type = 8;
                // STRING: BIONICLE 0x5f0538
            } else if (token.Equals("hook")) {
                type = 0xe;
            } else if (token.Equals("int")) {
                type = 9;
                // STRING: BIONICLE 0x5f0bdc
            } else if (token.Equals("sampler")) {
                type = 0xb;
                // STRING: BIONICLE 0x5f0564
            } else if (token.Equals("sampler1D")) {
                type = 10;
                // STRING: BIONICLE 0x5f0558
            } else if (token.Equals("sampler2D")) {
                type = 0xb;
                // STRING: BIONICLE 0x5f054c
            } else if (token.Equals("sampler3D")) {
                type = 0xc;
                // STRING: BIONICLE 0x5f0540
            } else if (token.Equals("samplerCUBE")) {
                type = 0xd;
            }
            if (type == 0) {
                return;
            }
            state = 12;
            continue;
        case 12:
            // STRING: BIONICLE 0x5f0bd8
            if (token.Equals("[")) {
                state = 13;
                continue;
            }
            goto after_array;
        case 13:
            array_size = token.AsInteger();
            state = 14;
            continue;
        case 14:
            // STRING: BIONICLE 0x5f0bd4
            if (!token.Equals("]")) {
                return;
            }
            state = 15;
            continue;
        case 15:
        after_array:
            if (!token.Equals(",")) {
                return;
            }
            state = 16;
            continue;
        case 16:
            name = token.ArenaCopy(&scratch);
            state = 17;
            continue;
        case 17:
            token.Equals(",");
            state = 18;
            continue;
        case 18:
            semantic_id = ShaderDeclarationSemantic(&token);
            if (semantic_id == 0) {
                semantic = token.ArenaCopy(&scratch);
            }
            state = 19;
            continue;
        case 19:
            if (!token.Equals(",")) {
                if (token.Equals(")")) {
                    AddDeclaration(kind, type, array_size, name, semantic_id, semantic, unknown);
                }
                return;
            }
            state = 20;
            continue;
        case 20:
            if (token.length < 2 || (token.text[0] & 0x7f) != 'c') {
                return;
            }
            strncpy(buf, token.text + 1, token.length - 1);
            buf[token.length - 1] = 0;
            unknown = NuAToI(buf);
            state = 21;
            continue;
        case 21:
            if (token.Equals(")")) {
                AddDeclaration(kind, type, array_size, name, semantic_id, semantic, unknown);
            }
            return;
        case 22:
            token.Equals("(");
            state = 23;
            continue;
        case 23:
            if (token.Equals("uniform")) {
                state = 24;
                goto reset;
            } else if (token.Equals("attribute")) {
                kind = 3;
                state = 24;
            } else if (token.Equals("varying")) {
                kind = 2;
                state = 24;
            } else if (token.Equals("vs_local")) {
                kind = 0;
                state = 24;
            } else {
                if (!token.Equals("fs_local")) {
                    return;
                }
                kind = 1;
                state = 24;
            }
            continue;
        case 24:
            if (token.Equals(")")) {
                EmitDeclarations(kind);
            }
            return;
        }
    }
}

/* The text of an #include'd file: one already read, or the first of the include directories
 * (separated by ';') that has it. NULL if it isn't found. */
// FUNCTION: BIONICLE 0x593840
ShaderCompilerBufferAllocator *ShaderCompilerParser::LoadInclude(const char *name) {
    std::vector<ShaderCompilerBufferAllocator *>::iterator it;
    char dir[256];
    char path[256];
    char *d;
    const char *p;
    int i;
    int size;
    NUFILE file;
    ShaderIncludeFile *entry;

    for (it = includes.begin(); it < includes.end(); it++) {
        if (strcmp(*(char **)*it, name) == 0) {
            return (ShaderCompilerBufferAllocator *)((char *)*it + 4);
        }
    }
    file = 0;
    i = 0;
    for (;;) {
        if (i >= (int)strlen(include_dirs)) {
            break;
        }
        d = dir;
        p = include_dirs + i;
        while (*p != 0 && *p != ';') {
            *d = *p;
            d++;
            p++;
            i++;
        }
        *d = 0;
        if (*p == ';') {
            i++;
        }
        if (file != 0) {
            break;
        }
        sprintf(path, "%s\\%s", dir, name);
        file = NuFileOpen(path, NUFILE_READ);
    }
    size = NuFileOpenSize(file);
    if (size <= 0) {
        return NULL;
    }
    entry = new ShaderIncludeFile(name, size);
    if (entry->data.capacity < size) {
        entry->data.Resize(size);
    }
    entry->data.length = size;
    includes.push_back((ShaderCompilerBufferAllocator *)entry);
    NuFileRead(file, entry->data.buffer, entry->data.length);
    NuFileClose(file);
    return &entry->data;
}

/* Handles a # line: the keyword is the first token, then #define's name and value, #undef's
 * name, #include's file, #if and #elif's expression or #pragma's declaration. */
// FUNCTION: BIONICLE 0x593a60
void ShaderCompilerParser::ProcessDirective(ShaderCompilerBufferAllocator *line, int *pos) {
    char block[200];
    VirtualStackAllocator scratch(block, 200);
    ShaderLexicalSlice token;
    char *name;
    int state;
    char *file;
    ShaderCompilerBufferAllocator *included;

    state = 0;
    name = NULL;
    token.text = NULL;
    token.length = 0;
    for (;;) {
        if (!reader.Next((ShaderLexicalSlice *)line, pos, &token)) {
            if (state == 2) {
                DefineMacro(name, NULL);
            }
            return;
        }
        switch (state) {
        case 0:
            // STRING: BIONICLE 0x5f0cac
            if (token.Equals("define")) {
                state = 1;
                break;
            }
            // STRING: BIONICLE 0x5f0ca4
            if (token.Equals("ifdef")) {
                break;
            }
            // STRING: BIONICLE 0x5f0c9c
            if (token.Equals("ifndef")) {
                break;
            }
            // STRING: BIONICLE 0x5f0c94
            if (token.Equals("undef")) {
                state = 3;
                break;
            }
            // STRING: BIONICLE 0x5f0c8c
            if (token.Equals("include")) {
                state = 4;
                break;
            }
            // STRING: BIONICLE 0x5f0c84
            if (token.Equals("pragma")) {
                ParseDeclaration(line, pos);
                return;
            }
            // STRING: BIONICLE 0x5f0c80
            if (token.Equals("if")) {
                BeginIf(ParseExpression(line, pos));
                return;
            }
            // STRING: BIONICLE 0x5f0c78
            if (token.Equals("else")) {
                BeginElse();
                return;
            }
            // STRING: BIONICLE 0x5f0c70
            if (token.Equals("elif")) {
                BeginElseIf(ParseExpression(line, pos));
                return;
            }
            // STRING: BIONICLE 0x5f0c68
            if (token.Equals("endif")) {
                EndIf();
            }
            return;
        case 1:
            name = token.ArenaCopy(&scratch);
            state = 2;
            break;
        case 2:
            DefineMacro(name, token.ArenaCopy(&scratch));
            return;
        case 3:
            UndefineMacro(token.ArenaCopy(&scratch));
            return;
        case 4:
            file = token.HeapCopy();
            included = LoadInclude(file + 1);
            if (included != NULL) {
                LoadSourceLines(included, 0);
            }
            free(file);
            return;
        default:
            if (state == 5) {
                if (state == 2) {
                    DefineMacro(name, NULL);
                }
                return;
            }
            break;
        }
    }
}
