#include "tree.h"


/////////////////////////////////////////////////////////// ----- ///////////////////////////////////////////////////////////
void InitTree(struct bin_tree* tree) {
    HARD_ASSERT(tree != NULL, NULL_ERROR);

    tree->root = NULL;
}

void DestroyTree(struct bin_tree* tree) {
    HARD_ASSERT(tree != NULL, NULL_ERROR);

    _DestroySubTree(tree->root);

    tree->root = NULL;
}

void _DestroySubTree(Node* node) {
    if (node == NULL) return;

    _DestroySubTree(node->left);
    _DestroySubTree(node->right);
    _DestroySubTree(node->next);
    AtomFree(&node->atom);
    
    free(node);
}

void DefaultTree(struct bin_tree* tree) {
    HARD_VERIFY(tree != NULL, NULL_ERROR);

    tree->root = (Node*)calloc(1, sizeof(Node));
    HARD_VERIFY(tree->root != NULL, NULL_ERROR);

    tree->root->type = TYPE_VAL;
    tree->root->atom = AtomMakeNum(0);
}

/////////////////////////////////////////////////////////// Node Makers ///////////////////////////////////////////////////////////

Node* _calloc_node() {
    Node* node = (Node*)calloc(1, sizeof(Node));
    HARD_VERIFY(node != NULL, NULL_ERROR);
    return node;
}

Node* MakeValNode(node_elem_t val) {
    Node* node = _calloc_node();
    node->type = TYPE_VAL;
    node->atom = AtomMakeNum(val);
    return node;
}

Node* MakeVarNode(const char* name) {
    Node* node = _calloc_node();
    node->type = TYPE_VAR;
    node->atom = AtomMakeVar(name);
    return node;
}

Node* MakeOpNode(int op, Node* left, Node* right) {
    Node* node = _calloc_node();
    node->type = TYPE_OP;
    node->atom = AtomMakeOp((int)op);

    node->left = left;
    if (left) left->parent = node;
    
    node->right = right;
    if (right) right->parent = node;
    
    return node;
}

Node* MakeIfNode(Node* cond, Node* then_branch) {
    Node* node = _calloc_node();
    node->type = TYPE_IF;
    node->left = cond;         
    if (cond) cond->parent = node;

    node->right = then_branch; 
    if (then_branch) then_branch->parent = node;

    return node;
}

Node* MakeWhileNode(Node* cond, Node* body) {
    Node* node = _calloc_node();
    node->type = TYPE_WHILE;
    node->left = cond;
    if (cond) cond->parent = node;
    node->right = body;
    if (body) body->parent = node;

    return node;
}

Node* MakeDeclNode(const char* name, Node* init) {
    Node* node = _calloc_node();
    node->type = TYPE_DECL;
    node->atom = AtomMakeVar(name);
    node->left = init;
    if (init) init->parent = node;

    return node;
}

Node* MakeBlockNode(Node* first_stmt) {
    Node* node = _calloc_node();
    node->type = TYPE_BLOCK;
    node->left = first_stmt;
    for (Node* s = first_stmt; s != NULL; s = s->next)
        s->parent = node;
    return node;
}

Node* MakeAssignNode(Node* lhs, Node* rhs) {
    Node* node = _calloc_node();
    node->type = TYPE_ASSIGN;
    node->left = lhs;  if (lhs) lhs->parent = node;
    node->right = rhs; if (rhs) rhs->parent = node;
    return node;
}

Node* MakePrintNode(Node* expr) {
    Node* node = _calloc_node();
    node->type = TYPE_PRINT;
    node->left = expr;
    if (expr) expr->parent = node;
    return node;
}

Node* MakeInputNode(const char* name) {
    HARD_ASSERT(name != NULL, NULL_ERROR);

    Node* node = _calloc_node();
    node->type = TYPE_INPUT;
    node->atom = AtomMakeVar(name);
    return node;
}

Node* MakeFuncNode(const char* name, Node* params, Node* body) {
    HARD_ASSERT(name != NULL, NULL_ERROR);
    Node* node = _calloc_node();
    node->type = TYPE_FUNC;
    node->atom = AtomMakeVar(name);
    node->left = params;
    for (Node* par = params; par != NULL; par = par->next)
        par->parent = node;
    
    node->right = body;
    if (body != NULL) body->parent = node;
    return node;
}

Node* MakeCallNode(const char* name, Node* args) {
    HARD_ASSERT(name != NULL, NULL_ERROR);
    Node* node = _calloc_node();
    node->type = TYPE_CALL;
    node->atom = AtomMakeVar(name);
    node->left = args;
    for (Node* arg = args; arg != NULL; arg = arg->next) arg->parent = node;
    return node;
}

Node* MakeReturnNode(Node* expr) {
    Node* node = _calloc_node();
    node->type = TYPE_RETURN;
    node->left = expr;
    if (expr != NULL) expr->parent = node;
    return node;
}

Node* CopySubTree(const Node* node) {
    if (node == NULL) return NULL;

    Node* copied = _calloc_node();
    copied->type = node->type;
    copied->atom = AtomClone(&node->atom);

    copied->left  = CopySubTree(node->left);
    copied->right = CopySubTree(node->right);
    copied->next  = CopySubTree(node->next);
    if (copied->left  != NULL) copied->left->parent  = copied;
    if (copied->right != NULL) copied->right->parent = copied;
    if (copied->next  != NULL) copied->next->parent  = copied->parent;

    return copied;
}


/////////////////////////////////////////////////////////// Print ///////////////////////////////////////////////////////////
void PrintNodeValue(const Node* node, FILE* fileout) {
    switch (node->type) {
    case TYPE_VAL:    fprintf(fileout, "%lld", node->atom.value.num); return;
    case TYPE_VAR:    fprintf(fileout, "%s",  node->atom.value.var_name); return;
    case TYPE_OP:     fprintf(fileout, "%s",  OpCodeName(node->atom.value.op_code)); return;
    case TYPE_IF:     fprintf(fileout, "if"); return;
    case TYPE_WHILE:  fprintf(fileout, "while"); return;
    case TYPE_DECL:   fprintf(fileout, "decl %s", node->atom.value.var_name); return;
    case TYPE_BLOCK:  fprintf(fileout, "block"); return;
    case TYPE_ASSIGN: fprintf(fileout, "="); return;
    case TYPE_PRINT:  fprintf(fileout, "print"); return;
    case TYPE_INPUT:  fprintf(fileout, "input %s", node->atom.value.var_name); return;
    case TYPE_FUNC:   fprintf(fileout, "func %s", node->atom.value.var_name); return;
    case TYPE_CALL:   fprintf(fileout, "call %s", node->atom.value.var_name); return;
    case TYPE_RETURN: fprintf(fileout, "return"); return;
    default:          fprintf(fileout, "?"); return;
    }
}

void PrintTreePreorder(const struct bin_tree* tree, FILE* fileout) {
    HARD_ASSERT(tree != NULL, NULL_ERROR);
    HARD_ASSERT(fileout != NULL, NULL_ERROR);

    _PrintSubTreePreorder(tree->root, fileout);
    fprintf(fileout, "\n");
}

void PrintTreeInorder(const struct bin_tree* tree, FILE* fileout) {
    HARD_ASSERT(tree != NULL, NULL_ERROR);
    HARD_ASSERT(fileout != NULL, NULL_ERROR);

    _PrintSubTreeInorder(tree->root, fileout);
    fprintf(fileout, "\n");
}

void PrintTreePostorder(const struct bin_tree* tree, FILE* fileout) {
    HARD_ASSERT(tree != NULL, NULL_ERROR);
    HARD_ASSERT(fileout != NULL, NULL_ERROR);

    _PrintSubTreePostorder(tree->root, fileout);
    fprintf(fileout, "\n");
}

void _PrintSubTreePreorder(const Node* node, FILE* fileout) {
    HARD_ASSERT(fileout != NULL, NULL_ERROR);

    if (node == NULL) {
        fprintf(fileout, "()");
        return;
    }

    fprintf(fileout, "(");

    PrintNodeValue(node, fileout);
    if (node->left != NULL || node->right != NULL)
        _PrintSubTreePreorder(node->left, fileout);
    
    if (node->right != NULL)
        _PrintSubTreePreorder(node->right, fileout);

    fprintf(fileout, ")");
}

void _PrintSubTreeInorder(const Node* node, FILE* fileout) {
    HARD_ASSERT(fileout != NULL, NULL_ERROR);

    if (node == NULL) {
        fprintf(fileout, "()");
        return;
    }

    fprintf(fileout, "(");

    if (node->left != NULL || node->right != NULL)
        _PrintSubTreeInorder(node->left, fileout);
    
    PrintNodeValue(node, fileout);

    if (node->right != NULL)
        _PrintSubTreeInorder(node->right, fileout);

    fprintf(fileout, ")");
}

void _PrintSubTreePostorder(const Node* node, FILE* fileout) {
    HARD_ASSERT(fileout != NULL, NULL_ERROR);

    if (node == NULL) {
        fprintf(fileout, "()");
        return;
    }

    fprintf(fileout, "(");

    if (node->left != NULL || node->right != NULL)
        _PrintSubTreePostorder(node->left, fileout);
    
    if (node->right != NULL)
        _PrintSubTreePostorder(node->right, fileout);
    
    PrintNodeValue(node, fileout);

    fprintf(fileout, ")");
}

void SaveTree(const struct bin_tree* tree) {
    TreeDump(tree, "save", NO_VIEW);

    FILE* fileout = fopen(SAVE_FILENAME, "w");
    HARD_VERIFY(fileout != NULL, CANT_OPEN_FILE);

    PrintTreeInorder(tree, fileout);

    fclose(fileout);
}

/////////////////////////////////////////////////////////// Dump ///////////////////////////////////////////////////////////
void TreeDump(const struct bin_tree* tree, const char* message, const int view_flag) {
    HARD_ASSERT(message != NULL, NULL_ERROR);

    LOGG("%s", message);
    time_t now_time = 0;
    struct tm* time_info = NULL;

    time(&now_time);
    time_info = localtime(&now_time);
    clock_t tik_now = clock();

    char file_name[BASE_STR_LEN] = "";
    strftime(file_name, BASE_STR_LEN, "dump%d_%m_%Y_%H_%M_%S_", time_info);
    snprintf(file_name + strlen(file_name), BASE_STR_LEN - strlen(file_name), "%lu", tik_now);
    int have_err = TreeGraphicDump(tree, file_name);

    if (view_flag == YES_VIEW) {
        char sys_cmd[4 * BASE_STR_LEN] = "";
        char path[BASE_STR_LEN] = {};
        _getcwd(path, BASE_STR_LEN);
        snprintf(sys_cmd, 4 * BASE_STR_LEN, "start \"\" \"%s\\%s\\%s.png\"", path, DIR_NAME, file_name);
        system(sys_cmd);
    }

    if (have_err == HAVE_ERROR) {
        LOGG("dump failed\n");
        return;
    }
}

int TreeGraphicDump(const struct bin_tree* tree, const char* file_name) {
    HARD_ASSERT(file_name != NULL, NULL_ERROR);

    if (tree == NULL) {
        LOGG("NULL_TREE: TREE is NULL\n");
        return HAVE_ERROR;
    }

    int have_err = 0;

    LOGG("<table border=\"1\">\n");
    LOGG("<tr><td>root</td><td>%p</td></tr>\n", tree->root);
    LOGG("</table>\n");

    if (tree->root == NULL) return have_err;
    
    char file_dot[BASE_STR_LEN] = "";
    snprintf(file_dot, sizeof(file_dot), "%s\\%s.dot", DIR_NAME, file_name);

    FILE* dump_out = fopen(file_dot, "w");
    HARD_VERIFY(dump_out != NULL, CANT_OPEN_FILE);

    fprintf(dump_out, "digraph {\n");
    fprintf(dump_out, "  rankdir = TB;\n  node[shape = \"Mrecord\", style = filled, fontsize = 12];\n");
    fprintf(dump_out, "  graph[nodesep = 1];\n"); //splines = ortho, 
    fprintf(dump_out, "  edge[radius = 5];\n");
    
    _TreeBasePart(tree, dump_out, &have_err);

    fprintf(dump_out, "}\n");

    fclose(dump_out);

    char sys_cmd[BASE_STR_LEN] = "";
    snprintf(sys_cmd, sizeof(sys_cmd), GRAPHVIZ_DOT_PATH " -Tpng %s\\%s.dot -o %s\\%s.png", DIR_NAME, file_name, DIR_NAME, file_name);
    system(sys_cmd);

    LOGG("<img src=\"%s\\%s.png\">\n", DUMP_LOGG_REL_PATH, file_name);
    
    return have_err;
}

void SetDumpNode(FILE* dump_out, const Node* node, const char* color, const char* fillcolor) {
    HARD_ASSERT(dump_out != NULL, NULL_ERROR);
    HARD_ASSERT(node != NULL, NULL_ERROR);
    HARD_ASSERT(color != NULL, NULL_ERROR);
    HARD_ASSERT(fillcolor != NULL, NULL_ERROR);

    switch (node->type) {
        case TYPE_VAL:
            fprintf(dump_out, "  NODE%p[color = \"%s\", fillcolor = \"%s\", label=\"{ " PRNODE_FOR_GR " }\"];\n", 
            node, color, fillcolor, node->atom.value.num);
            break;
        
        case TYPE_VAR:
            fprintf(dump_out, "  NODE%p[color = \"%s\", fillcolor = \"%s\", label=\"{ %s }\"];\n", 
            node, color, fillcolor, node->atom.value.var_name ? node->atom.value.var_name : "?");
            break;
        
        case TYPE_OP:
            fprintf(dump_out, "  NODE%p[shape = \"ellipse\", color = \"%s\", fillcolor = \"%s\", label=\" %s \"];\n", 
            node, color, fillcolor, OpCodeName(node->atom.value.op_code));
            break;
        
        case TYPE_ASSIGN:
            fprintf(dump_out, "  NODE%p[color = \"%s\", fillcolor = \"%s\", label=\"{ = }\"];\n", 
            node, color, fillcolor);
            break;
        
        case TYPE_IF:
            fprintf(dump_out, "  NODE%p[color = \"%s\", fillcolor = \"%s\", label=\"{ if }\"];\n", 
            node, color, fillcolor);
            break;
        
        case TYPE_WHILE:
            fprintf(dump_out, "  NODE%p[color = \"%s\", fillcolor = \"%s\", label=\"{ while }\"];\n", 
            node, color, fillcolor);
            break;

        case TYPE_DECL:
            fprintf(dump_out, "  NODE%p[color = \"%s\", fillcolor = \"%s\", label=\"{ decl %s }\"];\n", 
            node, color, fillcolor, node->atom.value.var_name);
            break;
        
        case TYPE_BLOCK:
            fprintf(dump_out, "  NODE%p[color = \"%s\", fillcolor = \"%s\", label=\"{ block }\"];\n", 
            node, color, fillcolor);
            break;
        
        case TYPE_PRINT:
            fprintf(dump_out, "  NODE%p[color = \"%s\", fillcolor = \"%s\", label=\"{ print }\"];\n",
            node, color, fillcolor);
            break;
        
        case TYPE_INPUT:
            fprintf(dump_out, "  NODE%p[color=\"%s\", fillcolor=\"%s\", label=\"input %s\"];\n",
            node, color, fillcolor, node->atom.value.var_name ? node->atom.value.var_name : "?");
            break;

        case TYPE_FUNC:
            fprintf(dump_out, "  NODE%p[color=\"%s\", fillcolor=\"%s\", label=\"func %s\"];\n",
            node, color, fillcolor, node->atom.value.var_name);
            break;

        case TYPE_CALL:
            fprintf(dump_out, "  NODE%p[color=\"%s\", fillcolor=\"%s\", label=\"call %s\"];\n",
            node, color, fillcolor, node->atom.value.var_name);
            break;

        case TYPE_RETURN:
            fprintf(dump_out, "  NODE%p[color=\"%s\", fillcolor=\"%s\", label=\"return\"];\n",
            node, color, fillcolor);
            break;

        default:
            fprintf(dump_out, "  NODE%p[color = \"#ff0000\", fillcolor = \"#ffcccc\", label=\"{ type = %d }\"];\n", 
            node, (int)node->type);
            break;
    }
}

void _TreeBasePart(const struct bin_tree* tree, FILE* dump_out, int* have_err) {
    HARD_ASSERT(tree != NULL, NULL_ERROR);
    HARD_ASSERT(dump_out != NULL, NULL_ERROR);
    HARD_ASSERT(have_err != NULL, NULL_ERROR);

    _DumpSubTree(tree->root, dump_out);

    fprintf(dump_out, "  ROOT[color = \"#c08000\", fillcolor = \"#FFC000\", label=\"ROOT\"];\n");
    fprintf(dump_out, "  edge[color = \"#c08000\", weight = 5, dir = forward];\n");
    fprintf(dump_out, "  ROOT->NODE%p;\n", tree->root);
}

void _NodeColors(const Node* node, const char** color, const char** fill) {
    switch (node->type) {
        case TYPE_VAL:    *color = "#1B5E20"; *fill = "#C8E6C9"; break; 
        case TYPE_VAR:    *color = "#4A148C"; *fill = "#E1BEE7"; break;
        case TYPE_OP:     *color = "#0D47A1"; *fill = "#BBDEFB"; break; 
        case TYPE_ASSIGN: *color = "#E65100"; *fill = "#FFE0B2"; break; 
        case TYPE_IF:     *color = "#B71C1C"; *fill = "#FFCDD2"; break;
        case TYPE_WHILE:  *color = "#880E4F"; *fill = "#F8BBD0"; break;
        case TYPE_DECL:   *color = "#006064"; *fill = "#B2EBF2"; break;
        case TYPE_BLOCK:  *color = "#37474F"; *fill = "#CFD8DC"; break;
        case TYPE_PRINT:  *color = "#4A148C"; *fill = "#E1BEE7"; break;
        case TYPE_INPUT:  *color = "#1A237E"; *fill = "#C5CAE9"; break;
        case TYPE_FUNC:   *color = "#4E342E"; *fill = "#D7CCC8"; break;
        case TYPE_CALL:   *color = "#33691E"; *fill = "#DCEDC8"; break;
        case TYPE_RETURN: *color = "#B71C1C"; *fill = "#FFCDD2"; break;
        default:          *color = "#800000"; *fill = "#FFC0C0"; break;
    }
}

void _DumpSubTree(const Node* node, FILE* dump_out) {
    HARD_ASSERT(dump_out != NULL, NULL_ERROR);
    if (node == NULL) return;

    const char* color = NULL;
    const char* fill  = NULL;
    _NodeColors(node, &color, &fill);
    SetDumpNode(dump_out, node, color, fill);
    if (node->left != NULL) {
        fprintf(dump_out, "NODE%p->NODE%p[color = \"#0000b0\", weight = 5, dir = forward, fontcolor = \"#0000b0\"];\n", node, node->left);
        _DumpSubTree(node->left, dump_out);
    }

    if (node->right != NULL) {
        fprintf(dump_out, "NODE%p->NODE%p[color = \"#ff8000\", weight = 5, dir = forward, fontcolor = \"#ff8000\"];\n", node, node->right);
        _DumpSubTree(node->right, dump_out);
    }

    if (node->next != NULL) {
        fprintf(dump_out,"NODE%p->NODE%p[style=dashed, color=\"#808080\", weight=5, dir=forward];\n", node, node->next);
        _DumpSubTree(node->next, dump_out);
    }
}

/////////////////////////////////////////////////////////// ----- ///////////////////////////////////////////////////////////
int IsVarName(char ch) {
    return ('a' <= ch && ch <= 'z') || ('A' <= ch && ch <= 'Z');
}

int IsVal(Node* node) {
    return node != NULL && node->type == TYPE_VAL;
}

int GetCntOpOperands(int op_code) {
    switch (op_code) {
        case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV:
        case OP_LT: case OP_GT: case OP_LE: case OP_GE:
        case OP_EQ: case OP_NE: case OP_AND: case OP_OR:
        case OP_ASSIGN:
            return 2;
        case OP_SQRT:
            return 1;
        default:
            return -1;
    }
}

/////////////////////////////////////////////////////////// ----- ///////////////////////////////////////////////////////////
const char DIR_NAME[]           = "build/dump";
const char DUMP_LOGG_REL_PATH[] = "../dump";
//const char DIR_NAME[] = {'d', 'u', 'm', 'p', __TIME__[0], __TIME__[1], __TIME__[3], __TIME__[4], __TIME__[6], __TIME__[7], '\0'};