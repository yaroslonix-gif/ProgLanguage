#include "parser.h"

/////////////////////////////////////////////////////////// ----- ///////////////////////////////////////////////////////////
static Token* Peek(Parser* ps);
static Token* Next(Parser* ps);
static int CheckPunct(Parser* ps, char c);
static int MatchPunct(Parser* ps, char c);
static int CheckKw(Parser* ps, int kw);
static int MatchKw(Parser* ps, int kw);
static int CheckOp(Parser* ps, int op);
static int MatchOp(Parser* ps, int op);
static const char* AtomKindName(AtomKind kind);

/////////////////////////////////////////////////////////// ----- ///////////////////////////////////////////////////////////
void InitParser(Parser* ps, TokenizedCode* tc, VarTable* vt, FuncTable* ft) {
    HARD_ASSERT(ps != NULL, NULL_ERROR);
    HARD_ASSERT(tc != NULL, NULL_ERROR);
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    HARD_ASSERT(ft != NULL, NULL_ERROR);

    ps->tc = tc;
    ps->vt = vt;
    ps->ft = ft;
    ps->pos = 0;
    ps->err_cnt = 0;
    ps->cur_func_id = 0;
}

void DownloadTreeG(struct bin_tree* tree, const char* filename, VarTable* vt, FuncTable* ft) {
    HARD_ASSERT(tree != NULL, NULL_ERROR);
    HARD_ASSERT(filename != NULL, NULL_ERROR);
    HARD_ASSERT(vt != NULL, NULL_ERROR);

    int source = open(filename, O_RDONLY);
    if (source == -1) {
        LOGG("CAN'T OPEN FILE, fallback to default tree\n");
        DefaultTree(tree);
        return;
    }

    struct Text text = {};
    read_file_in_one_buf(source, &text);
    close(source);

    TokenizedCode tc = {};
    InitTokenizedCode(&tc);
    TokenizeCode(&tc, text.data, text.data_sz);
    TokenizedCodePrint(&tc, stderr);

    if (tc.err_cnt > 0) {
        LOGG("lexer errors, fallback to default tree\n");
        FreeTokenizedCode(&tc);
        free_text(&text);
        DefaultTree(tree);
        return;
    }

    Parser ps = {};
    InitParser(&ps, &tc, vt, ft);
    tree->root = ParseProgram(&ps);

    FreeTokenizedCode(&tc);
    free_text(&text);

    if (ps.err_cnt > 0 || tree->root == NULL) {
        LOGG("parse errors, fallback to default tree\n");
        DestroyTree(tree);
        DefaultTree(tree);
        VarTableFree(vt);
        VarTableInit(vt);
        FuncTableFree(ft);
        FuncTableInit(ft);
        return;
    }

    VarTableReportUnused(vt);
}

/////////////////////////////////////////////////////////// ----- ///////////////////////////////////////////////////////////
Node* ParseProgram(Parser* ps) {
    HARD_ASSERT(ps != NULL, NULL_ERROR);
    if (Peek(ps)->atom.kind == ATOM_EOF) return NULL;
    Node* first = ParseFuncDecl(ps);
    if (first == NULL) return NULL;
    if (strcmp(first->atom.value.var_name, "main") != 0) {
        SyntaxError(ps, "first function must be 'main'");
        _DestroySubTree(first);
        return NULL;
    }

    Node* head = first;
    Node* tail = first;
    while (Peek(ps)->atom.kind != ATOM_EOF) {
        size_t before = ps->pos;
        Node* func = ParseFuncDecl(ps);

        if (ps->pos == before) {
            Next(ps);
            continue;
        }
        if (func == NULL) continue;

        tail->next = func;
        tail = func;
    }
    return head;
}

Node* ParseFuncDecl(Parser* ps) {
    if (!MatchKw(ps, KW_FUNC)) { SyntaxError(ps, "expected 'func'"); return NULL; }

    Token* name_tok = Peek(ps);
    if (name_tok->atom.kind != ATOM_VAR) { SyntaxError(ps, "expected function name"); return NULL; }
    const char* name = name_tok->atom.value.var_name;
    size_t line = name_tok->line;
    size_t col = name_tok->col;
    Next(ps);

    int func_id = FuncTableAdd(ps->ft, name, line, col);
    if (func_id < 0) return NULL;
    ps->cur_func_id = func_id;

    if (!MatchPunct(ps, '(')) { SyntaxError(ps, "expected '('"); return NULL; }

    Node* params = NULL;
    Node** tail = &params;
    int argc = 0;
    while (!CheckPunct(ps, ')') && Peek(ps)->atom.kind != ATOM_EOF) {
        Token* par = Peek(ps);
        if (par->atom.kind != ATOM_VAR) { SyntaxError(ps, "expected param name"); return NULL; }
        VarTableAdd(ps->vt, par->atom.value.var_name, func_id, par->line, par->col);
        Node* param = MakeDeclNode(par->atom.value.var_name, NULL);
        *tail = param;
        tail = &param->next;
        argc++;
        Next(ps);
        if (!MatchPunct(ps, ',')) break;
    }
    if (!MatchPunct(ps, ')')) { SyntaxError(ps, "expected ')'"); return NULL; }

    FuncTableSetArgCount(ps->ft, func_id, argc);

    if (!CheckPunct(ps, '{')) { SyntaxError(ps, "expected '{'"); return NULL; }

    Node* body = ParseBlock(ps);

    return MakeFuncNode(name, params, body);
}

Node* ParseStatement(Parser* ps) {
    HARD_ASSERT(ps != NULL, NULL_ERROR);

    Token* t = Peek(ps);
    if (t->atom.kind == ATOM_KW) {
        switch(t->atom.value.kw) {
            case KW_INT:    return ParseDecl(ps);
            case KW_IF:     return ParseIf(ps);
            case KW_WHILE:  return ParseWhile(ps);
            case KW_PRINT:  return ParsePrint(ps);
            case KW_INPUT:  return ParseInput(ps);
            case KW_RETURN: return ParseReturn(ps);
            case KW_CALL:   return ParseCallStmt(ps);
            case KW_FUNC:
                SyntaxError(ps, "'func' not allowed inside function");
                Next(ps);
                return NULL;
            case KW_ELSE:
                SyntaxError(ps, "'else' with out matching 'if'");
                Next(ps);
                return NULL;
            default:
                SyntaxError(ps, "unexpected keyword at statement start");
                Next(ps);
                return NULL;
        }
    }

    if (t->atom.kind == ATOM_PUNCT) {
        if (t->atom.value.punct == '{') return ParseBlock(ps);
        if (t->atom.value.punct == ';') { Next(ps); return NULL; }
    }

    if (t->atom.kind == ATOM_VAR) {
        size_t save = ps->pos;
        Next(ps);
        int is_call = CheckPunct(ps, '(');
        ps->pos = save;
        return is_call ? ParseCallStmt(ps) : ParseAssign(ps);
    }

    SyntaxError(ps, "expected statement");
    if (t->atom.kind != ATOM_EOF) Next(ps);
    return NULL;
}

Node* ParseBlock(Parser* ps) {
    HARD_ASSERT(ps != NULL, NULL_ERROR);

    Next(ps);
    Node* head = NULL;
    Node** tail = &head;

    while (Peek(ps)->atom.kind != ATOM_EOF && !CheckPunct(ps, '}')) {
        size_t before = ps->pos;
        Node* stmt = ParseStatement(ps);

        if (ps->pos == before) {
            Next(ps);
            continue;
        }
        if (stmt == NULL) continue;

        *tail = stmt;
        while (*tail != NULL)
            tail = &(*tail)->next;
    }

    if (!MatchPunct(ps, '}')) SyntaxError(ps, "expected '}'");

    return MakeBlockNode(head);
}

Node* ParseDecl(Parser* ps) {
    HARD_ASSERT(ps != NULL, NULL_ERROR);

    Next(ps);

    Node* head = NULL;
    Node** tail = &head;

    for (;;) {
        Token* name_tok = Peek(ps);
        if (name_tok->atom.kind != ATOM_VAR) {
            SyntaxError(ps, "expected identifier after 'int'");
            break;
        }

        const char* name = name_tok->atom.value.var_name;
        size_t line = name_tok->line;
        size_t col = name_tok->col;

        VarTableAdd(ps->vt, name, ps->cur_func_id, line, col);
        Next(ps);

        Node* init = NULL;
        if (MatchOp(ps, OP_ASSIGN)) 
            init = ParseExpr(ps);
        
        Node* decl = MakeDeclNode(name_tok->atom.value.var_name, init);
        *tail = decl;
        tail = &decl->next;

        if (!MatchPunct(ps, ',')) break;
    }

    if (!MatchPunct(ps, ';'))
        SyntaxError(ps, "expected ';' after declaration");

    return head;
}

Node* ParseIf(Parser* ps) {
    HARD_ASSERT(ps != NULL, NULL_ERROR);

    Next(ps);
    if (!MatchPunct(ps, '('))
        SyntaxError(ps, "expected '(' after 'if'");
    
    Node* cond = ParseExpr(ps);
    if (!MatchPunct(ps, ')'))
        SyntaxError(ps, "expected ')' after if condition");
    
    Node* then_b = ParseStatement(ps);
    Node* else_b = NULL;
    if (MatchKw(ps, KW_ELSE))
        else_b = ParseStatement(ps);

    Node* if_node = MakeIfNode(cond, then_b);
    if (else_b != NULL) {
        if (if_node->right != NULL && if_node->right->type != TYPE_BLOCK)
            if_node->right = MakeBlockNode(if_node->right);
        if (if_node->right != NULL) {
            if_node->right->next = else_b;
            else_b->parent = if_node;
        }
    }
    return if_node;
}

Node* ParseWhile(Parser* ps) {
    HARD_ASSERT(ps != NULL, NULL_ERROR);

    Next(ps);
    if (!MatchPunct(ps, '('))
        SyntaxError(ps, "expected '(' after 'while'");
    
    Node* cond = ParseExpr(ps);
    if (!MatchPunct(ps, ')'))
        SyntaxError(ps, "expected ')' after while condition");
    
    Node* body = ParseStatement(ps);
    return MakeWhileNode(cond, body);
}

Node* ParsePrint(Parser* ps) {
    HARD_ASSERT(ps != NULL, NULL_ERROR);

    Next(ps);

    Node* expr = ParseExpr(ps);
    if (!MatchPunct(ps, ';'))
        SyntaxError(ps, "expected ';' after print");

    return MakePrintNode(expr);
}

Node* ParseInput(Parser* ps) {
    HARD_ASSERT(ps != NULL, NULL_ERROR);

    Next(ps);

    Token* name_tok = Peek(ps);
    if (name_tok->atom.kind != ATOM_VAR) {
        SyntaxError(ps, "expected variable name after 'input'");
        return NULL;
    }

    const char* name = name_tok->atom.value.var_name;
    size_t line = name_tok->line, col = name_tok->col;

    VarTableUse(ps->vt, name, ps->cur_func_id, line, col);
    Next(ps);

    if (!MatchPunct(ps, ';'))
        SyntaxError(ps, "expected ';' after input");

    return MakeInputNode(name);
}

Node* ParseAssign(Parser* ps) {
    HARD_ASSERT(ps != NULL, NULL_ERROR);

    Token* name_tok = Peek(ps);
    size_t line = name_tok->line, col = name_tok->col;
    Node* lhs = MakeVarNode(name_tok->atom.value.var_name);
    VarTableUse(ps->vt, name_tok->atom.value.var_name, ps->cur_func_id, line, col);
    Next(ps);

    if (!MatchOp(ps, OP_ASSIGN)) {
        SyntaxError(ps, "expected '=' after identifier in statement");
        _DestroySubTree(lhs);
        return NULL;
    }

    Node* rhs = ParseExpr(ps);
    if (!MatchPunct(ps, ';'))
        SyntaxError(ps, "expected ';' after assignment");
    
    return MakeAssignNode(lhs, rhs);
}

Node* ParseReturn(Parser* ps) {
    Next(ps);
    Node* expr = NULL;
    if (!CheckPunct(ps, ';')) expr = ParseExpr(ps);
    if (!MatchPunct(ps, ';')) SyntaxError(ps, "expected ';' after return");
    return MakeReturnNode(expr);
}

Node* ParseCallStmt(Parser* ps) {
    MatchKw(ps, KW_CALL);
    Token* name_tok = Peek(ps);
    if (name_tok->atom.kind != ATOM_VAR) { SyntaxError(ps, "expected function name"); return NULL; }
    const char* name = name_tok->atom.value.var_name;
    Next(ps);
    if (!MatchPunct(ps, '(')) { SyntaxError(ps, "expected '('"); return NULL; }
    Node* args = ParesArgList(ps);
    if (!MatchPunct(ps, ')')) SyntaxError(ps, "expected ')'");
    if (!MatchPunct(ps, ';')) SyntaxError(ps, "expected ';' after call");
    return MakeCallNode(name, args);
}

Node* ParesArgList(Parser* ps) {
    Node* args = NULL;
    Node** tail = &args;
    if (!CheckPunct(ps, ')')) {
        for (;;) {
            Node* arg = ParseExpr(ps);
            if (arg == NULL) break;
            *tail = arg;
            tail = &arg->next;
            if (!MatchPunct(ps, ',')) break;
        }
    }
    return args;
}

/////////////////////////////////////////////////////////// ParseExpr ///////////////////////////////////////////////////////////
Node* ParseExpr(Parser* ps) {    
    return ParseLogicalOr(ps);
}

Node* ParseLogicalOr(Parser* ps) {
    Node* node = ParseLogicalAnd(ps);
    while (CheckOp(ps, OP_OR)) {
        Next(ps);
        Node* rhs = ParseLogicalAnd(ps);
        node = MakeOpNode(OP_OR, node, rhs);
    }
    return node;
}

Node* ParseLogicalAnd(Parser* ps) {
    Node* node = ParseEquality(ps);
    while (CheckOp(ps, OP_AND)) {
        Next(ps);
        Node* rhs = ParseEquality(ps);
        node = MakeOpNode(OP_AND, node, rhs);
    }
    return node;
}

Node* ParseEquality(Parser* ps) {
    Node* node = ParseRelational(ps);
    while (CheckOp(ps, OP_EQ) || CheckOp(ps, OP_NE)) {
        int op = Peek(ps)->atom.value.op_code;
        Next(ps);
        Node* rhs = ParseRelational(ps);
        node = MakeOpNode(op, node, rhs);
    }
    return node;
}

Node* ParseRelational(Parser* ps) {
    Node* node = ParseAdditive(ps);
    while (CheckOp(ps, OP_LT) || CheckOp(ps, OP_GT) || CheckOp(ps, OP_LE) || CheckOp(ps, OP_GE)) {
        int op = Peek(ps)->atom.value.op_code;
        Next(ps);
        Node* rhs = ParseAdditive(ps);
        node = MakeOpNode(op, node, rhs);
    }
    return node;
}

Node* ParseAdditive(Parser* ps) {
    Node* node = ParseMultiply(ps);
    while (CheckOp(ps, OP_ADD) || CheckOp(ps, OP_SUB)) {
        int op = Peek(ps)->atom.value.op_code;
        Next(ps);
        Node* rhs = ParseMultiply(ps);
        node = MakeOpNode(op, node, rhs);
    }
    return node;
}

Node* ParseMultiply(Parser* ps) {
    Node* node = ParseUnary(ps);
    while (CheckOp(ps, OP_MUL) || CheckOp(ps, OP_DIV)) {
        int op = Peek(ps)->atom.value.op_code;
        Next(ps);
        Node* rhs = ParseUnary(ps);
        node = MakeOpNode(op, node, rhs);
    }
    return node;
}

Node* ParseUnary(Parser* ps) {
    if (CheckOp(ps, OP_SUB)) {
        Next(ps);
        Node* operand = ParseUnary(ps);
        return MakeOpNode(OP_SUB, MakeValNode(0), operand);
    }
    if (CheckKw(ps, KW_SQRT)) return ParseSqrt(ps);
    return ParsePrimary(ps);
}

Node* ParseSqrt(Parser* ps) {
    Next(ps);
    if (!MatchPunct(ps, '(')) { SyntaxError(ps, "expected '(' after 'sqrt'"); return NULL; }
    Node* arg = ParseExpr(ps);
    if (!MatchPunct(ps, ')')) { SyntaxError(ps, "expected ')' after 'sqrt' argument"); return NULL; }
    return MakeOpNode(OP_SQRT, arg, NULL);
}

Node* ParsePrimary(Parser* ps) {
    Token* t = Peek(ps);

    if (t->atom.kind == ATOM_NUM) {
        Node* node = MakeValNode(t->atom.value.num);
        Next(ps);
        return node;
    }

    if (t->atom.kind == ATOM_VAR) {
        const char* name = t->atom.value.var_name;
        size_t line = t->line;
        size_t col = t->col;
        Next(ps);
        if (CheckPunct(ps, '(')) {
            Next(ps);
            Node* args = ParesArgList(ps);
            if (!MatchPunct(ps, ')')) SyntaxError(ps, "expected ')' after args");
            return MakeCallNode(name, args);
        }
        VarTableUse(ps->vt, name, ps->cur_func_id, line, col);
        return MakeVarNode(name);
    }

    if (t->atom.kind == ATOM_PUNCT && t->atom.value.punct == '(') {
        Next(ps);
        Node* inner = ParseExpr(ps);
        if (!MatchPunct(ps, ')'))
            SyntaxError(ps, "expected ')' after expression");
        
        return inner != NULL ? inner : MakeValNode(0);
    }

    SyntaxError(ps, "expected expression");
    if (t->atom.kind != ATOM_EOF) Next(ps);

    return MakeValNode(0);
}

/////////////////////////////////////////////////////////// ----- ///////////////////////////////////////////////////////////
static Token* Peek(Parser* ps) {
    HARD_ASSERT(ps != NULL, NULL_ERROR);
    HARD_ASSERT(ps->tc != NULL, NULL_ERROR);
    HARD_ASSERT(ps->tc->len > 0, NULL_ERROR);

    size_t idx = ps->pos;
    if (idx >= ps->tc->len) idx = ps->tc->len - 1;
    return &ps->tc->tokens[idx];
}

static Token* Next(Parser* ps) {
    Token* t = Peek(ps);
    if (t->atom.kind != ATOM_EOF) ps->pos++;
    return t;
}

static int CheckPunct(Parser* ps, char c) {
    Token* t = Peek(ps);
    return t->atom.kind == ATOM_PUNCT && t->atom.value.punct == c;
}

static int MatchPunct(Parser* ps, char c) {
    if (CheckPunct(ps, c)) { Next(ps); return 1; }
    return 0;
}

static int CheckKw(Parser* ps, int kw) {
    Token* t = Peek(ps);
    return t->atom.kind == ATOM_KW && t->atom.value.kw == kw;
}

static int MatchKw(Parser* ps, int kw) {
    if (CheckKw(ps, kw)) { Next(ps); return 1; }
    return 0;
}

static int CheckOp(Parser* ps, int op) {
    Token* t = Peek(ps);
    return t->atom.kind == ATOM_OP && t->atom.value.op_code == op;
}

static int MatchOp(Parser* ps, int op) {
    if (CheckOp(ps, op)) { Next(ps); return 1; }
    return 0;
}

//=============================================================================
static const char* AtomKindName(AtomKind kind) {
    switch (kind) {
        case ATOM_NUM:   return "number";
        case ATOM_VAR:   return "identifier";
        case ATOM_OP:    return "operator";
        case ATOM_KW:    return "keyword";
        case ATOM_PUNCT: return "punctuation";
        case ATOM_EOF:   return "EOF";
        default:         return "unknown";
    }
}

void SyntaxError(Parser* ps, const char* msg) {
    HARD_ASSERT(ps != NULL, NULL_ERROR);
    HARD_ASSERT(msg != NULL, NULL_ERROR);

    ps->err_cnt++;
    Token* t = Peek(ps);
    fprintf(stderr, "parse error at %zu:%zu: %s (got %s)\n", t->line, t->col, msg, AtomKindName(t->atom.kind));
}