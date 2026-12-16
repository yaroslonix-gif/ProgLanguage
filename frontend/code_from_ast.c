#include "code_from_ast.h"

static int OpPrec(int op) {
    switch (op) {
        case OP_OR: return 1;
        case OP_AND: return 2;
        case OP_EQ: case OP_NE: return 3;
        case OP_LT: case OP_GT: case OP_LE: case OP_GE: return 4;
        case OP_ADD: case OP_SUB: return 5;
        case OP_MUL: case OP_DIV: return 6;
        case OP_SQRT: return 7;
        default: return 100;
    }
}

static void PrintIndent(FILE* out, int depth) {
    for (int i = 0; i < depth; i++) fprintf(out, "    ");
}

static void PrintExprPrec(FILE* out, const Node* node, int min_prec);
static void PrintExpr(FILE* out, const Node* node);
static void PrintStmt(FILE* out, const Node* node, int depth);
static void PrintBlock(FILE* out, const Node* block, int depth);

static void PrintCallArgs(FILE* out, const Node* args) {
    for (const Node* arg = args; arg != NULL; arg = arg->next) {
        PrintExpr(out, arg);
        if (arg->next != NULL) fprintf(out, ", ");
    }
}

static void PrintExpr(FILE* out, const Node* node) {
    if (node == NULL) { fprintf(out, "0"); return; }
    PrintExprPrec(out, node, 0);
}

static void PrintExprOp(FILE* out, const Node* node, int min_prec) {
    int op = node->atom.value.op_code;

    if (op == OP_SQRT) {
        fprintf(out, "sqrt(");
        PrintExpr(out, node->left);
        fprintf(out, ")");
        return;
    }

    // Унарный минус
    if (op == OP_SUB && node->left != NULL && node->left->type == TYPE_VAL && node->left->atom.value.num == 0) {
        int need_paren = (7 < min_prec);
        if (need_paren) fprintf(out, "(");
        fprintf(out, "-");
        PrintExprPrec(out, node->right, 7);
        if (need_paren) fprintf(out, ")");
        return;
    }

    int prec = OpPrec(op);
    int need_paren = (prec < min_prec);
    if (need_paren) fprintf(out, "(");

    PrintExprPrec(out, node->left, prec);
    fprintf(out, " %s ", OpCodeName(op));

    int rprec = prec + ((op == OP_DIV || op == OP_SUB) ? 1 : 0);
    PrintExprPrec(out, node->right, rprec);

    if (need_paren) fprintf(out, ")");
}

static void PrintExprPrec(FILE* out, const Node* node, int min_prec) {
    if (node == NULL) { fprintf(out, "0"); return; }

    switch (node->type) {
        case TYPE_VAL:
            fprintf(out, "%lld", node->atom.value.num);
            break;

        case TYPE_VAR:
            fprintf(out, "%s", node->atom.value.var_name);
            break;

        case TYPE_CALL:
            fprintf(out, "%s(", node->atom.value.var_name);
            PrintCallArgs(out, node->left);
            fprintf(out, ")");
            break;
        
        case TYPE_OP:
            PrintExprOp(out, node, min_prec);
            break;

        default:
            fprintf(out, "/*expr:%d*/0", (int)node->type);
            break;
    }
}

static void PrintDeclStmt(FILE* out, const Node* node);
static void PrintIfStmt(FILE* out, const Node* node, int depth);
static void PrintWhileStmt(FILE* out, const Node* node, int depth);

static void PrintStmt(FILE* out, const Node* node, int depth) {
    if (node == NULL) { fprintf(out, ";\n"); return; }

    switch (node->type) {
        case TYPE_ASSIGN:
            PrintExpr(out, node->left);
            fprintf(out, " = ");
            PrintExpr(out, node->right);
            fprintf(out, ";\n");
            break;

        case TYPE_PRINT:
            fprintf(out, "print ");
            PrintExpr(out, node->left);
            fprintf(out, ";\n");
            break;

        case TYPE_RETURN:
            fprintf(out, "return");
            if (node->left != NULL) {
                fprintf(out, " ");
                PrintExpr(out, node->left);
            }
            fprintf(out, ";\n");
            break;

        case TYPE_CALL:
            fprintf(out, "call %s(", node->atom.value.var_name);
            PrintCallArgs(out, node->left);
            fprintf(out, ");\n");
            break;

        case TYPE_DECL:  PrintDeclStmt(out, node); break;
        case TYPE_INPUT: fprintf(out, "input %s;\n", node->atom.value.var_name); break;
        case TYPE_BLOCK: PrintBlock(out, node, depth); break;
        case TYPE_IF:    PrintIfStmt(out, node, depth); break;
        case TYPE_WHILE: PrintWhileStmt(out, node, depth); break;
        case TYPE_VAL: case TYPE_VAR: case TYPE_OP: PrintExpr(out, node); fprintf(out, ";\n"); break;

        default: fprintf(out, "/* unknown node %d */;\n", (int)node->type); break;
    }
}

static void PrintDeclStmt(FILE* out, const Node* node) {
    fprintf(out, "int %s", node->atom.value.var_name);
    if (node->left != NULL) {
        fprintf(out, " = ");
        PrintExpr(out, node->left);
    }

    const Node* next = node->next;
    while (next != NULL && next->type == TYPE_DECL) {
        fprintf(out, ", %s", next->atom.value.var_name);
        if (next->left != NULL) {
            fprintf(out, " = ");
            PrintExpr(out, next->left);
        }
        next = next->next;
    }
    fprintf(out, ";\n");
}

static void PrintIfStmt(FILE* out, const Node* node, int depth) {
    fprintf(out, "if (");
    PrintExpr(out, node->left);
    fprintf(out, ") ");

    const Node* then_b = node->right;
    const Node* else_b = NULL;

    if (then_b != NULL && then_b->next != NULL) {
        if (then_b->type == TYPE_DECL && then_b->next->type == TYPE_DECL) {
            // DECL-цепочка (int a, b;) — не else
        } else {
            else_b = then_b->next;
        }
    }

    if (then_b == NULL) {
        fprintf(out, ";\n");
    } else if (then_b->type == TYPE_BLOCK) {
        PrintBlock(out, then_b, depth);
    } else {
        PrintStmt(out, then_b, depth);
    }

    if (else_b != NULL) {
        PrintIndent(out, depth);
        fprintf(out, "else ");
        if (else_b->type == TYPE_BLOCK) {
            PrintBlock(out, else_b, depth);
        } else {
            PrintStmt(out, else_b, depth);
        }
    }
}

static void PrintWhileStmt(FILE* out, const Node* node, int depth) {
    fprintf(out, "while (");
    PrintExpr(out, node->left);
    fprintf(out, ") ");
    const Node* body = node->right;
    if (body == NULL) {
        fprintf(out, ";\n");
    } else if (body->type == TYPE_BLOCK) {
        PrintBlock(out, body, depth);
    } else {
        PrintStmt(out, body, depth);
    }
}

static void PrintBlock(FILE* out, const Node* block, int depth) {
    if (block == NULL) {
        fprintf(out, "{ }\n");
        return;
    }

    fprintf(out, "{\n");

    const Node* stmt = block->left;
    while (stmt != NULL) {
        PrintIndent(out, depth + 1);
        PrintStmt(out, stmt, depth + 1);

        const Node* next = stmt->next;
        if (stmt->type == TYPE_DECL) {
            while (next != NULL && next->type == TYPE_DECL)
                next = next->next;
        }
        stmt = next;
    }

    PrintIndent(out, depth);
    fprintf(out, "}\n");
}


static void PrintFuncDecl(FILE* out, const Node* func) {
    if (func == NULL || func->type != TYPE_FUNC) return;

    fprintf(out, "func %s(", func->atom.value.var_name);
    const Node* par = func->left;
    while (par != NULL) {
        fprintf(out, "%s", par->atom.value.var_name);
        par = par->next;
        if (par != NULL) fprintf(out, ", ");
    }
    fprintf(out, ") ");

    PrintBlock(out, func->right, 0);
}


void PrintProgramAsCode(FILE* out, const Node* root) {
    HARD_ASSERT(out != NULL, NULL_ERROR);

    if (root == NULL) {
        fprintf(out, "// empty program\n");
        return;
    }

    for (const Node* func = root; func != NULL; func = func->next) {
        if (func->type != TYPE_FUNC) continue;
        PrintFuncDecl(out, func);
        fprintf(out, "\n");
    }
}