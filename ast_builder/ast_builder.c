#include "ast_builder.h"
#include "save_tree.h"

const char* GetFileName(const int argc, const char* argv[]);

int main(const int argc, const char* argv[]) {
    START_LOGG;
    PrepareLog();
    
    if (CreateDir(DIR_NAME) == -1) {
        LOGG("cannot create '%s'\n", DIR_NAME);
        STOP_LOGG;
        return 1;
    }

    const char* file_name = GetFileName(argc, argv);
    if (file_name == NULL) {
        LOGG("wrong arguments\n");
        STOP_LOGG;
        return 1;
    }

    const char* download_filename = GetDownloadFileName(file_name);
    const char* save_filename = GetSaveFileName(file_name);

    struct bin_tree tree = {};
    InitTree(&tree);
    VarTable vt = {};
    VarTableInit(&vt);
    FuncTable ft = {};
    FuncTableInit(&ft);

    DownloadTreeG(&tree, download_filename, &vt, &ft);
    TreeDump(&tree, "", NO_VIEW);
    //VarTablePrint(&vt, stdout);

    if (SaveTreeToFile(&tree, &vt, &ft, save_filename) != 0)
        LOGG("FAILED to save '%s'\n", save_filename);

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