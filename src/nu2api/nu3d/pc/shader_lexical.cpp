#include "shadercompiler.h"

/* The shader builder's lexer (names after opensagadev/saga-pc's shader_lexical.cpp, written
 * from our own assembly). */

/* The character classes, indexed by a (signed) char: 1 letter or underscore, 2 digit, 4
 * operator, 8 blank, 0x10 line end. Characters over 127 index before the table (into the end of
 * crc16_table), and ClassesInit writes one such entry. */
extern "C" {
// GLOBAL: BIONICLE 0x3533230
signed char shader_lexical_table[128];
}

#ifdef __clang__
/* The port builds read and write a character's entry where the original's layout has it, the bytes
 * before the table included (ShaderLexicalClassEntry, below; docs/linux.md 1.12 and 1.22). */
#define SHADER_CLASS(c) (*ShaderLexicalClassEntry(c))

extern unsigned int crc16_table[256]; /* nushaderkey.cpp */

/* The 8 bytes from crc16_table's end (0x3533228) to the table in the original: crc16_table_init
 * (an empty object) and its padding, zero (.bss). */
static signed char shader_lexical_gap[8];

/* A character's class entry as the original's layout has it: the table for 0 to 127; for a character
 * over 127 (a negative index), the byte as far before 0x3533230: from -1 to -8 the gap above, from -9
 * to -128 the bytes of crc16_table[226] to [255] (0x3532e28 + 0x388 to + 0x3ff), the values its
 * constructor wrote but for [226]'s low byte, the entry for \x80 that ClassesInit sets to 4. */
signed char *ShaderLexicalClassEntry(int c) {
    if (c >= 0) {
        return &shader_lexical_table[c];
    }
    if (c >= -8) {
        return &shader_lexical_gap[c + 8];
    }
    return (signed char *)crc16_table + sizeof(crc16_table) + sizeof(shader_lexical_gap) + c;
}
#else
#define SHADER_CLASS(c) (shader_lexical_table[(c)])
#endif

/* The class bit for a digit, as an inline on the table entry (the original's movsx; shr; test al, 1). */
static __inline bool IsDigitClass(int v) {
    return ((unsigned)v >> 1) & 1;
}

// FUNCTION: BIONICLE 0x594060
void ShaderLexicalClassesInit(void) {
    if (SHADER_CLASS('A') == 0) {
        SHADER_CLASS('_') = 1;
        SHADER_CLASS('Z') = 1;
        SHADER_CLASS('z') = 1;
        SHADER_CLASS('Y') = 1;
        SHADER_CLASS('y') = 1;
        SHADER_CLASS('X') = 1;
        SHADER_CLASS('x') = 1;
        SHADER_CLASS('W') = 1;
        SHADER_CLASS('w') = 1;
        SHADER_CLASS('V') = 1;
        SHADER_CLASS('v') = 1;
        SHADER_CLASS('U') = 1;
        SHADER_CLASS('u') = 1;
        SHADER_CLASS('T') = 1;
        SHADER_CLASS('t') = 1;
        SHADER_CLASS('S') = 1;
        SHADER_CLASS('s') = 1;
        SHADER_CLASS('R') = 1;
        SHADER_CLASS('r') = 1;
        SHADER_CLASS('Q') = 1;
        SHADER_CLASS('q') = 1;
        SHADER_CLASS('P') = 1;
        SHADER_CLASS('p') = 1;
        SHADER_CLASS('O') = 1;
        SHADER_CLASS('o') = 1;
        SHADER_CLASS('N') = 1;
        SHADER_CLASS('n') = 1;
        SHADER_CLASS('M') = 1;
        SHADER_CLASS('m') = 1;
        SHADER_CLASS('L') = 1;
        SHADER_CLASS('l') = 1;
        SHADER_CLASS('K') = 1;
        SHADER_CLASS('k') = 1;
        SHADER_CLASS('J') = 1;
        SHADER_CLASS('j') = 1;
        SHADER_CLASS('I') = 1;
        SHADER_CLASS('i') = 1;
        SHADER_CLASS('H') = 1;
        SHADER_CLASS('h') = 1;
        SHADER_CLASS('G') = 1;
        SHADER_CLASS('g') = 1;
        SHADER_CLASS('F') = 1;
        SHADER_CLASS('f') = 1;
        SHADER_CLASS('E') = 1;
        SHADER_CLASS('e') = 1;
        SHADER_CLASS('D') = 1;
        SHADER_CLASS('d') = 1;
        SHADER_CLASS('C') = 1;
        SHADER_CLASS('c') = 1;
        SHADER_CLASS('B') = 1;
        SHADER_CLASS('b') = 1;
        SHADER_CLASS('A') = 1;
        SHADER_CLASS('a') = 1;
        SHADER_CLASS('9') = 2;
        SHADER_CLASS('8') = 2;
        SHADER_CLASS('7') = 2;
        SHADER_CLASS('6') = 2;
        SHADER_CLASS('5') = 2;
        SHADER_CLASS('4') = 2;
        SHADER_CLASS('3') = 2;
        SHADER_CLASS('2') = 2;
        SHADER_CLASS('1') = 2;
        SHADER_CLASS('0') = 2;
        SHADER_CLASS('|') = 4;
        SHADER_CLASS('&') = 4;
        SHADER_CLASS('(') = 4;
        SHADER_CLASS('>') = 4;
        SHADER_CLASS('<') = 4;
        SHADER_CLASS('=') = 4;
        SHADER_CLASS('!') = 4;
        SHADER_CLASS('-') = 4;
        SHADER_CLASS('+') = 4;
        /* 128 bytes before the table: in the original (0x3533230 - 0x80) the low byte of
         * crc16_table[226] (0x3532e28 + 0x388), so Crc16 and the shader keys use 4 there; the port
         * builds write the same byte (ShaderLexicalClassEntry; docs/linux.md 1.12). */
        SHADER_CLASS(-128) = 4;
        SHADER_CLASS('\t') = 8;
        SHADER_CLASS(' ') = 8;
        SHADER_CLASS('\n') = 0x10;
        SHADER_CLASS('\r') = 0x10;
    }
}

/* A slice of the source text: no terminator. */
// FUNCTION: BIONICLE 0x593d10
bool ShaderLexicalSlice::Equals(const char *s) {
    int i;
    const char *p = text;

    for (i = 0; i < length; i++) {
        if (*p != *s) {
            return false;
        }
        p++;
        s++;
    }
    return *s == 0;
}

// FUNCTION: BIONICLE 0x593d50
char *ShaderLexicalSlice::HeapCopy(void) {
    char *copy = (char *)operator new(length + 1);

    memcpy(copy, text, length);
    copy[length] = 0;
    return copy;
}

// FUNCTION: BIONICLE 0x593d90
char *ShaderLexicalSlice::ArenaCopy(VirtualStackAllocator *arena) {
    char *copy = arena->top;

    arena->top = copy + length + 1;
    memcpy(copy, text, length);
    copy[length] = 0;
    return copy;
}

// FUNCTION: BIONICLE 0x593dd0
int ShaderLexicalSlice::AsInteger(void) {
    int value = 0;
    const char *p = text + length - 1;
    int scale = 1;
    int i;

    for (i = length; i > 0; i--) {
        value += (*p - '0') * scale;
        p--;
        scale *= 10;
    }
    return value;
}

// FUNCTION: BIONICLE 0x593e00
bool ShaderLexicalReader::Next(ShaderLexicalSlice *source, int *pos, ShaderLexicalSlice *token) {
    const char *p = source->text + *pos;
    char c;
    int start;

    while (*pos < source->length) {
        if (SHADER_CLASS(*p) != 8) {
            break;
        }
        (*pos)++;
        p++;
    }
    if (*pos >= source->length) {
        return false;
    }
    token->text = p;
    token->length = 0;
    start = *pos;
    if (SHADER_CLASS(source->text[start]) & 1) {
        do {
            p++;
            (*pos)++;
            if (*pos >= source->length) {
                break;
            }
        } while (SHADER_CLASS(*p) & 3);
        token->length = *pos - start;
        return true;
    }
    c = *p;
    if (IsDigitClass(SHADER_CLASS(c))) {
        do {
            p++;
            (*pos)++;
            if (*pos >= source->length) {
                break;
            }
        } while (IsDigitClass(SHADER_CLASS(*p)));
        token->length = *pos - start;
        return true;
    }
    if (c == '(' || c == ')') {
        *pos = start + 1;
        token->length = 1;
        return true;
    }
    if (c == '&') {
        *pos = start + 1;
        if (*pos < source->length && p[1] == '&') {
            (*pos)++;
        }
        token->length = *pos - start;
        return true;
    }
    if (c == '|') {
        *pos = start + 1;
        if (*pos < source->length && p[1] == '|') {
            (*pos)++;
        }
        token->length = *pos - start;
        return true;
    }
    if (c == '<') {
        *pos = start + 1;
        if (*pos < source->length && p[1] == '=') {
            (*pos)++;
        }
        token->length = *pos - start;
        return true;
    }
    if (c == '>') {
        *pos = start + 1;
        if (*pos < source->length && p[1] == '=') {
            (*pos)++;
        }
        token->length = *pos - start;
        return true;
    }
    if (c == '=') {
        *pos = start + 1;
        if (*pos < source->length && p[1] == '=') {
            (*pos)++;
        }
        token->length = *pos - start;
        return true;
    }
    if (c == ',') {
        *pos = start + 1;
        token->length = 1;
        return true;
    }
    if (c == '!') {
        *pos = start + 1;
        if (*pos < source->length && p[1] == '=') {
            (*pos)++;
        }
        token->length = *pos - start;
        return true;
    }
    if (c == '"') {
        do {
            p++;
            (*pos)++;
            if (*pos >= source->length) {
                break;
            }
        } while (*p != '"');
        token->length = *pos - start;
        return true;
    }
    if (c == '*') {
        *pos = start + 1;
        token->length = 1;
        return true;
    }
    if (c == '[') {
        *pos = start + 1;
        token->length = 1;
        return true;
    }
    if (c == ']') {
        *pos = start + 1;
        token->length = 1;
        return true;
    }
    return false;
}

/* The kind of declaration a word names: the semantic keywords of the shader source. */
// FUNCTION: BIONICLE 0x5916f0
int ShaderDeclarationSemantic(ShaderLexicalSlice *s) {
    if (s->Equals("default")) {
        return 1;
    }
    // STRING: BIONICLE 0x5f0bbc
    if (s->Equals("strict")) {
        return 0xc;
    }
    // STRING: BIONICLE 0x5f0ba8
    if (s->Equals("semantic_default")) {
        return 1;
    }
    // STRING: BIONICLE 0x5f0b94
    if (s->Equals("semantic_position")) {
        return 2;
    }
    // STRING: BIONICLE 0x5f0b80
    if (s->Equals("semantic_position1")) {
        return 3;
    }
    // STRING: BIONICLE 0x5f0b70
    if (s->Equals("semantic_vpos")) {
        return 4;
    }
    // STRING: BIONICLE 0x5f0b60
    if (s->Equals("semantic_normal")) {
        return 5;
    }
    // STRING: BIONICLE 0x5f0b4c
    if (s->Equals("semantic_tangent")) {
        return 6;
    }
    // STRING: BIONICLE 0x5f0b38
    if (s->Equals("semantic_binormal") ||
        // STRING: BIONICLE 0x5f0b24
        s->Equals("semantic_bitangent")) {
        return 7;
    }
    // STRING: BIONICLE 0x5f0b14
    if (s->Equals("semantic_colorx")) {
        return 8;
    }
    // STRING: BIONICLE 0x5f0b04
    if (s->Equals("semantic_color0")) {
        return 9;
    }
    // STRING: BIONICLE 0x5f0af4
    if (s->Equals("semantic_color1")) {
        return 10;
    }
    // STRING: BIONICLE 0x5f0ae4
    if (s->Equals("semantic_fog")) {
        return 0xb;
    }
    // STRING: BIONICLE 0x5f0ad0
    if (s->Equals("semantic_texcoordx")) {
        return 0xc;
    }
    // STRING: BIONICLE 0x5f0abc
    if (s->Equals("semantic_texcoord0")) {
        return 0xd;
    }
    // STRING: BIONICLE 0x5f0aa8
    if (s->Equals("semantic_texcoord1")) {
        return 0xe;
    }
    // STRING: BIONICLE 0x5f0a94
    if (s->Equals("semantic_texcoord2")) {
        return 0xf;
    }
    // STRING: BIONICLE 0x5f0a80
    if (s->Equals("semantic_texcoord3")) {
        return 0x10;
    }
    // STRING: BIONICLE 0x5f0a6c
    if (s->Equals("semantic_texcoord4")) {
        return 0x11;
    }
    // STRING: BIONICLE 0x5f0a58
    if (s->Equals("semantic_texcoord5")) {
        return 0x12;
    }
    // STRING: BIONICLE 0x5f0a44
    if (s->Equals("semantic_texcoord6")) {
        return 0x13;
    }
    // STRING: BIONICLE 0x5f0a30
    if (s->Equals("semantic_texcoord7")) {
        return 0x14;
    }
    // STRING: BIONICLE 0x5f0a18
    if (s->Equals("semantic_blendIndices0")) {
        return 0x15;
    }
    // STRING: BIONICLE 0x5f0a00
    if (s->Equals("semantic_blendWeight0")) {
        return 0x16;
    }
    // STRING: BIONICLE 0x5f09f0
    if (s->Equals("semantic_index")) {
        return 0x17;
    }
    return 0;
}

/* Binds the operands of a condition's operator: && and || loosest, then the comparisons, !,
 * defined; a bracket group (\x80) is 10 and an operand 1000. */
// FUNCTION: BIONICLE 0x5915f0
int ShaderConditionPrecedence(const char *op) {
    if (strcmp(op, "&&") == 0) {
        return 1;
    }
    if (strcmp(op, "||") == 0) {
        return 1;
    }
    if (strcmp(op, "==") == 0) {
        return 2;
    }
    if (strcmp(op, "<=") == 0) {
        return 2;
    }
    if (strcmp(op, ">=") == 0) {
        return 2;
    }
    if (strcmp(op, "<") == 0) {
        return 2;
    }
    if (strcmp(op, ">") == 0) {
        return 2;
    }
    if (strcmp(op, "!=") == 0) {
        return 2;
    }
    if (strcmp(op, "!") == 0) {
        return 3;
    }
    if (strcmp(op, "defined") == 0) {
        return 4;
    }
    return strcmp(op, "\x80") == 0 ? 10 : 1000;
}

/* Adds an operand to a condition's operator: the left one first. */
// FUNCTION: BIONICLE 0x5915a0
ShaderExprNode *ShaderExprNode::AppendOperand(ShaderExprNode *operand) {
    if (left != NULL) {
        if (right != NULL) {
            return NULL;
        }
        right = operand;
        return operand;
    }
    left = operand;
    return operand;
}

/* The copy ParseExpression expands where an operand is pushed: the original calls the
 * member at the precedence test and expands it here only. */
static __forceinline ShaderExprNode *AppendOperandInline(ShaderExprNode *node, ShaderExprNode *operand) {
    if (node->left != NULL) {
        if (node->right != NULL) {
            return NULL;
        }
        node->right = operand;
        return operand;
    }
    node->left = operand;
    return operand;
}

#define SHADER_IS_SPECIAL(s) ((SHADER_CLASS(*(s)) & 4) || strcmp((s), "defined") == 0)

/* Reads a condition's tokens into a tree of ShaderExprNodes (the operator binding the
 * tightest at the bottom). A bracket group's "(" becomes \x80 once it is closed. */
// FUNCTION: BIONICLE 0x592240
ShaderExprNode *ShaderCompilerParser::ParseExpression(ShaderCompilerBufferAllocator *line, int *pos) {
    ShaderExprNode *stack[100];
    int count = 0;
    ShaderLexicalSlice token;
    ShaderExprNode *prev = NULL;
    ShaderExprNode *cur;
    ShaderExprNode *q;
    char *text;

    token.text = NULL;
    token.length = 0;
    while (reader.Next((ShaderLexicalSlice *)line, pos, &token)) {
        text = token.ArenaCopy(arena);
        cur = new (*arena) ShaderExprNode(text);
        if (prev == NULL) {
            goto assign;
        }
        // STRING: BIONICLE 0x5f0bc4
        if (strcmp(text, "(") == 0) {
            stack[count++] = prev;
            prev = AppendOperandInline(prev, cur);
            continue;
        } else if (strcmp(text, ")") == 0) {
            do {
                if (strcmp(prev->text, "(") == 0) {
                    break;
                }
                if (count == 0) {
                    prev = NULL;
                    break;
                }
                prev = stack[--count];
            } while (prev != NULL);
            prev->text[0] = '\x80';
            continue;
        } else if (SHADER_IS_SPECIAL(text)) {
            if (strcmp(prev->text, "(") == 0) {
                stack[count++] = prev;
                continue;
            }
            if (SHADER_IS_SPECIAL(prev->text) && ShaderConditionPrecedence(text) > ShaderConditionPrecedence(prev->text)) {
                stack[count++] = prev;
                prev = prev->AppendOperand(cur);
                continue;
            }
            while (count != 0) {
                q = stack[count - 1];
                if (strcmp(q->text, "(") == 0) {
                    cur->left = prev;
                    q->left = cur;
                    goto assign;
                }
                if (ShaderConditionPrecedence(text) > ShaderConditionPrecedence(q->text)) {
                    cur->left = prev;
                    q->right = cur;
                    goto assign;
                }
                prev = stack[--count];
            }
            cur->left = prev;
            goto assign;
        } else if (strcmp(prev->text, "(") == 0) {
            stack[count++] = prev;
            if (prev->left == NULL) {
                prev->left = cur;
                goto assign;
            }
            if (prev->right == NULL) {
                prev->right = cur;
                goto assign;
            }
            prev = NULL;
        } else if (SHADER_IS_SPECIAL(prev->text)) {
            stack[count++] = prev;
            if (prev->left == NULL) {
                prev->left = cur;
                goto assign;
            }
            if (prev->right == NULL) {
                prev->right = cur;
                goto assign;
            }
            prev = NULL;
        }
        continue;
    assign:
        prev = cur;
    }
    return stack[0];
}
