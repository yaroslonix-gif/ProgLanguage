#include "save_tree.h"

/////////////////////////////////////////////////////////// SAVE ///////////////////////////////////////////////////////////
static void SaveVars(FILE* out, const VarTable* vt) {
    fprintf(out, "VARS %zu\n", vt->count);

    for (size_t i = 0; i < vt->count; i++) {
        const VarSymbol* symbol = &vt->data[i];
        fprintf(out, "%s %d %d %d %zu %zu\n",
                symbol->name ? symbol->name : "_",
                symbol->slot, symbol->func_id, symbol->use_count,
                symbol->decl_line, symbol->decl_col);
    }

    fprintf(out, "\n");
}

static void SaveFuncs(FILE* out, const FuncTable* ft) {
    fprintf(out, "FUNCS %zu\n", ft->count);

    for (size_t i = 0; i < ft->count; i++) {
        const FuncEntry* fe = &ft->data[i];
        fprintf(out, "%s %d %zu %zu\n",
                fe->name ? fe->name : "_",
                fe->arg_count, fe->decl_line, fe->decl_col);
    }

    fprintf(out, "\n");
}

static void SaveAtomValue(FILE* out, const Atom* atom) {
    switch (atom->kind) {
        case ATOM_NUM:   fprintf(out, "%lld", atom->value.num); break;
        case ATOM_VAR:   fprintf(out, "%s", atom->value.var_name ? atom->value.var_name : "_"); break;
        case ATOM_OP:    fprintf(out, "%d", atom->value.op_code); break;
        case ATOM_KW:    fprintf(out, "%d", atom->value.kw); break;
        case ATOM_PUNCT: fprintf(out, "%d", (int)atom->value.punct); break;
        default:         fprintf(out, "0"); break;
    }
}

static void SaveNodeRecursive(FILE* out, const Node* node) {
    if (node == NULL) {
        fprintf(out, "#");
        return;
    }

    fprintf(out, "(%d %d ", (int)node->type, (int)node->atom.kind);
    SaveAtomValue(out, &node->atom);

    fprintf(out, " ");
    SaveNodeRecursive(out, node->left);

    fprintf(out, " ");
    SaveNodeRecursive(out, node->right);

    fprintf(out, " ");
    SaveNodeRecursive(out, node->next);

    fprintf(out, ")");
}

int SaveTreeToFile(const struct bin_tree* tree, const VarTable* vt, const FuncTable* ft, const char* filename) {
    HARD_ASSERT(tree != NULL, NULL_ERROR);
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    HARD_ASSERT(filename != NULL, NULL_ERROR);

    FILE* out = fopen(filename, "w");
    if (out == NULL) {
        LOGG("cannot open '%s' for writing\n", filename);
        return 1;
    }

    fprintf(out, "%s %d\n\n", AST_FILE_SIGNATURE, AST_FORMAT_VERSION);
    SaveVars(out, vt);
    SaveFuncs(out, ft);
    SaveNodeRecursive(out, tree->root);
    fprintf(out, "\n");

    fclose(out);
    return 0;
}


/////////////////////////////////////////////////////////// DOWNLOAD ///////////////////////////////////////////////////////////

static Node* MakeAtomNode(int node_type, int atom_kind, const char* value) {
    Node* node = _calloc_node();
    node->type = (enum Node_type)node_type;

    switch (atom_kind) {
        case ATOM_NUM: {
            errno = 0;
            long long num_value = strtoll(value, NULL, 10);
            if (errno == ERANGE) LOGG("savefile: number '%s' out of range for long long\n", value);
            node->atom = AtomMakeNum(num_value);
            break;
        }
        case ATOM_VAR:   node->atom = AtomMakeVar(value);               break;
        case ATOM_OP:    node->atom = AtomMakeOp(atoi(value));          break;
        case ATOM_KW:    node->atom = AtomMakeKw(atoi(value));          break;
        case ATOM_PUNCT: node->atom = AtomMakePunct((char)atoi(value)); break;
        default:         node->atom.kind = (AtomKind)atom_kind;         break;
    }
    return node;
}

static int LoadFuncs(FILE* in, FuncTable* ft) {
    size_t count = 0;
    if (fscanf(in, " FUNCS %zu", &count) != 1) return 1;

    for (size_t i = 0; i < count; i++) {
        char name_buf[256] = {};
        int argc = 0;
        size_t line = 0, col = 0;
        if (fscanf(in, " %255s %d %zu %zu", name_buf, &argc, &line, &col) != 4) return 1;
        int f_id = FuncTableAdd(ft, name_buf, line, col);
        if (f_id < 0) return 1;
        FuncTableSetArgCount(ft, f_id, argc);
    }
    return 0;
}

static int LoadVars(FILE* in, VarTable* vt) {
    size_t count = 0;
    if (fscanf(in, " VARS %zu", &count) != 1) return 1;

    for (size_t i = 0; i < count; i++) {
        char name_buf[256] = {};
        int slot = 0, func_id = 0, use_count = 0;
        size_t decl_line = 0, decl_col = 0;

        if (fscanf(in, " %255s %d %d %d %zu %zu", name_buf, &slot, &func_id, &use_count, &decl_line, &decl_col) != 6)
            return 1;

        if (vt->count == vt->cap) {
            size_t new_cap = vt->cap ? vt->cap * 2 : 16;
            VarSymbol* new_symbols = (VarSymbol*)realloc(vt->data, new_cap * sizeof(new_symbols[0]));
            HARD_VERIFY(new_symbols != NULL, NULL_MEMORY_ERR);
            vt->data = new_symbols;
            vt->cap = new_cap;
        }

        VarSymbol* symbol = &vt->data[vt->count];
        symbol->name = strdup(name_buf);
        HARD_VERIFY(symbol->name != NULL, NULL_MEMORY_ERR);
        symbol->slot      = slot;
        symbol->func_id   = func_id;
        symbol->use_count = use_count;
        symbol->decl_line = decl_line;
        symbol->decl_col  = decl_col;

        vt->count++;
        if (slot >= vt->func_slot_counter[func_id])
            vt->func_slot_counter[func_id] = slot + 1;
    }
    return 0;
}

static void SkipSpaces(FILE* in) {
    int ch;
    while ((ch = fgetc(in)) != EOF && isspace((unsigned char)ch));
    if (ch != EOF) ungetc(ch, in);
}

static Node* LoadNodeRecursive(FILE* in, int* error_flag) {
    if (*error_flag) return NULL;

    SkipSpaces(in);
    int ch = fgetc(in);

    if (ch == '#') return NULL;
    if (ch != '(') { *error_flag = 1; return NULL; }

    int node_type = 0, atom_kind = 1;
    char value_buf[256] = {};
    if (fscanf(in, "%d %d %255s", &node_type, &atom_kind, value_buf) != 3) {
        *error_flag = 1;
        return NULL;
    }

    Node* node = MakeAtomNode(node_type, atom_kind, value_buf);

    node->left  = LoadNodeRecursive(in, error_flag);
    node->right = LoadNodeRecursive(in, error_flag);
    node->next  = LoadNodeRecursive(in, error_flag);

    SkipSpaces(in);
    ch = fgetc(in);
    if (ch != ')') *error_flag = 1;

    return node;
}

static void SetParents(Node* node, Node* parent) {
    if (node == NULL) return;

    node->parent = parent;
    SetParents(node->left,  node);
    SetParents(node->right, node);
    SetParents(node->next,  parent);
}

int LoadTreeFromFile(struct bin_tree* tree, VarTable* vt, FuncTable* ft, const char* filename) {
    HARD_ASSERT(tree != NULL, NULL_ERROR);
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    HARD_ASSERT(filename != NULL, NULL_ERROR);

    FILE* in = fopen(filename, "r");
    if (in == NULL) {
        LOGG("cannot open '%s' for reading\n", filename);
        return 1;
    }

    char signature_buf[32] = {};
    int version = 0;
    if (fscanf(in, "%31s %d", signature_buf, &version) != 2 ||
        strcmp(signature_buf, AST_FILE_SIGNATURE) != 0 || version != AST_FORMAT_VERSION) {
        LOGG("bad header in '%s' (need version %d)\n", filename, AST_FORMAT_VERSION);
        fclose(in);
        return 1;
    }

    if (LoadVars(in, vt) != 0) {
        LOGG("error loading VARS\n");
        fclose(in);
        return 1;
    }

    if (LoadFuncs(in, ft) != 0) {
        LOGG("error loading FUNCS\n");
        fclose(in);
        return 1;
    }

    int error_flag = 0;
    Node* root = LoadNodeRecursive(in, &error_flag);
    fclose(in);

    if (error_flag) {
        LOGG("error loading TREE\n");
        _DestroySubTree(root);
        VarTableFree(vt);
        VarTableInit(vt);
        return 1;
    }

    tree->root = root;
    if (tree->root != NULL) SetParents(tree->root, NULL);

    return 0;
}

const char* GetDownloadFileName(const char* file_name) {
    char* download_file = (char*)calloc(MAX_FILE_NAME_LEN, sizeof(char));
    snprintf(download_file, MAX_FILE_NAME_LEN, "%s.txt", file_name);
    return download_file;
}

const char* GetSaveFileName(const char* file_name) {
    char* save_file = (char*)calloc(MAX_FILE_NAME_LEN, sizeof(char));
    snprintf(save_file, MAX_FILE_NAME_LEN, "%ssavefile_%s.txt", AST_DEFAULT_SAVE_PATH, file_name);
    return save_file;
}