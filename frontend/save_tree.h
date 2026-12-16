#pragma once

#include "base.h"
#include "tree.h"
#include "symtab.h"
#include "functab.h"

#define AST_FILE_SIGNATURE    "ASTSAVE"
#define AST_FORMAT_VERSION    1
#define AST_DEFAULT_SAVE_PATH "build/"
#define MAX_FILE_NAME_LEN     1024

int SaveTreeToFile(const struct bin_tree* tree, const VarTable* vt, const FuncTable* ft, const char* filename);

int LoadTreeFromFile(struct bin_tree* tree, VarTable* vt, FuncTable* ft, const char* filename);

const char* GetDownloadFileName(const char* file_name);
const char* GetSaveFileName(const char* file_name);