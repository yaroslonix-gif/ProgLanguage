#pragma once

/*
 * Формат одной команды SPU (одно слово stack_elem_t):
 *
 *   биты  0..7   — опкод (enum cmds)
 *   бит   8      — JMP-флаг (1 -> RunJumps)
 *   биты 16..19  — N_ARGS_STK (сколько операндов со стека: 0/1/2)
 *   бит   20     — RAM-флаг (адрес берётся из ram[])
 *   биты 24..27  — N_ARGS (числовой аргумент, для PUSH/POP)
 *   биты 28..31  — REG_ARGS (регистровый аргумент, для PUSH/POP)
*/

#define FIELD          0x0F
#define FIELD_SIZE     16

#define N_ARGS_STK_POS 16
#define N_JUMP_POS     8
#define RAM_ARGS_POS   20
#define N_ARGS_POS     24
#define REG_ARGS_POS   28

#define FUNC_POS       8

#define CODE_NAME_SZ   100