#include "processor.h"

int main(const int argc, const char* argv[]) {
    START_LOGG;

    char code_name[CODE_NAME_SZ] = "";
    CodeNameAndPathFromArgs(argc, argv, code_name);

    struct SPU spu = {};
    SPUInit(&spu);
    SPUDownloadCode(&spu, code_name);

    while (RunComand(&spu));

    SPUDestroy(&spu);

    printf("ok\n");
    STOP_LOGG;
    return 0;
}

/////////////////////////////////////////////////////////// ОБРАБОТКА КОМАНД ///////////////////////////////////////////////////////////
void CodeNameAndPathFromArgs(const int argc, const char* argv[], char* code_name) {
    HARD_ASSERT(argv != NULL, NULL_ERROR);
    HARD_ASSERT(code_name != NULL, NULL_ERROR);

    if (argc != 2)
        PROC_FAIL(WRONG_PROG_ARGS);
    
    snprintf(code_name, CODE_NAME_SZ, "build/code/%s", argv[1]);
}

int RunComand(struct SPU* spu) {
    HARD_ASSERT(spu != NULL, NULL_ERROR);

    uint64_t cmd_pc = spu->pc;
    stack_elem_t cmd = SPUGetCmd(spu);

    if (cmd == HLT)   return 0; // end of asm prog
    if (cmd == NOCMD) return 1; // empty comand

    int n_stk  = (int)((cmd >> N_ARGS_STK_POS) & FIELD);
    int is_jmp = (int)((cmd >> N_JUMP_POS)     & FIELD);

    if (n_stk  == 2) { RunArithmeticCmd2Vals(spu, cmd); return 1; }
    if (n_stk  == 1) { RunArithmeticCmd1Val (spu, cmd); return 1; }
    if (is_jmp == 1) { RunJumps             (spu, cmd); return 1; }
    if (n_stk  == 0) { RunNotArithmetic     (spu, cmd); return 1; }

    LOGG("RunComand: unknown cmd=0x%llx at pc=%llu (n_stk=%d, is_jmp=%d)\n",
         (unsigned long long)cmd, (unsigned long long)cmd_pc, n_stk, is_jmp);
    PROC_FAIL(WRONG_COMAND);
    return 0;
}

/////////////////////////////////////////////////////////// БИНАРНЫЕ ОПЕРАЦИИ ///////////////////////////////////////////////////////////
void RunArithmeticCmd2Vals(struct SPU* spu, stack_elem_t cmd) {
    SPU_HARD_ASSERT(spu);

    stack_elem_t second_elem = SPUPopStkEl(spu);
    stack_elem_t first_elem = SPUPopStkEl(spu);
    stack_elem_t result = 0;

    switch (cmd) {
        case ADD: result = first_elem + second_elem; break;
        case SUB: result = first_elem - second_elem; break;
        case MUL: result = first_elem * second_elem; break;
        
        case DIV:
            if (second_elem == 0) PROC_FAIL(DIVISION_BY_ZERO);
            result = first_elem / second_elem;
            break;
        
        case POW:
            result = (stack_elem_t)pow((double)first_elem, (double)second_elem);
            break;
        
        case LT:  result = (first_elem <  second_elem) ? 1 : 0; break;
        case GT:  result = (first_elem >  second_elem) ? 1 : 0; break;
        case LE:  result = (first_elem <= second_elem) ? 1 : 0; break;
        case GE:  result = (first_elem >= second_elem) ? 1 : 0; break;
        case EQ:  result = (first_elem == second_elem) ? 1 : 0; break;
        case NE:  result = (first_elem != second_elem) ? 1 : 0; break;

        case LAND: result = (first_elem != 0 && second_elem != 0) ? 1 : 0; break;
        case LOR:  result = (first_elem != 0 || second_elem != 0) ? 1 : 0; break;

        default:
            PROC_FAIL(WRONG_COMAND);
            break;
    }

    SPUPushStkEl(spu, result);
}

/////////////////////////////////////////////////////////// УНАРНЫЕ ОПЕРАЦИИ ///////////////////////////////////////////////////////////
void RunArithmeticCmd1Val(struct SPU* spu, stack_elem_t cmd) {
    SPU_HARD_ASSERT(spu);

    stack_elem_t elem = SPUPopStkEl(spu);
    stack_elem_t result = 0;

    switch (cmd) {
        case SQRT:
            if (elem < 0) PROC_FAIL(SQRT_FROM_NEG);
            result = (stack_elem_t)sqrt((double)elem);
            break;
        
        default:
            PROC_FAIL(WRONG_COMAND);
            break;
    }

    SPUPushStkEl(spu, result);
}

/////////////////////////////////////////////////////////// ПРОЧИЕ ///////////////////////////////////////////////////////////
void RunNotArithmetic(struct SPU* spu, stack_elem_t cmd) {
    SPU_HARD_ASSERT(spu);

    stack_elem_t reg = 0;
    stack_elem_t value = 0;

    if ((cmd & 0x000FFFFF) == PUSH) { RunPush(spu, cmd); return; }
    if ((cmd & 0x000FFFFF) == POP)  { RunPop (spu, cmd); return; }

    switch (cmd) {
        case RET:
            reg = SPUPopStkRet(spu);
            SPUSetpc(spu, (uint64_t)reg);
            break;

        case OUT:  printf(STACK_ELEM_PRINT "\n", SPUPopStkEl(spu)); break;
        case OUTC: printf("%c", (char)SPUPopStkEl(spu));             break;
        
        case IN:
            //printf("Enter number:\n");
            if (scanf(STACK_ELEM_SCAN, &value) <= 0)
                PROC_FAIL(SCAN_ERROR);
            SPUPushStkEl(spu, value);
            break;
        
        default:
            PROC_FAIL(WRONG_COMAND);
            break;
    }
}

/////////////////////////////////////////////////////////// PUSH / POP ///////////////////////////////////////////////////////////
void RunPush(struct SPU* spu, stack_elem_t cmd) {
    SPU_HARD_ASSERT(spu);

    stack_elem_t value = 0;
    stack_elem_t second_value = 0;

    if (((cmd >> REG_ARGS_POS) & FIELD) == 1) {
        value = SPUGetReg(spu, SPUGetArg(spu));
    } else {
        SPUGetArg(spu);
    }

    if (((cmd >> N_ARGS_POS) & FIELD) == 1) {
        second_value = SPUGetArg(spu);
    } else {
        SPUGetArg(spu);
    }

    value += second_value;

    if (((cmd >> RAM_ARGS_POS) & FIELD) == 1) {
        HARD_VERIFY((0 <= value) && (value < RAM_SIZE), RAM_ID_OUT_OF_RAM);
        SPUPushStkEl(spu, spu->ram[value]);
    } else {
        SPUPushStkEl(spu, value);
    }
}

void RunPop(struct SPU* spu, stack_elem_t cmd) {
    SPU_HARD_ASSERT(spu);

    stack_elem_t reg = 0;
    stack_elem_t second_reg = 0;

    if (((cmd >> REG_ARGS_POS) & FIELD) == 1) {
        reg = SPUGetArg(spu);
    } else {
        SPUGetArg(spu);
    }

    if (((cmd >> N_ARGS_POS) & FIELD) == 1) {
        second_reg = SPUGetArg(spu);
    } else {
        SPUGetArg(spu);
    }

    stack_elem_t pop_value = SPUPopStkEl(spu);

    if (((cmd >> RAM_ARGS_POS) & FIELD) == 1) {
        if (((cmd >> REG_ARGS_POS) & FIELD) == 1)
            reg = SPUGetReg(spu, reg);
        
        reg += second_reg;
        HARD_VERIFY((0 <= reg) && (reg < RAM_SIZE), RAM_ID_OUT_OF_RAM);
        spu->ram[reg] = pop_value;

    } else if (((cmd >> REG_ARGS_POS) & FIELD) == 1) {
        SPUPutReg(spu, reg, pop_value);
    }
}

/////////////////////////////////////////////////////////// ПРЫЖКИ ///////////////////////////////////////////////////////////
void RunJumps(struct SPU* spu, stack_elem_t cmd) {
    SPU_HARD_ASSERT(spu);

    stack_elem_t addr = SPUGetArg(spu);
    
    switch (cmd) {
        case JMP:
            SPUSetpc(spu, (uint64_t)addr);
            return;
        case CALL:
            SPUPushRet(spu);
            SPUSetpc(spu, (uint64_t)addr);
            return;
        case JZ: {
            stack_elem_t value = SPUPopStkEl(spu);
            if (value == 0) SPUSetpc(spu, (uint64_t)addr);
            return;
        }
        case JNZ: {
            stack_elem_t value = SPUPopStkEl(spu);
            if (value != 0) SPUSetpc(spu, (uint64_t)addr);
            return;
        }
        default:
            break;
    }

    stack_elem_t second_elem = SPUPopStkEl(spu);
    stack_elem_t first_elem = SPUPopStkEl(spu);
    
    switch (cmd) {
        case JA:  if (first_elem >  second_elem) SPUSetpc(spu, (uint64_t)addr); break;
        case JB:  if (first_elem <  second_elem) SPUSetpc(spu, (uint64_t)addr); break;
        case JAE: if (first_elem >= second_elem) SPUSetpc(spu, (uint64_t)addr); break;
        case JBE: if (first_elem <= second_elem) SPUSetpc(spu, (uint64_t)addr); break;
        case JE:  if (first_elem == second_elem) SPUSetpc(spu, (uint64_t)addr); break;
        case JNE: if (first_elem != second_elem) SPUSetpc(spu, (uint64_t)addr); break;
        default:
            PROC_FAIL(WRONG_COMAND);
            break;
    }
}


/////////////////////////////////////////////////////////// SPU ///////////////////////////////////////////////////////////
void SPUInit(struct SPU* spu) {
    HARD_ASSERT(spu != NULL, NULL_ERROR);

    spu->pc = 0;
    StackInit(&spu->stack, 10);
    StackInit(&spu->ret_stack, 10);
}

void SPUDestroy(struct SPU* spu) {
    SPU_HARD_ASSERT(spu);

    StackDestroy(&spu->stack);
    StackDestroy(&spu->ret_stack);
}

void SPUDownloadCode(struct SPU* spu, const char* file_name) {
    SPU_HARD_ASSERT(spu);
    HARD_ASSERT(file_name != NULL, NULL_ERROR);

    FILE* bin_file = fopen(file_name, "rb");
    HARD_VERIFY(bin_file != NULL, CANT_OPEN_FILE);

    size_t code_sz = get_file_size_by_file_name(file_name) / sizeof(spu->code[0]);
    if (code_sz > CODE_SIZE) {
        fclose(bin_file);
        PROC_FAIL(CODE_OVERFLOW);
    }

    size_t read_count = fread(&spu->code, sizeof(spu->code[0]), code_sz, bin_file);
    if (read_count != code_sz) {
        fclose(bin_file);
        PROC_FAIL(READ_ERROR);
    }

    if (code_sz < CODE_SIZE)
        spu->code[code_sz] = HLT;

    fclose(bin_file);
}

/////////////////////////////////////////////////////////// SPU Доступ ///////////////////////////////////////////////////////////
void SPUSetpc(struct SPU* spu, uint64_t pc) {
    SPU_HARD_ASSERT(spu);
    HARD_VERIFY(pc < CODE_SIZE, PC_OUT_OF_CODE);
    spu->pc = pc;
}

stack_elem_t SPUGetCmd(struct SPU* spu) {
    SPU_HARD_ASSERT(spu);
    HARD_VERIFY(spu->pc < CODE_SIZE, PC_OUT_OF_CODE);

    stack_elem_t cmd = spu->code[spu->pc];
    spu->pc++;
    return cmd;
}

stack_elem_t SPUGetArg(struct SPU* spu) {
    SPU_HARD_ASSERT(spu);
    HARD_VERIFY(spu->pc < CODE_SIZE, PC_OUT_OF_CODE);

    stack_elem_t arg = spu->code[spu->pc];
    spu->pc++;
    return arg;
}

stack_elem_t SPUGetReg(struct SPU* spu, stack_elem_t reg) {
    SPU_HARD_ASSERT(spu);
    HARD_VERIFY((0 <= reg) && (reg < REGS_SIZE), REG_ID_OUT_OF_REG);
    return spu->registers[reg];
}

void SPUPutReg(struct SPU* spu, stack_elem_t reg, stack_elem_t value) {
    SPU_HARD_ASSERT(spu);
    HARD_VERIFY((0 <= reg) && (reg < REGS_SIZE), REG_ID_OUT_OF_REG);
    spu->registers[reg] = value;
}

/////////////////////////////////////////////////////////// SPU Доступ ///////////////////////////////////////////////////////////
void SPUPushRet(struct SPU* spu) {
    SPU_HARD_ASSERT(spu);
    StackPush(&spu->ret_stack, (stack_elem_t)spu->pc);
}

stack_elem_t SPUPopStkEl(struct SPU* spu) {
    SPU_HARD_ASSERT(spu);
    return StackPop(&spu->stack);
}

stack_elem_t SPUPopStkRet(struct SPU* spu) {
    SPU_HARD_ASSERT(spu);
    return StackPop(&spu->ret_stack);
}

void SPUPushStkEl(struct SPU* spu, const stack_elem_t value) {
    SPU_HARD_ASSERT(spu);
    StackPush(&spu->stack, value);
}

/////////////////////////////////////////////////////////// SPU Verify / View ///////////////////////////////////////////////////////////
enum processor_status SPUVerify(struct SPU* spu) {
    HARD_VERIFY(spu != NULL, SPU_IS_NULL);

    struct debug_params stk_debug_params = STACK_DEBUG_VALUES_FOR_DUMP;
    
    STACK_HARD_ASSERT((&spu->stack));
    STACK_HARD_ASSERT((&spu->ret_stack));
    HARD_VERIFY(spu->pc < CODE_SIZE, PC_OUT_OF_CODE);

    return PROCESSOR_OK;
}

void SPUviewStack(struct SPU* spu) {
    SPU_HARD_ASSERT(spu);
    StackPrint(stdout, &spu->ret_stack);
}