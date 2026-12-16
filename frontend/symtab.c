#include "symtab.h"

void VarTableInit(VarTable* vt) {
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    vt->data = NULL;
    vt->count = 0;
    vt->cap = 0;
    memset(vt->func_slot_counter, 0, sizeof(vt->func_slot_counter));
}

void VarTableFree(VarTable* vt) {
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    for (size_t i = 0; i < vt->count; i++)
        free(vt->data[i].name);
    
    free(vt->data);
    vt->data = NULL;
    vt->count = vt->cap = 0;
    memset(vt->func_slot_counter, 0, sizeof(vt->func_slot_counter));
}

int VarTableFind(const VarTable* vt, const char* name, int func_id) {
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    HARD_ASSERT(name != NULL, NULL_ERROR);

    for (size_t i = 0; i < vt->count; i++) {
        if (vt->data[i].func_id == func_id && strcmp(vt->data[i].name, name) == 0)
            return (int)i;
    }

    return -1;
}

int VarTableAdd(VarTable* vt, const char* name, int func_id, size_t line, size_t col) {
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    HARD_ASSERT(name != NULL, NULL_ERROR);
    HARD_ASSERT(func_id >= 0 && func_id < MAX_FUNCS, NULL_ERROR);

    int existing = VarTableFind(vt, name, func_id);
    if (existing != -1) {
        VarSymbol* sym = &vt->data[existing];
        LOGG("warning at %zu:%zu: redeclaration of '%s' in '%s' (previous at %zu:%zu)\n",
             line, col, name, FuncName(func_id), sym->decl_line, sym->decl_col);
        return sym->slot;
    }

    if (vt->count == vt->cap) {
        size_t new_cap = vt->cap ? vt->cap * 2 : 16;
        VarSymbol* new_data = (VarSymbol*)realloc(vt->data, new_cap * sizeof(VarSymbol));
        HARD_VERIFY(new_data != NULL, NULL_MEMORY_ERR);
        vt->data = new_data;
        vt->cap = new_cap;
    }

    VarSymbol* sym = &vt->data[vt->count];
    sym->name = strdup(name);
    HARD_VERIFY(sym->name != NULL, NULL_MEMORY_ERR);
    sym->slot = vt->func_slot_counter[func_id]++;
    sym->func_id = func_id;
    sym->use_count = 0;
    sym->decl_line = line;
    sym->decl_col = col;

    vt->count++;
    return sym->slot;
}


void VarTableUse(VarTable* vt, const char* name, int func_id, size_t line, size_t col) {
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    HARD_ASSERT(name != NULL, NULL_ERROR);

    int idx = VarTableFind(vt, name, func_id);
    if (idx == -1) {
        LOGG("warning at %zu:%zu: use of undeclared variable '%s' in '%s'\n", line, col, name, FuncName(func_id));
        return;
    }
    vt->data[idx].use_count++;
}

void VarTableReportUnused(const VarTable* vt) {
    HARD_ASSERT(vt != NULL, NULL_ERROR);

    for (size_t i = 0; i < vt->count; i++) {
        const VarSymbol* sym = &vt->data[i];
        if (sym->use_count == 0) {
            LOGG("warning at %zu:%zu: variable '%s' in '%s' is declared but never used\n",
                 sym->decl_line, sym->decl_col, sym->name, FuncName(sym->func_id));
        }
    }
}

int VarTableFrameSize(const VarTable* vt, int func_id) {
    HARD_ASSERT(func_id >= 0 && func_id < MAX_FUNCS, NULL_ERROR);
    return vt->func_slot_counter[func_id];
}

void VarTablePrint(const VarTable* vt, FILE* out) {
    HARD_ASSERT(vt != NULL, NULL_ERROR);
    HARD_ASSERT(out != NULL, NULL_ERROR);

    fprintf(out, "%-24s %-6s %-10s %-6s %-12s\n", "name", "slot", "func", "uses", "declared");
    fprintf(out, "%-24s %-6s %-10s %-6s %-12s\n", "----", "----", "----", "----", "--------");

    for (size_t i = 0; i < vt->count; i++) {
        const VarSymbol* sym = &vt->data[i];
        char locbuf[32] = {};
        snprintf(locbuf, sizeof(locbuf), "%zu:%zu", sym->decl_line, sym->decl_col);
        fprintf(out, "%-24s %-6d %-10s %-6d %-12s\n", sym->name, sym->slot, FuncName(sym->func_id), sym->use_count, locbuf);
    }
}

const char* FuncName(int func_id) {
    static char buf[16] = {};
    switch (func_id) {
        case 0: return "main";
        default: snprintf(buf, sizeof(buf), "func%d", func_id); return buf;
    }
}