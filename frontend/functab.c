#include "functab.h"

void FuncTableInit(FuncTable* ft) {
    HARD_ASSERT(ft != NULL, NULL_ERROR);
    ft->data = NULL;
    ft->count = 0;
    ft->cap = 0;
}

void FuncTableFree(FuncTable* ft) {
    HARD_ASSERT(ft != NULL, NULL_ERROR);
    for (size_t i = 0; i < ft->count; i++) free(ft->data[i].name);
    free(ft->data);
    ft->data = NULL;
    ft->count = 0;
    ft->cap = 0;
}

int FuncTableGetId(const FuncTable* ft, const char* name) {
    HARD_ASSERT(ft != NULL, NULL_ERROR);
    HARD_ASSERT(name != NULL, NULL_ERROR);
    for (size_t i = 0; i < ft->count; i++)
        if (strcmp(ft->data[i].name, name) == 0) return (int) i;
    
    return -1;
}

int FuncTableAdd(FuncTable* ft, const char* name, size_t line, size_t col) {
    HARD_ASSERT(ft != NULL, NULL_ERROR);
    HARD_ASSERT(name != NULL, NULL_ERROR);

    int existing = FuncTableGetId(ft, name);
    if (existing != -1) {
        LOGG("warning at %zu:%zu: redeclaration of function '%s' (previous at %zu:%zu)\n",
             line, col, name, ft->data[existing].decl_line, ft->data[existing].decl_col);
        return existing;
    }

    if (ft->count >= MAX_FUNCS) {
        LOGG("error: too many functions (max %d)\n", MAX_FUNCS);
        return -1;
    }

    if (ft->count == ft->cap) {
        size_t new_cap = (ft->cap != 0) ? ft->cap * 2 : 8;
        FuncEntry* nd = (FuncEntry*)realloc(ft->data, new_cap * sizeof(FuncEntry));
        HARD_VERIFY(nd != NULL, NULL_ERROR);
        ft->cap = new_cap;
        ft->data = nd;
    }

    FuncEntry* fe = &ft->data[ft->count];
    fe->name = strdup(name);
    HARD_VERIFY(fe->name != NULL, NULL_MEMORY_ERR);
    fe->arg_count = -1;
    fe->decl_line = line;
    fe->decl_col = col;

    return (int)ft->count++;
}

void FuncTableSetArgCount(FuncTable* ft, int func_id, int argc) {
    HARD_ASSERT(ft != NULL, NULL_ERROR);
    HARD_ASSERT(func_id >= 0 && (size_t)func_id < ft->count, HARD_ASSERT);
    ft->data[func_id].arg_count = argc;
}

const FuncEntry* FuncTableGet(const FuncTable* ft, int func_id) {
    HARD_ASSERT(ft != NULL, NULL_ERROR);
    if (func_id < 0 || (size_t)func_id >= ft->count) return NULL;
    return &ft->data[func_id];
}

void FuncTablePrint(const FuncTable* ft, FILE* out) {
    HARD_ASSERT(ft != NULL, NULL_ERROR);
    HARD_ASSERT(out != NULL, NULL_ERROR);

    fprintf(out, "%-10s %-24s %-10s %-12s\n", "func_id", "name", "argc", "declared");
    fprintf(out, "%-10s %-24s %-10s %-12s\n", "-------", "----", "----", "--------");
    for (size_t i = 0; i < ft->count; i++) {
        const FuncEntry* fe = &ft->data[i];
        char loc[32] = {};
        snprintf(loc, sizeof(loc), "%zu:%zu", fe->decl_line, fe->decl_col);
        fprintf(out, "%-10zu %-24s %-10d %-12s\n", i, fe->name, fe->arg_count, loc);
    }
}