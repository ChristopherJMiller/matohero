#include <stdlib.h>
#include <string.h>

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
    std::vector<ShaderCompilerBufferAllocator *>::iterator it;

    for (it = includes.begin(); it < includes.end(); it++) {
        if (*it != NULL) {
            (*it)->Release();
            operator delete(*it);
        }
    }
    std::vector<ShaderCompilerBufferAllocator *> empty;
    includes.swap(empty);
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
