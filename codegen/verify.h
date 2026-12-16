#pragma once

#include "base.h"
#include "tree.h"
#include "symtab.h"
#include "functab.h"


int VerifyProgram(const Node* root, const VarTable* vt, const FuncTable* ft);