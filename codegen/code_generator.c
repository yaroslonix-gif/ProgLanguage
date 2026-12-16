#include "code_generator.h"
#include "save_tree.h"

const char* GetFileName(const int argc, const char* argv[]);
const char* GetSaveAsmFile(const char* file_name);

int main(const int argc, const char* argv[]) {
    START_LOGG;
    PrepareLog();
    
    if (CreateDir("build/code") == -1) {
        LOGG("cannot create 'build/code'\n");
        STOP_LOGG;
        return 1;
    }

    const char* file_name = GetFileName(argc, argv);
    if (file_name == NULL) {
        LOGG("wrong arguments\n");
        STOP_LOGG;
        return 1;
    }

    const char* save_filename = GetSaveFileName(file_name);
    const char* save_asm_file = GetSaveAsmFile(file_name);

    struct bin_tree tree = {};
    InitTree(&tree);

    VarTable vt = {};
    VarTableInit(&vt);
    FuncTable ft = {};
    FuncTableInit(&ft);

    if (LoadTreeFromFile(&tree, &vt, &ft, save_filename) != 0) {
        LOGG("cannot load '%s'\n", save_filename);
        VarTableFree(&vt);
        DestroyTree(&tree);
        STOP_LOGG;
        return 1;
    }

    if (GenerateAssemblyToFile(tree.root, &vt, &ft, save_asm_file) == 0)
        LOGG("generated %s\n", save_asm_file);
    else
        LOGG("codegen FAILED\n");

    FuncTableFree(&ft);
    VarTableFree(&vt);
    DestroyTree(&tree);

    printf("ok\n");
    STOP_LOGG;
    return 0;
}

const char* GetFileName(const int argc, const char* argv[]) {
    HARD_ASSERT(argv != NULL, NULL_ERROR);
    if (argc != 2) return NULL;
    return argv[1];
}

const char* GetSaveAsmFile(const char* file_name) {
    char* save_asm_file = (char*)calloc(MAX_FILE_NAME_LEN, sizeof(char));
    snprintf(save_asm_file, MAX_FILE_NAME_LEN, "build/code/%s.asm", file_name);
    return save_asm_file;
}