#include "als.h"
#include <ctype.h>

Token *g_tokens = NULL;
static int g_cap = 0;
int g_ntokens = 0, g_tpos = 0;

static const char *src;
static int slen, spos, sline;

static int peekc(void)  { return spos < slen ? (unsigned char)src[spos] : -1; }
static int peekc2(void) { return spos + 1 < slen ? (unsigned char)src[spos+1] : -1; }
static int getch(void)  { int c = peekc(); if (c < 0) return -1;
                          spos++; if (c == '\n') sline++; return c; }

static Token *addTok(TokenType t, const char *lex, int line) {
    if (g_ntokens >= g_cap) {
        g_cap = g_cap ? g_cap * 2 : 128;
        g_tokens = (Token *)realloc(g_tokens, g_cap * sizeof(Token));
        if (!g_tokens) { fprintf(stderr, "out of memory\n"); exit(1); }
    }
    Token *tk = &g_tokens[g_ntokens++];
    memset(tk, 0, sizeof *tk);
    tk->type = t;
    tk->line = line;
    strncpy(tk->lexeme, lex ? lex : "", sizeof(tk->lexeme) - 1);
    return tk;
}

static const struct { const char *kw; TokenType t; } kwTable[] = {
    {"int",KW_INT},{"float",KW_FLOAT},{"char",KW_CHAR},{"string",KW_STRING},
    {"bool",KW_BOOL},{"if",KW_IF},{"else",KW_ELSE},{"switch",KW_SWITCH},
    {"case",KW_CASE},{"default",KW_DEFAULT},{"for",KW_FOR},{"while",KW_WHILE},
    {"do",KW_DO},{"func",KW_FUNC},{"return",KW_RETURN},{"print",KW_PRINT},
    {"input",KW_INPUT},{"true",KW_TRUE},{"false",KW_FALSE},
    {"break",KW_BREAK},{"continue",KW_CONTINUE},{"void",KW_VOID},{NULL,T_ERROR}
};

static void scanIdent(void) {
    int line = sline, start = spos;
    while (isalnum(peekc()) || peekc() == '_') getch();
    int n = spos - start; if (n > 127) n = 127;
    char buf[128]; memcpy(buf, src + start, n); buf[n] = 0;
    TokenType t = T_IDENT;
    for (int i = 0; kwTable[i].kw; i++)
        if (!strcmp(kwTable[i].kw, buf)) { t = kwTable[i].t; break; }
    addTok(t, buf, line);
}

static void scanNumber(void) {
    int line = sline, start = spos, isF = 0;
    while (isdigit(peekc())) getch();
    if (peekc() == '.' && isdigit(peekc2())) {
        isF = 1; getch();
        while (isdigit(peekc())) getch();
    }
    int n = spos - start; if (n > 127) n = 127;
    char buf[128]; memcpy(buf, src + start, n); buf[n] = 0;
    Token *tk = addTok(isF ? T_FLOAT_LIT : T_INT_LIT, buf, line);
    if (isF) tk->floatVal = atof(buf); else tk->intVal = atoi(buf);
}

static void scanString(void) {
    int line = sline; char buf[256]; int n = 0;
    getch();                                     /* opening quote */
    while (peekc() != '"' && peekc() >= 0) {
        int c = getch();
        if (c == '\\') {
            int e = getch();
            switch (e) {
            case 'n': c = '\n'; break;
            case 't': c = '\t'; break;
            case '\\': c = '\\'; break;
            case '"':  c = '"';  break;
            default:   c = e;    break;
            }
        }
        if (n < 255) buf[n++] = (char)c;
    }
    if (peekc() == '"') getch(); else errAt(line, "unterminated string literal");
    buf[n] = 0;
    Token *tk = addTok(T_STRING_LIT, buf, line);
    strncpy(tk->strVal, buf, sizeof(tk->strVal) - 1);
}

static void scanChar(void) {
    int line = sline;
    getch();                                     /* opening quote */
    int c = getch();
    if (c == '\\') {
        int e = getch();
        switch (e) {
        case 'n': c = '\n'; break;
        case 't': c = '\t'; break;
        case '\\': c = '\\'; break;
        case '\'': c = '\''; break;
        default: c = e; break;
        }
    }
    if (peekc() == '\'') getch(); else errAt(line, "unterminated char literal");
    Token *tk = addTok(T_CHAR_LIT, "char", line);
    tk->charVal = (char)c;
}

int tokenize(const char *s) {
    int errs0 = g_errors;
    src = s; slen = (int)strlen(s); spos = 0; sline = 1;
    g_ntokens = 0; g_tpos = 0;

    for (;;) {
        int c = peekc();
        if (c < 0) break;

        if (c==' '||c=='\t'||c=='\r'||c=='\n') { getch(); continue; }
        if (c=='/' && peekc2()=='/') { while (peekc() >= 0 && peekc() != '\n') getch(); continue; }
        if (c=='/' && peekc2()=='*') {
            getch(); getch();
            while (peekc() >= 0 && !(peekc()=='*' && peekc2()=='/')) getch();
            if (peekc() < 0) errAt(sline, "unterminated block comment");
            else { getch(); getch(); }
            continue;
        }

        int line = sline;
        if (isdigit(c))              { scanNumber(); continue; }
        if (isalpha(c) || c == '_')  { scanIdent();  continue; }
        if (c == '"')                { scanString(); continue; }
        if (c == '\'')               { scanChar();   continue; }

        getch();                                  /* consume c */
        switch (c) {
        case '+': addTok(T_PLUS,"+",line); break;
        case '-': addTok(T_MINUS,"-",line); break;
        case '*': addTok(T_STAR,"*",line); break;
        case '/': addTok(T_SLASH,"/",line); break;
        case '%': addTok(T_PERCENT,"%",line); break;
        case '=': if (peekc()=='=') { getch(); addTok(T_EQ,"==",line); }
                  else { addTok(T_ASSIGN,"=",line); } break;
        case '!': if (peekc()=='=') { getch(); addTok(T_NE,"!=",line); }
                  else { addTok(T_NOT,"!",line); } break;
        case '<': if (peekc()=='=') { getch(); addTok(T_LE,"<=",line); }
                  else { addTok(T_LT,"<",line); } break;
        case '>': if (peekc()=='=') { getch(); addTok(T_GE,">=",line); }
                  else { addTok(T_GT,">",line); } break;
        case '&': if (peekc()=='&') { getch(); addTok(T_AND,"&&",line); }
                  else { errAt(line,"single '&' is not an ALS operator (use '&&')"); } break;
        case '|': if (peekc()=='|') { getch(); addTok(T_OR,"||",line); }
                  else { errAt(line,"single '|' is not an ALS operator (use '||')"); } break;
        case '(': addTok(T_LPAREN,"(",line); break;
        case ')': addTok(T_RPAREN,")",line); break;
        case '{': addTok(T_LBRACE,"{",line); break;
        case '}': addTok(T_RBRACE,"}",line); break;
        case '[': addTok(T_LBRACKET,"[",line); break;
        case ']': addTok(T_RBRACKET,"]",line); break;
        case ';': addTok(T_SEMI,";",line); break;
        case ',': addTok(T_COMMA,",",line); break;
        case ':': addTok(T_COLON,":",line); break;
        default:  errAt(line, "unexpected character '%c'", c); break;
        }
    }
    addTok(T_EOF, "EOF", sline);
    return g_errors > errs0 ? -1 : 0;
}

const char *tokName(TokenType t) {
    switch (t) {
    case T_EOF: return "EOF";
    case T_INT_LIT: return "INT_LIT";     case T_FLOAT_LIT: return "FLOAT_LIT";
    case T_CHAR_LIT: return "CHAR_LIT";   case T_STRING_LIT: return "STRING_LIT";
    case T_IDENT: return "IDENT";
    case KW_INT: case KW_FLOAT: case KW_CHAR: case KW_STRING: case KW_BOOL:
    case KW_IF: case KW_ELSE: case KW_SWITCH: case KW_CASE: case KW_DEFAULT:
    case KW_FOR: case KW_WHILE: case KW_DO: case KW_FUNC: case KW_RETURN:
    case KW_PRINT: case KW_INPUT: case KW_TRUE: case KW_FALSE:
    case KW_BREAK: case KW_CONTINUE: case KW_VOID: return "KEYWORD";
    case T_PLUS: case T_MINUS: case T_STAR: case T_SLASH: case T_PERCENT: return "ARITH_OP";
    case T_GT: case T_LT: case T_GE: case T_LE: case T_EQ: case T_NE: return "REL_OP";
    case T_AND: case T_OR: case T_NOT: return "LOGIC_OP";
    case T_ASSIGN: return "ASSIGN_OP";
    case T_LPAREN: case T_RPAREN: case T_LBRACE: case T_RBRACE:
    case T_LBRACKET: case T_RBRACKET: return "BRACKET";
    case T_SEMI: case T_COMMA: case T_COLON: return "DELIMITER";
    default: return "ERROR";
    }
}

Token *curTok(void)        { return &g_tokens[g_tpos < g_ntokens ? g_tpos : g_ntokens-1]; }
Token *peekTok(int off)    { int i = g_tpos + off;
                             if (i >= g_ntokens) i = g_ntokens - 1;
                             return &g_tokens[i]; }
Token *advanceTok(void)    { Token *t = curTok();
                             if (g_tpos < g_ntokens - 1) g_tpos++;
                             return t; }
