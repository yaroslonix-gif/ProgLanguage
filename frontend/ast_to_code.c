#include "base.h"
#include "code_from_ast.h"
#include "save_tree.h"
#include "symtab.h"
#include "functab.h"
#include <stdio.h>

int main(int argc, char** argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s savefile.txt\n", argv[0]);
        return 1;
    }

    struct bin_tree tree = {};
    InitTree(&tree);

    VarTable vt = {};
    VarTableInit(&vt);

    FuncTable ft = {};
    FuncTableInit(&ft);

    if (LoadTreeFromFile(&tree, &vt, &ft, argv[1]) != 0) {
        fprintf(stderr, "failed to load '%s'\n", argv[1]);
        FuncTableFree(&ft);
        VarTableFree(&vt);
        DestroyTree(&tree);
        return 1;
    }

    FILE* out_rebuilt = fopen(argv[2], "w");
    if (out_rebuilt == NULL) {
        fprintf(stderr, "failed to open '%s' for writing\n", argv[1]);
        FuncTableFree(&ft);
        VarTableFree(&vt);
        DestroyTree(&tree);
        return 1;
    }
    
    PrintProgramAsCode(out_rebuilt, tree.root);

    fclose(out_rebuilt);
    FuncTableFree(&ft);
    VarTableFree(&vt);
    DestroyTree(&tree);
    return 0;
}