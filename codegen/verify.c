#include "verify.h"

#include <string.h>

//================================= Лимиты =================================//

#define VERIFY_MAX_SLOTS    5000
#define VERIFY_MAX_DEPTH    10000
#define VERIFY_MAX_LIST_LEN 100000
#define VERIFY_MAX_ERRORS   100

static int VerifyNode(const Node* node, const VarTable* vt, const FuncTable* ft, int func_id, int depth);
static int VerifyList(const Node* first, const VarTable* vt, const FuncTable* ft, int func_id, int depth);


static int TooManyErrors(int err) {
    if (err > VERIFY_MAX_ERRORS) {
        LOGG("verify: too many errors, stopping\n");
        return 1;
    }
    return 0;
}

static int DepthExceeded(int depth) {
    if (depth > VERIFY_MAX_DEPTH) {
        LOGG("verify: depth limit %d exceeded (possible cycle or pathological nesting)\n",
             VERIFY_MAX_DEPTH);
        return 1;
    }
    return 0;
}

static int IsValidBinaryOp(int op) {
    switch (op) {
        case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV:
        case OP_LT:  case OP_GT:  case OP_LE:  case OP_GE:
        case OP_EQ:  case OP_NE:  case OP_AND: case OP_OR:
            return 1;
        case OP_UNKNOWN:
        case OP_ASSIGN:
        default:
            return 0;
    }
}

static int IsUnaryOp(int op) {
    switch (op) {
        case OP_SQRT: return 1;
        default: return 0;
    }
}

static int VarIsDeclared(const VarTable* vt, const char* name, int func_id) {
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    HARD_ASSERT(func_id >= 0 && func_id < MAX_FUNCS, NULL_ERROR);
    return name != NULL && VarTableFind(vt, name, func_id) >= 0;
}

//================================= VarTable =================================//
static int VerifyVarSymbol(const VarSymbol* sym, size_t idx, const FuncTable* ft) {
    HARD_ASSERT(sym != NULL, NULL_ERROR);
    HARD_ASSERT(ft != NULL, NULL_ERROR);

    if (sym->name == NULL) {
        LOGG("verify: var at index %zu has NULL name\n", idx);
        return 1;
    }

    int err = 0;

    if (sym->slot < 0 || sym->slot >= VERIFY_MAX_SLOTS) {
        LOGG("verify: var '%s' slot=%d out of RAM [0, %d)\n", sym->name, sym->slot, VERIFY_MAX_SLOTS);
        err++;
    }

    if (sym->func_id < 0 || (size_t)sym->func_id >= ft->count) {
        LOGG("verify: var '%s' func_id=%d, but FuncTable has only %zu functions(s)\n", sym->name, sym->func_id, ft->count);
        err++;
    }

    return err;
}

static int VerifyVarDuplicates(const VarTable* vt, size_t idx) {
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    HARD_ASSERT(idx < vt->count, NULL_ERROR);

    const VarSymbol* sym = &vt->data[idx];
    if (sym->name == NULL) return 0;

    int err = 0;
    for (size_t j = idx + 1; j < vt->count; j++) {
        const VarSymbol* tmp = &vt->data[j];
        if (tmp->name == NULL) continue;
        if (tmp->func_id != sym->func_id) continue;
        if (strcmp(tmp->name, sym->name) != 0) continue;

        LOGG("verify: duplicate var '%s' func=%d (indices %zu, %zu)\n", sym->name, sym->func_id, idx, j);
        err++;
    }
    return err;
}

static int VerifyVars(const VarTable* vt, const FuncTable* ft) {
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    HARD_ASSERT(ft != NULL, NULL_ERROR);

    int err = 0;
    for (size_t i = 0; i < vt->count; i++) {
        err += VerifyVarSymbol(&vt->data[i], i, ft);
        err += VerifyVarDuplicates(vt, i);
        if (TooManyErrors(err)) return err;
    }
    return err;
}

//================================= AST: leafs =================================//

static int VerifyValNode(const Node* node) {
    HARD_ASSERT(node != NULL, NULL_ERROR);

    if (node->atom.kind != ATOM_NUM) {
        LOGG("verify: TYPE_VAL with atom.kind=%d (expected ATOM_NUM)\n", (int)node->atom.kind);
        return 1;
    }
    return 0;
}

static int VerifyVarNode(const Node* node, const VarTable* vt, int func_id) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(vt != NULL, NULL_ERROR);

    if (node->atom.kind != ATOM_VAR || node->atom.value.var_name == NULL) {
        LOGG("verify: TYPE_VAR without name\n");
        return 1;
    }

    if (!VarIsDeclared(vt, node->atom.value.var_name, func_id)) {
        LOGG("verify: use of undeclared '%s', func_id = %d\n", node->atom.value.var_name, func_id);
        return 1;
    }

    return 0;
}


//================================= AST: OPERATORS =================================//
static int VerifyOpNode(const Node* node, const VarTable* vt, const FuncTable* ft, int func_id, int depth) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(vt != NULL, NULL_ERROR);

    int err = 0;

    if (node->atom.kind != ATOM_OP) {
        LOGG("verify: TYPE_OP with atom.kind=%d (expected ATOM_OP)\n", (int)node->atom.kind);
        err++;
    }

    int is_un_op = IsUnaryOp(node->atom.value.op_code);

    if (!IsValidBinaryOp(node->atom.value.op_code) && !is_un_op) {
        LOGG("verify: TYPE_OP with invalid op_code %d\n", node->atom.value.op_code);
        err++;
    }

    if (node->left  == NULL && !is_un_op) { LOGG("verify: TYPE_OP binary without left operand\n");  err++; }
    if (node->left  == NULL &&  is_un_op) { LOGG("verify: TYPE_OP unary without left operand\n");   err++; }
    if (node->right == NULL && !is_un_op) { LOGG("verify: TYPE_OP binary without right operand\n"); err++; }
    if (node->right != NULL &&  is_un_op) { LOGG("verify: TYPE_OP unary with right operand\n");     err++; }

    err += VerifyNode(node->left,  vt, ft, func_id, depth + 1);
    err += VerifyNode(node->right, vt, ft, func_id, depth + 1);
    return err;
}

static int VerifyAssignNode(const Node* node, const VarTable* vt, const FuncTable* ft, int func_id, int depth) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(vt != NULL, NULL_ERROR);

    int err = 0;

    if (node->left == NULL) {
        LOGG("verify: TYPE_ASSIGN without lhs\n");
        err++;
    } else if (node->left->type != TYPE_VAR) {
        LOGG("verify: TYPE_ASSIGN lhs is type %d (expected TYPE_VAR)\n", (int)node->left->type);
        err++;
    }

    if (node->right == NULL) {
        LOGG("verify: TYPE_ASSIGN without rhs\n");
        err++;
    }

    err += VerifyNode(node->left,  vt, ft, func_id, depth + 1);
    err += VerifyNode(node->right, vt, ft, func_id, depth + 1);
    return err;
}

//================================= AST: Declaration =================================//
static int VerifyDeclNode(const Node* node, const VarTable* vt, const FuncTable* ft, int func_id, int depth) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(vt != NULL, NULL_ERROR);

    if (node->atom.kind != ATOM_VAR || node->atom.value.var_name == NULL) {
        LOGG("verify: TYPE_DECL without name\n");
        return 1;
    }

    int err = 0;
    if (!VarIsDeclared(vt, node->atom.value.var_name, func_id)) {
        LOGG("verify: TYPE_DECL '%s' not in VarTable\n", node->atom.value.var_name);
        err++;
    }

    err += VerifyNode(node->left, vt, ft, func_id, depth + 1);
    return err;
}

static int VerifyIfNode(const Node* node, const VarTable* vt, const FuncTable* ft, int func_id, int depth) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(vt != NULL, NULL_ERROR);

    if (node->left == NULL) {
        LOGG("verify: TYPE_IF without condition\n");
        return 1;
    }

    int err = 0;
    err += VerifyNode(node->left,  vt, ft, func_id, depth + 1);   // cond
    err += VerifyNode(node->right, vt, ft, func_id, depth + 1);   // then

    if (node->right != NULL && node->right->next != NULL)
        err += VerifyNode(node->right->next, vt, ft, func_id, depth + 1);  // else

    return err;
}

static int VerifyWhileNode(const Node* node, const VarTable* vt, const FuncTable* ft, int func_id, int depth) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(vt != NULL, NULL_ERROR);

    if (node->left == NULL) {
        LOGG("verify: TYPE_WHILE without condition\n");
        return 1;
    }

    int err = 0;
    err += VerifyNode(node->left,  vt, ft, func_id, depth + 1);   // cond
    err += VerifyNode(node->right, vt, ft, func_id, depth + 1);   // body

    return err;
}

static int VerifyPrintNode(const Node* node, const VarTable* vt, const FuncTable* ft, int func_id, int depth) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(vt != NULL, NULL_ERROR);

    if (node->left == NULL) {
        LOGG("verify: TYPE_PRINT without expression\n");
        return 1;
    }
    return VerifyNode(node->left, vt, ft, func_id, depth + 1);
}

static int VerifyInputNode(const Node* node, const VarTable* vt, int func_id) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(vt != NULL, NULL_ERROR);

    if (node->atom.kind != ATOM_VAR || node->atom.value.var_name == NULL) {
        LOGG("verify: TYPE_INPUT without name\n");
        return 1;
    }
    if (!VarIsDeclared(vt, node->atom.value.var_name, func_id)) {
        LOGG("verify: TYPE_INPUT '%s' not in VarTable\n", node->atom.value.var_name);
        return 1;
    }
    return 0;
}

static int VerifyCallNode(const Node* node, const VarTable* vt, const FuncTable* ft, int func_id, int depth) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    HARD_ASSERT(ft != NULL, NULL_ERROR);

    if (node->atom.kind != ATOM_VAR || node->atom.value.var_name == NULL) {
        LOGG("verify: TYPE_CALL without name\n");
        return 1;
    }

    int err = 0;

    int call_id = FuncTableGetId(ft, node->atom.value.var_name);
    if (call_id < 0) {
        LOGG("verify: call to undefined function '%s'\n", node->atom.value.var_name);
        err++;
    } else {
        const FuncEntry* entry = FuncTableGet(ft, call_id);
        if (entry == NULL || entry->arg_count < 0) {
            LOGG("verify: function '%s' has no arg_count\n", node->atom.value.var_name);
            err++;
        } else {
            int argc = 0;
            for (const Node* arg = node->left; arg != NULL; arg = arg->next) argc++;

            if (argc != entry->arg_count) {
                LOGG("verify: call '%s' has %d arg(s), expected %d\n", node->atom.value.var_name, argc, entry->arg_count);
                err++;
            }
        }
    }

    for (const Node* arg = node->left; arg != NULL; arg = arg->next)
        err += VerifyNode(arg, vt, ft, func_id, depth + 1);

    return err;
}

static int VerifyReturnNode(const Node* node, const VarTable* vt, const FuncTable* ft, int func_id, int depth) {
    HARD_ASSERT(node != NULL, NULL_ERROR);

    if (func_id < 0) {
        LOGG("verify: 'return' outside function\n");
        return 1;
    }
    return VerifyNode(node->left, vt, ft, func_id, depth + 1);
}

static int VerifyFuncNode(const Node* node, const VarTable* vt, const FuncTable* ft) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    HARD_ASSERT(ft != NULL, NULL_ERROR);

    if (node->atom.kind != ATOM_VAR || node->atom.value.var_name == NULL) {
        LOGG("verify: TYPE_FUNC without name\n");
        return 1;
    }

    int func_id = FuncTableGetId(ft, node->atom.value.var_name);
    if (func_id < 0) {
        LOGG("verify: TYPE_FUNC '%s' without TYPE_BLOCK body\n", node->atom.value.var_name);
        return 1;
    }

    if (node->right == NULL || node->right->type != TYPE_BLOCK) {
        LOGG("verify: TYPE_FUNC '%s' without body\n", node->atom.value.var_name);
        return 1;
    }

    int err = 0;
    for (const Node* par = node->left; par != NULL; par = par->next) {
        if (par->type != TYPE_DECL) {
            LOGG("verify: param of '%s' is type %d (expected TYPE_DECL)\n", node->atom.value.var_name, (int)par->type);
            err++;
            continue;
        }

        if (par->left != NULL) {
            LOGG("verify: param '%s' of '%s' has init\n", par->atom.value.var_name, node->atom.value.var_name);
            err++;
        }

        if (par->atom.kind != ATOM_VAR || par->atom.value.var_name == NULL) {
            LOGG("verify: param of '%s' without name\n", node->atom.value.var_name);
            err++;
        } else if (!VarIsDeclared(vt, par->atom.value.var_name, func_id)) {
            LOGG("verify: param '%s' not in VarTable (func '%s')\n", par->atom.value.var_name, node->atom.value.var_name);
            err++;
        }
    }

    err += VerifyNode(node->right, vt, ft, func_id, 1);

    return err;

}

static int VerifyBlockNode(const Node* node, const VarTable* vt, const FuncTable* ft, int func_id, int depth) {
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(vt != NULL, NULL_ERROR);

    return VerifyList(node->left, vt, ft, func_id, depth + 1);
}

static int VerifyNode(const Node* node, const VarTable* vt, const FuncTable* ft, int func_id, int depth) {
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    HARD_ASSERT(ft != NULL, NULL_ERROR);

    if (node == NULL) return 0;
    if (DepthExceeded(depth)) return 1;

    switch (node->type) {
        case TYPE_VAL:    return VerifyValNode   (node);
        case TYPE_VAR:    return VerifyVarNode   (node, vt, func_id);
        case TYPE_OP:     return VerifyOpNode    (node, vt, ft, func_id, depth);
        case TYPE_ASSIGN: return VerifyAssignNode(node, vt, ft, func_id, depth);
        case TYPE_DECL:   return VerifyDeclNode  (node, vt, ft, func_id, depth);
        case TYPE_IF:     return VerifyIfNode    (node, vt, ft, func_id, depth);
        case TYPE_WHILE:  return VerifyWhileNode (node, vt, ft, func_id, depth);
        case TYPE_BLOCK:  return VerifyBlockNode (node, vt, ft, func_id, depth);
        case TYPE_PRINT:  return VerifyPrintNode (node, vt, ft, func_id, depth);
        case TYPE_INPUT:  return VerifyInputNode (node, vt, func_id);
        case TYPE_CALL:   return VerifyCallNode  (node, vt, ft, func_id, depth);
        case TYPE_RETURN: return VerifyReturnNode(node, vt, ft, func_id, depth);
        case TYPE_FUNC:
            LOGG("verify: nested TYPE_FUNC (only top-level allowed)\n");
            return 1;
        default:
            LOGG("verify: unknown node type %d\n", (int)node->type);
            return 1;
    }
}

static int VerifyList(const Node* first, const VarTable* vt, const FuncTable* ft, int func_id, int depth) {
    HARD_ASSERT(vt != NULL, NULL_ERROR);

    int err = 0;
    size_t iter = 0;

    for (const Node* node = first; node != NULL; node = node->next) {
        if (++iter > VERIFY_MAX_LIST_LEN) {
            LOGG("verify: sibling list too long (possible cycle)\n");
            return err + 1;
        }
        err += VerifyNode(node, vt, ft, func_id, depth);
        if (TooManyErrors(err)) break;
    }
    return err;
}


int VerifyProgram(const Node* root, const VarTable* vt, const FuncTable* ft) {
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    HARD_ASSERT(ft != NULL, NULL_ERROR);

    if (root == NULL) {
        LOGG("verify: NULL program\n");
        return 1;
    }

    if (root->type != TYPE_FUNC) {
        LOGG("verify: program must start with TYPE_FUNC, got type %d\n", (int)root->type);
        return 1;
    }

    int err = 0;
    if (ft->count == 0) {
        LOGG("verify: FuncTable is empty (need main)");
        return 1;
    }
    if (ft->data[0].name == NULL || strcmp(ft->data[0].name, "main") != 0) {
        LOGG("verify: first function in FuncTable must be 'main'\n");
        err++;
    }
    if (ft->data[0].arg_count != 0) {
        LOGG("verify: 'main' must have 0 parameters, has %d\n", ft->data[0].arg_count);
        err++;
    }

    for (size_t i = 0; i < ft->count; i++) {
        if (ft->data[i].name == NULL) {
            LOGG("verify: FuncTable[%zu] has NULL name\n", i);
            err++;
            continue;
        }
        if (ft->data[i].arg_count < 0) {
            LOGG("verify: func '%s' has no arg_count\n", ft->data[i].name);
            err++;
        }
        for (size_t j = i + 1; j < ft->count; j++) {
            if (ft->data[j].name != NULL && strcmp(ft->data[i].name, ft->data[j].name) == 0) {
                LOGG("verify: duplicate function '%s'\n", ft->data[i].name);
                err++;
            }
        }
    }

    size_t func_nodes = 0;
    for (const Node* func = root; func != NULL; func = func->next) {
        if (func->type != TYPE_FUNC) {
            LOGG("verify: non-function at top level (type %d)\n", (int)func->type);
            err++;
            continue;
        }
        func_nodes++;
    }
    if (func_nodes != ft->count) {
        LOGG("verify: AST has %zu function(s), FuncTable has %zu — mismatch\n", func_nodes, ft->count);
        err++;
    }

    err += VerifyVars(vt, ft);

    for (const Node* func = root; func != NULL; func = func->next) {
        if (func->type == TYPE_FUNC)
            err += VerifyFuncNode(func, vt, ft);
    }

    for (size_t i = 0; i < ft->count; i++) {
        if (ft->data[i].name == NULL) continue;

        int found = 0;
        for (const Node* func = root; func != NULL; func = func->next) {
            if (func->type == TYPE_FUNC && func->atom.value.var_name != NULL &&
                strcmp(func->atom.value.var_name, ft->data[i].name) == 0) {
                found = 1;
                break;
            }
        }

        if (found == 0) {
            LOGG("verify: function '%s' in FuncTable has no body in AST\n", ft->data[i].name);
            err++;
        }
    }

    if (err > 0) LOGG("verify: total %d error(s)\n", err);
    return err;
}