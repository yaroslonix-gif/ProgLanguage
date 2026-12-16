#pragma once

#include "base.h"

enum cmds {
    NOCMD = 0x0,

    HLT  = 0x00000001,
    RET  = 0x00000002,
    OUT  = 0x00000003,
    IN   = 0x00000004,
    PUSH = 0x00000005,
    POP  = 0x00000006,
    OUTC = 0x00000007,

    JMP  = 0x01000110,
    JA   = 0x01000111,
    JB   = 0x01000112,
    JAE  = 0x01000113,
    JBE  = 0x01000114,
    JE   = 0x01000115,
    JNE  = 0x01000116,
    JZ   = 0x01000117,
    JNZ  = 0x01000118,
    CALL = 0x0100011F,

    ADD = 0x00020001,
    SUB = 0x00020002,
    MUL = 0x00020003,
    DIV = 0x00020004,
    POW = 0x00020005,

    LT  = 0x00020006,
    GT  = 0x00020007,
    LE  = 0x00020008,
    GE  = 0x00020009,
    EQ  = 0x0002000A,
    NE  = 0x0002000B,

    LAND = 0x0002000C,
    LOR  = 0x0002000D,

    SQRT = 0x00010001,
};