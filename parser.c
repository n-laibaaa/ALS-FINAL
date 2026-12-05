#include "als.h"

Node *g_ast = NULL;

Node *newNode(NodeKind k) {
    Node *n = (Node *)xmalloc(sizeof(Node));
    memset(n, 0, sizeof *n);
    n->kind = k;
    n->type = TY_NONE;
    n->declType = TY_NONE;
    return n;
}

/* ---------- helpers ---------- */
static int check(TokenType t) { return curTok()->type == t; }
static int match(TokenType t) { if (check(t)) { advanceTok(); return 1; } return 0; }
static Token *expect(TokenType t, const char *what) {
    if (check(t)) return advanceTok();
    errAt(curTok()->line, "expected %s but found '%s'", what, curTok()->lexeme);
    return curTok();
}
static int isTypeTok(TokenType t) {
    return t==KW_INT||t==KW_FLOAT||t==KW_CHAR||t==KW_STRING||t==KW_BOOL;
}
static DataType parseType(void) {
    switch (curTok()->type) {
    case KW_INT:    advanceTok(); return TY_INT;
    case KW_FLOAT:  advanceTok(); return TY_FLOAT;
    case KW_CHAR:   advanceTok(); return TY_CHAR;
    case KW_STRING: advanceTok(); return TY_STRING;
    case KW_BOOL:   advanceTok(); return TY_BOOL;
    default:
        errAt(curTok()->line, "expected a type name but found '%s'", curTok()->lexeme);
        return TY_ERROR;
    }
}
static Node *mkbin(TokenType op, Node *l, Node *r, int line) {
    Node *n = newNode(N_BINOP);
    n->op = op; n->left = l; n->right = r; n->line = line;
    return n;
}

/* ---------- forward decls ---------- */
static Node *parseStatement(void);
static Node *parseBlock(void);
static Node *parseVarDecl(void);
static Node *parseFuncDecl(void);
static Node *parseExpr(void);

/* ---------- expressions ---------- */
static Node *parsePrimary(void) {
    Token *t = curTok();
    switch (t->type) {
    case T_INT_LIT:    { advanceTok(); Node *n=newNode(N_INT_LIT);   n->intVal=t->intVal;  n->line=t->line; return n; }
    case T_FLOAT_LIT:  { advanceTok(); Node *n=newNode(N_FLOAT_LIT); n->floatVal=t->floatVal; n->line=t->line; return n; }
    case T_CHAR_LIT:   { advanceTok(); Node *n=newNode(N_CHAR_LIT);  n->charVal=t->charVal; n->line=t->line; return n; }
    case T_STRING_LIT: { advanceTok(); Node *n=newNode(N_STRING_LIT); n->strVal=xstrdup(t->strVal); n->line=t->line; return n; }
    case KW_TRUE:      { advanceTok(); Node *n=newNode(N_BOOL_LIT); n->boolVal=1; n->line=t->line; return n; }
    case KW_FALSE:     { advanceTok(); Node *n=newNode(N_BOOL_LIT); n->boolVal=0; n->line=t->line; return n; }
    case T_LPAREN: {
        advanceTok();
        Node *e = parseExpr();
        expect(T_RPAREN, "')'");
        return e;
    }
    case T_IDENT: {
        advanceTok();
        if (check(T_LPAREN)) {                         /* function call */
            advanceTok();
            Node *args = NULL, **tail = &args;
            if (!check(T_RPAREN)) {
                do {
                    Node *a = parseExpr();
                    *tail = a; tail = &a->next;
                } while (match(T_COMMA));
            }
            expect(T_RPAREN, "')'");
            Node *n = newNode(N_CALL);
            n->name = xstrdup(t->lexeme); n->args = args; n->line = t->line;
            return n;
        }
        if (check(T_LBRACKET)) {                       /* array access */
            advanceTok();
            Node *idx = parseExpr();
            expect(T_RBRACKET, "']'");
            Node *n = newNode(N_INDEX);
            n->name = xstrdup(t->lexeme); n->index = idx; n->line = t->line;
            return n;
        }
        Node *n = newNode(N_IDENT);
        n->name = xstrdup(t->lexeme); n->line = t->line;
        return n;
    }
    default:
        errAt(t->line, "unexpected token '%s' in expression", t->lexeme);
        advanceTok();
        return newNode(N_EMPTY);
    }
}

static Node *parseUnary(void) {
    if (check(T_NOT) || check(T_MINUS)) {
        Token *t = advanceTok();
        Node *n = newNode(N_UNOP);
        n->op = t->type; n->left = parseUnary(); n->line = t->line;
        return n;
    }
    return parsePrimary();
}

static Node *parseMul(void) {
    Node *l = parseUnary();
    while (check(T_STAR) || check(T_SLASH) || check(T_PERCENT)) {
        Token *t = advanceTok();
        l = mkbin(t->type, l, parseUnary(), t->line);
    }
    return l;
}
static Node *parseAdd(void) {
    Node *l = parseMul();
    while (check(T_PLUS) || check(T_MINUS)) {
        Token *t = advanceTok();
        l = mkbin(t->type, l, parseMul(), t->line);
    }
    return l;
}
static Node *parseRel(void) {
    Node *l = parseAdd();
    while (check(T_LT)||check(T_GT)||check(T_LE)||check(T_GE)) {
        Token *t = advanceTok();
        l = mkbin(t->type, l, parseAdd(), t->line);
    }
    return l;
}
static Node *parseEq(void) {
    Node *l = parseRel();
    while (check(T_EQ)||check(T_NE)) {
        Token *t = advanceTok();
        l = mkbin(t->type, l, parseRel(), t->line);
    }
    return l;
}
static Node *parseAnd(void) {
    Node *l = parseEq();
    while (check(T_AND)) {
        Token *t = advanceTok();
        l = mkbin(t->type, l, parseEq(), t->line);
    }
    return l;
}
static Node *parseOr(void) {
    Node *l = parseAnd();
    while (check(T_OR)) {
        Token *t = advanceTok();
        l = mkbin(t->type, l, parseAnd(), t->line);
    }
    return l;
}
static Node *parseAssign(void) {
    Node *l = parseOr();
    if (check(T_ASSIGN)) {
        Token *t = advanceTok();
        Node *r = parseAssign();                    /* right associative */
        Node *n = newNode(N_ASSIGN);
        n->line = t->line; n->left = l; n->right = r;
        return n;
    }
    return l;
}
static Node *parseExpr(void) { return parseAssign(); }

/* ---------- statements ---------- */
static Node *parseVarDecl(void) {
    int line = curTok()->line;
    DataType t = parseType();
    Node *n = newNode(N_VAR_DECL);
    n->line = line; n->declType = t;

    Token *id = expect(T_IDENT, "an identifier");
    n->name = xstrdup(id->lexeme);

    if (match(T_LBRACKET)) {
        n->isArray = 1;
        Node *sz = parseExpr();
        if (sz->kind == N_INT_LIT) n->arrSize = sz->intVal;
        else errAt(line, "array size must be an integer literal");
        expect(T_RBRACKET, "']'");
    }
    if (match(T_ASSIGN)) {
        if (n->isArray) {
            expect(T_LBRACE, "'{'");
            Node *list = NULL, **tail = &list;
            if (!check(T_RBRACE)) {
                do {
                    Node *e = parseExpr();
                    *tail = e; tail = &e->next;
                } while (match(T_COMMA));
            }
            expect(T_RBRACE, "'}'");
            n->args = list;
        } else {
            n->init = parseExpr();
        }
    }
    expect(T_SEMI, "';'");
    return n;
}

static Node *parseFuncDecl(void) {
    int line = curTok()->line;
    advanceTok();                                    /* 'func' */
    DataType rt;
    if (check(KW_VOID)) { advanceTok(); rt = TY_VOID; }
    else rt = parseType();
    Node *n = newNode(N_FUNC_DECL);
    n->line = line; n->declType = rt;

    Token *id = expect(T_IDENT, "a function name");
    n->name = xstrdup(id->lexeme);

    expect(T_LPAREN, "'('");
    Node *params = NULL, **pt = &params;
    if (!check(T_RPAREN)) {
        do {
            DataType ptp = parseType();
            Token *pn = expect(T_IDENT, "a parameter name");
            Node *p = newNode(N_PARAM);
            p->name = xstrdup(pn->lexeme);
            p->declType = ptp;
            p->line = pn->line;
            *pt = p; pt = &p->next;
        } while (match(T_COMMA));
    }
    expect(T_RPAREN, "')'");
    n->args = params;
    n->body = parseBlock();
    return n;
}

static Node *parseBlock(void) {
    Node *b = newNode(N_BLOCK);
    expect(T_LBRACE, "'{'");
    Node *list = NULL, **tail = &list;
    while (!check(T_RBRACE) && !check(T_EOF)) {
        int before = g_tpos;
        Node *s = parseStatement();
        if (s) { *tail = s; tail = &s->next; }
        if (g_tpos == before) advanceTok();          /* error recovery */
    }
    expect(T_RBRACE, "'}'");
    b->body = list;
    return b;
}

static Node *parseIf(void) {
    Node *n = newNode(N_IF);
    n->line = curTok()->line;
    advanceTok();
    expect(T_LPAREN, "'('");
    n->cond = parseExpr();
    expect(T_RPAREN, "')'");
    n->then = parseStatement();
    if (match(KW_ELSE)) n->els = parseStatement();
    return n;
}

static Node *parseWhile(void) {
    Node *n = newNode(N_WHILE);
    n->line = curTok()->line; advanceTok();
    expect(T_LPAREN, "'('");
    n->cond = parseExpr();
    expect(T_RPAREN, "')'");
    n->body = parseStatement();
    return n;
}

static Node *parseDoWhile(void) {
    Node *n = newNode(N_DO_WHILE);
    n->line = curTok()->line; advanceTok();
    n->body = parseStatement();
    expect(KW_WHILE, "'while'");
    expect(T_LPAREN, "'('");
    n->cond = parseExpr();
    expect(T_RPAREN, "')'");
    expect(T_SEMI, "';'");
    return n;
}

static Node *parseFor(void) {
    Node *n = newNode(N_FOR);
    n->line = curTok()->line; advanceTok();
    expect(T_LPAREN, "'('");

    if (check(T_SEMI)) { advanceTok(); }
    else if (isTypeTok(curTok()->type)) { n->initStmt = parseVarDecl(); }
    else { n->initStmt = parseExpr(); expect(T_SEMI, "';'"); }

    if (!check(T_SEMI)) n->cond = parseExpr();
    expect(T_SEMI, "';'");

    if (!check(T_RPAREN)) n->update = parseExpr();
    expect(T_RPAREN, "')'");

    n->body = parseStatement();
    return n;
}

static Node *parseSwitch(void) {
    Node *n = newNode(N_SWITCH);
    n->line = curTok()->line; advanceTok();
    expect(T_LPAREN, "'('");
    n->cond = parseExpr();
    expect(T_RPAREN, "')'");
    expect(T_LBRACE, "'{'");

    Node *cases = NULL, **tail = &cases;
    while (check(KW_CASE) || check(KW_DEFAULT)) {
        Node *c = newNode(N_CASE);
        c->line = curTok()->line;
        if (match(KW_CASE)) { c->caseExpr = parseExpr(); expect(T_COLON, "':'"); }
        else                { advanceTok();              expect(T_COLON, "':'" ); }

        Node *body = NULL, **bt = &body;
        while (!check(KW_CASE) && !check(KW_DEFAULT) &&
               !check(T_RBRACE) && !check(T_EOF)) {
            int before = g_tpos;
            Node *s = parseStatement();
            if (s) { *bt = s; bt = &s->next; }
            if (g_tpos == before) advanceTok();
        }
        c->body = body;
        *tail = c; tail = &c->next;
    }
    expect(T_RBRACE, "'}'");
    n->cases = cases;
    return n;
}

static Node *parseStatement(void) {
    Token *t = curTok();
    switch (t->type) {
    case T_LBRACE:  return parseBlock();
    case KW_INT: case KW_FLOAT: case KW_CHAR: case KW_STRING: case KW_BOOL:
        return parseVarDecl();
    case KW_FUNC:   return parseFuncDecl();
    case KW_IF:     return parseIf();
    case KW_WHILE:  return parseWhile();
    case KW_DO:     return parseDoWhile();
    case KW_FOR:    return parseFor();
    case KW_SWITCH: return parseSwitch();

    case KW_RETURN: {
        advanceTok();
        Node *n = newNode(N_RETURN);
        n->line = t->line;
        if (!check(T_SEMI)) n->init = parseExpr();
        expect(T_SEMI, "';'");
        return n;
    }
    case KW_BREAK: {
        advanceTok(); expect(T_SEMI, "';'");
        Node *n = newNode(N_BREAK); n->line = t->line; return n;
    }
    case KW_CONTINUE: {
        advanceTok(); expect(T_SEMI, "';'");
        Node *n = newNode(N_CONTINUE); n->line = t->line; return n;
    }
    case KW_PRINT: case KW_INPUT: {
        int isPrint = (t->type == KW_PRINT);
        advanceTok();
        Node *n = newNode(isPrint ? N_PRINT : N_INPUT);
        n->line = t->line;
        expect(T_LPAREN, "'('");
        Node *args = NULL, **tail = &args;
        if (!check(T_RPAREN)) {
            do {
                Node *a = parseExpr();
                *tail = a; tail = &a->next;
            } while (match(T_COMMA));
        }
        expect(T_RPAREN, "')'");
        expect(T_SEMI, "';'");
        n->args = args;
        return n;
    }
    case T_SEMI:
        advanceTok();
        return newNode(N_EMPTY);
    default: {
        Node *e = parseExpr();
        expect(T_SEMI, "';'");
        return e;
    }
    }
}

Node *parseProgram(void) {
    Node *prog = newNode(N_PROGRAM);
    Node *list = NULL, **tail = &list;
    while (!check(T_EOF)) {
        int before = g_tpos;
        Node *s = parseStatement();
        if (s) { *tail = s; tail = &s->next; }
        if (g_tpos == before) advanceTok();
    }
    prog->body = list;
    return prog;
}

/* ---------- AST dump (useful for the report) ---------- */
static const char *nkName(NodeKind k) {
    switch (k) {
    case N_PROGRAM: return "PROGRAM";   case N_VAR_DECL: return "VAR_DECL";
    case N_FUNC_DECL: return "FUNC";    case N_PARAM: return "PARAM";
    case N_BLOCK: return "BLOCK";       case N_IF: return "IF";
    case N_WHILE: return "WHILE";       case N_DO_WHILE: return "DO_WHILE";
    case N_FOR: return "FOR";           case N_SWITCH: return "SWITCH";
    case N_CASE: return "CASE";         case N_RETURN: return "RETURN";
    case N_PRINT: return "PRINT";       case N_INPUT: return "INPUT";
    case N_BREAK: return "BREAK";       case N_CONTINUE: return "CONTINUE";
    case N_ASSIGN: return "ASSIGN";     case N_BINOP: return "BINOP";
    case N_UNOP: return "UNOP";         case N_CALL: return "CALL";
    case N_INDEX: return "INDEX";       case N_IDENT: return "IDENT";
    case N_INT_LIT: return "INT";       case N_FLOAT_LIT: return "FLOAT";
    case N_CHAR_LIT: return "CHAR";     case N_STRING_LIT: return "STRING";
    case N_BOOL_LIT: return "BOOL";     default: return "EMPTY";
    }
}

static const char *opText(int op) {
    switch (op) {
    case T_PLUS: return "+";  case T_MINUS: return "-"; case T_STAR: return "*";
    case T_SLASH: return "/"; case T_PERCENT: return "%"; case T_GT: return ">";
    case T_LT: return "<";    case T_GE: return ">=";   case T_LE: return "<=";
    case T_EQ: return "==";   case T_NE: return "!=";   case T_AND: return "&&";
    case T_OR: return "||";   case T_NOT: return "!";   default: return "?";
    }
}

void printAST(Node *n, int d) {
    for (; n; n = n->next) {
        for (int i = 0; i < d; i++) printf("  ");
        printf("%s", nkName(n->kind));
        if (n->name)    printf(" %s", n->name);
        if (n->kind == N_BINOP || n->kind == N_UNOP) printf(" '%s'", opText(n->op));
        if (n->kind == N_VAR_DECL || n->kind == N_PARAM || n->kind == N_FUNC_DECL)
            printf(" : %s%s", typeName(n->declType), n->isArray ? "[]" : "");
        else if (n->type != TY_NONE && n->kind != N_CASE)
            printf(" : %s", typeName(n->type));
        if (n->kind == N_INT_LIT)    printf(" %d", n->intVal);
        if (n->kind == N_FLOAT_LIT)  printf(" %g", n->floatVal);
        if (n->kind == N_CHAR_LIT)   printf(" '%c'", n->charVal);
        if (n->kind == N_STRING_LIT) printf(" \"%s\"", n->strVal);
        if (n->kind == N_BOOL_LIT)   printf(" %s", n->boolVal ? "true" : "false");
        printf("\n");

        printAST(n->left,  d + 1);
        printAST(n->right, d + 1);
        printAST(n->caseExpr, d + 1);
        printAST(n->initStmt, d + 1);
        printAST(n->cond,  d + 1);
        printAST(n->init,  d + 1);
        printAST(n->then,  d + 1);
        printAST(n->els,   d + 1);
        printAST(n->update,d + 1);
        printAST(n->index, d + 1);
        printAST(n->args,  d + 1);
        printAST(n->body,  d + 1);
        printAST(n->cases, d + 1);
    }
}
