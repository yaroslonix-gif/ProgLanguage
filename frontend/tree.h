#pragma once

#include "base.h"
#include "atom.h"

typedef long long node_elem_t;
#define PRNODE        "%lld"
#define PRNODE_FOR_GR "%lld"
#define SCNODE        "%lld"

#define HAVE_ERROR 1
#define NO_VIEW 0
#define YES_VIEW 1
#define BASE_STR_LEN 400

#define SAVE_FILENAME "treesave.txt"
#define GRAPHVIZ_DOT_PATH "\"C:\\Program Files\\Graphviz\\bin\\dot.exe\""

/////////////////////////////////////////////////////////// ENUM ///////////////////////////////////////////////////////////

enum Node_type {
    TYPE_UNKNOWN = 0,

    TYPE_VAL,       // atom: ATOM_NUM
    TYPE_VAR,       // atom: ATOM_VAR

    TYPE_OP,        // atom: ATOM_OP  (ADD/SUB/MUL/DIV/LT/GT/LE/GE/EQ/NE/AND/OR)
    TYPE_ASSIGN,    // left = lhs (TYPE_VAR), right = rhs

    TYPE_IF,        // left = cond, right = then; then->next = else (или NULL)
    TYPE_WHILE,     // left = cond, right = body
    TYPE_DECL,      // atom: ATOM_VAR (имя), left = init (или NULL)
    TYPE_BLOCK,     // left = первый stmt; цепочка через ->next
    TYPE_PRINT,     // left = выражение для печати
    TYPE_INPUT,     // atom = ATOM_VAR (имя), дети не используются
    TYPE_FUNC,      // atom = ATOM_VAR (имя); left = params (TYPE_DECL chain); right = body (TYPE_BLOCK)
    TYPE_CALL,      // atom = ATOM_VAR (имя); left = args (expr chain via next)
    TYPE_RETURN,    // left = expr | NULL
};

//================================= Узел =================================//
typedef struct Node {
    enum Node_type type;
    Atom atom;
    struct Node* left;
    struct Node* right;
    struct Node* next;
    struct Node* parent;
} Node;

struct bin_tree {
    Node* root;
};

struct parameter {
    char* name;
    node_elem_t val;
};

/////////////////////////////////////////////////////////// CONST ///////////////////////////////////////////////////////////
extern const char DIR_NAME[];
extern const char DUMP_LOGG_REL_PATH[];

/////////////////////////////////////////////////////////// ПРОТОТИПЫ ФУНКЦИЙ ///////////////////////////////////////////////////////////
void InitTree(struct bin_tree* tree);
void DefaultTree(struct bin_tree* tree);
void DestroyTree(struct bin_tree* tree);
void _DestroySubTree(Node* node);


Node* _calloc_node();
Node* MakeValNode(node_elem_t val);
Node* MakeVarNode(const char* name);
Node* MakeOpNode(int op, Node* left, Node* right);
Node* MakeAssignNode(Node* lhs, Node* rhs);
Node* MakeIfNode(Node* cond, Node* then_branch);
Node* MakeWhileNode(Node* cond, Node* body);
Node* MakeDeclNode(const char* name, Node* init);
Node* MakeBlockNode(Node* first_stmt);
Node* MakePrintNode(Node* expr);
Node* MakeInputNode(const char* name);
Node* MakeFuncNode(const char* name, Node* params, Node* body);
Node* MakeCallNode(const char* name, Node* args);
Node* MakeReturnNode(Node* expr);

Node* CopySubTree(const Node* node);

//================================= PRINT =================================//
void PrintTreePreorder(const struct bin_tree* tree, FILE* fileout);
void PrintTreeInorder(const struct bin_tree* tree, FILE* fileout);
void PrintTreePostorder(const struct bin_tree* tree, FILE* fileout);

void _PrintSubTreePreorder(const Node* node, FILE* fileout);
void _PrintSubTreeInorder(const Node* node, FILE* fileout);
void _PrintSubTreePostorder(const Node* node, FILE* fileout);

void PrintNodeValue(const Node* node, FILE* fileout);
void SaveTree(const struct bin_tree* tree);


//================================= Dump =================================//
void TreeDump(const struct bin_tree* tree, const char* message, const int view_flag);
int  TreeGraphicDump(const struct bin_tree* tree, const char* file_name);
void SetDumpNode(FILE* dump_out, const Node* node, const char* color, const char* fillcolor);
void _TreeBasePart(const struct bin_tree* tree, FILE* dump_out, int* have_err);
void _NodeColors(const Node* node, const char** color, const char** fill);
void _DumpSubTree(const Node* node, FILE* dump_out);


int IsVarName(char ch);
int IsVal(Node* node);
int GetCntOpOperands(int op);