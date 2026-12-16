#include "codegen.h"
#include "verify.h"

#if defined(__GNUC__) || defined(__clang__)
    __attribute__((format(printf, 2, 3)))
#endif
static void EmitLine(Codegen* cg, const char* fmt, ...);

/////////////////////////////////////////////////////////// ---- ///////////////////////////////////////////////////////////
void CodegenInit(Codegen* cg, FILE* out) {
    HARD_ASSERT(cg != NULL, NULL_ERROR);
    HARD_ASSERT(out != NULL, NULL_ERROR);

    cg->out = out;
    cg->label_counter = 0;
    cg->error_count = 0;
    cg->cur_func_id = 0;
    cg->cur_ep_label = 0;
}

void CodegenDestroy(Codegen* cg) {
    HARD_ASSERT(cg != NULL, NULL_ERROR);

    cg->out = NULL;
    cg->label_counter = 0;
    cg->error_count = 0;
    cg->cur_func_id = 0;
    cg->cur_ep_label = 0;
}

static int NewLabel(Codegen* cg) {
    return cg->label_counter++;
}

static void EmitLine(Codegen* cg, const char* fmt, ...) {
    HARD_ASSERT(cg != NULL, NULL_ERROR);
    HARD_ASSERT(fmt != NULL, NULL_ERROR);

    va_list args = {};
    va_start(args, fmt);
    int written = vfprintf(cg->out, fmt, args);
    va_end(args);

    if (written < 0) {
        LOGG("codegen: write error to output stream\n");
        cg->error_count++;
        return;
    }

    if (fprintf(cg->out, "\n") < 0) {
        LOGG("codegen: write error to output stream\n");
        cg->error_count++;
    }
}

static void EmitPrologue(Codegen* cg, int argc) {
    for (int i = argc - 1; i >= 0; i--)
        EmitLine(cg, "pop [BP+%d]", i);
}

static void EmitEpilogue(Codegen* cg) {
    EmitLine(cg, "pop BP");
    EmitLine(cg, "ret");
}

static void GenExpr(Codegen* cg, const Node* node, const VarTable* vt);
static void GenStmt(Codegen* cg, const Node* node, const VarTable* vt);

static void EmitCallArgs(Codegen* cg, const Node* call, const VarTable* vt) {
    for (const Node* arg = call->left; arg != NULL; arg = arg->next)
        GenExpr(cg, arg, vt);
}

static void EmitBP(Codegen* cg, const VarTable* vt) {
    int caller_fs = VarTableFrameSize(vt, cg->cur_func_id);
    EmitLine(cg, "push BP");
    EmitLine(cg, "push %d", caller_fs);
    EmitLine(cg, "add");
    EmitLine(cg, "pop BP");
}

static void EmitCallExpr(Codegen* cg, const Node* call, const VarTable* vt) {
    EmitLine(cg, "push BP");
    EmitCallArgs(cg, call, vt);
    EmitBP(cg, vt);
    EmitLine(cg, "call %s", call->atom.value.var_name);
    EmitLine(cg, "push RX");
}

static void EmitCallStmt(Codegen* cg, const Node* call, const VarTable* vt) {
    EmitLine(cg, "push BP");
    EmitCallArgs(cg, call, vt);
    EmitBP(cg, vt);
    EmitLine(cg, "call %s", call->atom.value.var_name);
}

static void GenExprOp(Codegen* cg, const Node* node, const VarTable* vt) {
    int op = node->atom.value.op_code;

    if (op == OP_SQRT) {
        GenExpr(cg, node->left, vt);
        EmitLine(cg, "sqrt");
        return;
    }

    GenExpr(cg, node->left,  vt);
    GenExpr(cg, node->right, vt);

    switch (op) {
        case OP_ADD:  EmitLine(cg, "add");  break;
        case OP_SUB:  EmitLine(cg, "sub");  break;
        case OP_MUL:  EmitLine(cg, "mul");  break;
        case OP_DIV:  EmitLine(cg, "div");  break;
        case OP_LT:   EmitLine(cg, "lt");   break;
        case OP_GT:   EmitLine(cg, "gt");   break;
        case OP_LE:   EmitLine(cg, "le");   break;
        case OP_GE:   EmitLine(cg, "ge");   break;
        case OP_EQ:   EmitLine(cg, "eq");   break;
        case OP_NE:   EmitLine(cg, "ne");   break;
        case OP_AND:  EmitLine(cg, "land"); break;
        case OP_OR:   EmitLine(cg, "lor");  break;
        default:
            LOGG("codegen: unknown op_code %d\n", node->atom.value.op_code);
            cg->error_count++;
            EmitLine(cg, "push 0");
            break;
    }
}

static void GenExpr(Codegen* cg, const Node* node, const VarTable* vt) {
    if (node == NULL) { EmitLine(cg, "push 0"); return; }

    switch (node->type) {
        case TYPE_VAL:
            EmitLine(cg, "push %lld", (long long)node->atom.value.num);
            break;
        
        case TYPE_VAR: {
            HARD_ASSERT(node->atom.kind == ATOM_VAR && node->atom.value.var_name != NULL, NULL_ERROR);

            int idx = VarTableFind(vt, node->atom.value.var_name, cg->cur_func_id);
            if (idx < 0) {
                LOGG("codegen: undeclared variable '%s'\n", node->atom.value.var_name);
                cg->error_count++;
                EmitLine(cg, "push 0");
                break;
            }
            int slot = vt->data[idx].slot;
            EmitLine(cg, "push [BP+%d]", slot);
            break;
        }

        case TYPE_OP:
            GenExprOp(cg, node, vt);
            break;
        
        case TYPE_CALL:
            EmitCallExpr(cg, node, vt);
            break;
        
        default:
            LOGG("codegen: unexpected node type %d in expression\n", node->type);
            cg->error_count++;
            EmitLine(cg, "push 0");
            break;
    }
}

static void GenStmtDecl(Codegen* cg, const Node* node, const VarTable* vt) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(node->atom.kind == ATOM_VAR && node->atom.value.var_name != NULL, NULL_ERROR)

    if (node->left == NULL) return;

    int idx = VarTableFind(vt, node->atom.value.var_name, cg->cur_func_id);
    if (idx < 0) {
        LOGG("codegen: decl '%s' not in VarTable\n", node->atom.value.var_name);
        cg->error_count++;
        return;
    }
    int slot = vt->data[idx].slot;

    GenExpr(cg, node->left, vt);
    EmitLine(cg, "pop [BP+%d]", slot);
}

static void GenStmtAssign(Codegen* cg, const Node* node, const VarTable* vt) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(node->left != NULL && node->left->type == TYPE_VAR, NULL_ERROR);
    HARD_ASSERT(node->right != NULL, NULL_ERROR);
    
    int idx = VarTableFind(vt, node->left->atom.value.var_name, cg->cur_func_id);
    if (idx < 0) {
        LOGG("codegen: assign to undel '%s'\n", node->left->atom.value.var_name);
        cg->error_count++;
        return;
    }
    int slot = vt->data[idx].slot;

    GenExpr(cg, node->right, vt);
    EmitLine(cg, "pop [BP+%d]", slot);
}

static void GenStmtIf(Codegen* cg, const Node* node, const VarTable* vt) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(node->left != NULL, NULL_ERROR);
    
    int label = NewLabel(cg);
    const Node* else_branch = (node->right != NULL) ? node->right->next : NULL;

    GenExpr(cg, node->left, vt);

    if (else_branch != NULL)
        EmitLine(cg, "jz L_else%d", label);
    else
        EmitLine(cg, "jz L_endif%d", label);

    if (node->right != NULL)
        GenStmt(cg, node->right, vt);

    if (else_branch != NULL) {
        EmitLine(cg, "jmp L_endif%d", label);
        EmitLine(cg, ":L_else%d", label);
        GenStmt(cg, else_branch, vt);
    }

    EmitLine(cg, ":L_endif%d", label);
}

static void GenStmtWhile(Codegen* cg, const Node* node, const VarTable* vt) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(node->left != NULL, NULL_ERROR);
    
    int label = NewLabel(cg);

    EmitLine(cg, ":L_start_while%d", label);
    GenExpr(cg, node->left, vt);
    EmitLine(cg, "jz L_end_while%d", label);
    GenStmt(cg, node->right, vt);
    EmitLine(cg, "jmp L_start_while%d", label);
    EmitLine(cg, ":L_end_while%d", label);
}

static void GenStmtPrint(Codegen* cg, const Node* node, const VarTable* vt) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(node->left != NULL, NULL_ERROR);

    GenExpr(cg, node->left, vt);
    EmitLine(cg, "out");
}

static void GenStmtInput(Codegen* cg, const Node* node, const VarTable* vt) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(node->atom.kind == ATOM_VAR && node->atom.value.var_name != NULL, NULL_ERROR);

    int idx = VarTableFind(vt, node->atom.value.var_name, cg->cur_func_id);
    if (idx < 0) {
        LOGG("codegen: input to undeclared '%s'\n", node->atom.value.var_name);
        cg->error_count++;
        return;
    }
    int slot = vt->data[idx].slot;

    EmitLine(cg, "in");
    EmitLine(cg, "pop [BP+%d]", slot);
}

static void GenStmtBlock(Codegen* cg, const Node* node, const VarTable* vt) {
    for (const Node* s = node->left; s != NULL; s = s->next)
        GenStmt(cg, s, vt);
}

static void GenStmt(Codegen* cg, const Node* node, const VarTable* vt) {
    if (node == NULL) return;

    switch (node->type) {
        case TYPE_BLOCK:  GenStmtBlock (cg, node, vt); break;
        case TYPE_DECL:   GenStmtDecl  (cg, node, vt); break;
        case TYPE_ASSIGN: GenStmtAssign(cg, node, vt); break;
        case TYPE_IF:     GenStmtIf    (cg, node, vt); break;
        case TYPE_WHILE:  GenStmtWhile (cg, node, vt); break;
        case TYPE_PRINT:  GenStmtPrint (cg, node, vt); break;
        case TYPE_INPUT:  GenStmtInput (cg, node, vt); break;
        case TYPE_CALL:   EmitCallStmt (cg, node, vt); break;
        case TYPE_RETURN:
            if (node->left != NULL) GenExpr(cg, node->left, vt);
            else EmitLine(cg, "push 0");
            EmitLine(cg, "pop RX");
            EmitLine(cg, "jmp L_return%d", cg->cur_ep_label);
            break;

        case TYPE_VAL: case TYPE_VAR: case TYPE_OP:
            GenExpr(cg, node, vt);
            EmitLine(cg, "pop OX");
            break;
        
        default:
            LOGG("codegen: unexpected node type %d in statement\n", node->type);
            cg->error_count++;
            break;
    }
}

static void EmitFunction(Codegen* cg, const Node* func, const VarTable* vt, const FuncTable* ft) {
    int func_id = FuncTableGetId(ft, func->atom.value.var_name);
    HARD_VERIFY(func_id >= 0, NULL_ERROR);
    cg->cur_func_id = func_id;

    int argc = 0;
    for (const Node* par = func->left; par != NULL; par = par->next) argc++;

    cg->cur_ep_label = NewLabel(cg);
    EmitLine(cg, ":%s", func->atom.value.var_name);
    EmitPrologue(cg, argc);

    if (func->right != NULL) GenStmt(cg, func->right, vt);

    EmitLine(cg, "push 0");
    EmitLine(cg, "pop RX");
    EmitLine(cg, ":L_return%d", cg->cur_ep_label);
    EmitEpilogue(cg);
}

int GenerateAssembly(Codegen* cg, const Node* root, const VarTable* vt, const FuncTable* ft) {
    HARD_ASSERT(cg != NULL, NULL_ERROR);
    HARD_ASSERT(cg->out != NULL, NULL_ERROR);
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    
    int verify_errors = VerifyProgram(root, vt, ft);
    if (verify_errors > 0) {
        LOGG("codegen: %d verification error(s), aborting\n", verify_errors);
        cg->error_count += verify_errors;
        return 1;
    }

    if (root == NULL || root->type != TYPE_FUNC) {
        cg->error_count++;
        return 1;
    }

    EmitLine(cg, "push 0");
    EmitLine(cg, "pop BP");
    EmitLine(cg, "push BP");
    EmitLine(cg, "call %s", root->atom.value.var_name);
    EmitLine(cg, "hlt");

    for (const Node* func = root; func != NULL; func = func->next)
        if (func->type == TYPE_FUNC) EmitFunction(cg, func, vt, ft);

    return cg->error_count > 0 ? 1 : 0;
}

int GenerateAssemblyToFile(const Node* root, const VarTable* vt, const FuncTable* ft, const char* filename) {
    HARD_ASSERT(filename != NULL, NULL_ERROR);

    FILE* out = fopen(filename, "w");
    if (out == NULL) {
        LOGG("codegen: cannot open '%s' for writing\n", filename);
        return 1;
    }

    Codegen cg = {};
    CodegenInit(&cg, out);
    int status = GenerateAssembly(&cg, root, vt, ft);
    CodegenDestroy(&cg);

    fclose(out);
    return status;
}