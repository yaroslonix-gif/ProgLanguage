#include "compiler.h"

int main(const int argc, const char* argv[]) {
    START_LOGG;

    char code_name[CODE_NAME_SZ] = "";
    CodeNameAndPathFromArgs(argc, argv, code_name);

    if (CreateDir("build") == -1 || CreateDir("build/code") == -1 || CreateDir("build/code/byte_code") == -1) {
        LOGG("cannot create output directories\n");
        STOP_LOGG;
        return 1;
    }

    struct Compiler compiler = {};  
    InitCompiler(&compiler, code_name);

    FindAllLabelsInCode(&compiler);
    TranslateCode(&compiler);

    DestroyCompiler(&compiler);

    printf("ok\n");
    STOP_LOGG;
    return 0;
}

/////////////////////////////////////////////////////////// COMPILER ///////////////////////////////////////////////////////////
void InitCompiler(struct Compiler* compiler, const char* name_program) {
    HARD_ASSERT(compiler != NULL, NULL_ERROR);
    HARD_ASSERT(name_program != NULL, NULL_ERROR);

    snprintf(compiler->name_program_in,      CODE_NAME_SZ, "build/code/%s",                name_program);
    snprintf(compiler->name_program_out,     CODE_NAME_SZ, "build/code/byte_code/byte_%s", name_program);
    snprintf(compiler->name_bin_program_out, CODE_NAME_SZ, "build/code/bin_%s.bin",        name_program);

    int fd = open(compiler->name_program_in, O_RDONLY);
    if (fd == -1) {
        LOGG("cannot open '%s': %s\n", compiler->name_program_in, strerror(errno));
        LOGG("hint: run code_generator first to produce build/code/gen.asm\n");
        COMPILER_FAIL(CANT_OPEN_FILE);
    }
    close(fd);
    read_file_by_lines_one_buf(&compiler->code, compiler->name_program_in);

    compiler->labels = (struct Label*)calloc(BASE_LABELS_CAPACITY, sizeof(compiler->labels[0]));
    HARD_VERIFY(compiler->labels != NULL, NULL_MEMORY_ERR);

    compiler->num_of_labels = 0;
    compiler->labels_capacity = BASE_LABELS_CAPACITY;

    PrepareSz();
    PrepareHash();
}

void DestroyCompiler(struct Compiler* compiler) {
    HARD_ASSERT(compiler != NULL, NULL_ERROR);

    free_text(&compiler->code);
    free(compiler->labels);

    compiler->labels          = NULL;
    compiler->num_of_labels   = 0;
    compiler->labels_capacity = 0;
    compiler->now_line        = 0;
}

/////////////////////////////////////////////////////////// LABELS ///////////////////////////////////////////////////////////
int GetLabelPos(struct Compiler* compiler, const char* label_name) {
    HARD_ASSERT(compiler != NULL, NULL_ERROR);
    HARD_ASSERT(label_name != NULL, NULL_ERROR);

    uint64_t label_hash = CalcHashToEOS(label_name);
    for (size_t i = 0; i < compiler->num_of_labels; i++) {
        if (label_hash == compiler->labels[i].hash) {
            if (strcmp(label_name, compiler->labels[i].name) == 0)
                return (int)compiler->labels[i].pos;
        }
    }
    return -1;
}

void AddLabel(struct Compiler* compiler, const char* label_name, size_t pos) {
    HARD_ASSERT(compiler != NULL, NULL_ERROR);
    HARD_ASSERT(label_name != NULL, NULL_ERROR);

    if (GetLabelPos(compiler, label_name) != -1) {
        LOGG("Label: %s\n", label_name);
        COMPILER_FAIL(LABEL_IS_ALREADY_USED);
    }

    if (compiler->num_of_labels >= compiler->labels_capacity) {
        size_t new_cap = compiler->labels_capacity * 2;
        struct Label* new_labels = (struct Label*)realloc(compiler->labels, new_cap * sizeof(compiler->labels[0]));
        HARD_VERIFY(new_labels != NULL, NO_MEMORY_FOR_LABELS);

        compiler->labels = new_labels;
        compiler->labels_capacity = new_cap;
    }

    struct Label* label = &compiler->labels[compiler->num_of_labels];
    snprintf(label->name, MAX_LABEL_NAME, "%s", label_name);
    label->pos = (int64_t)pos;
    label->hash = CalcHashToEOS(label_name);

    compiler->num_of_labels++;
}

void FindAllLabelsInCode(struct Compiler* compiler) {
    HARD_ASSERT(compiler != NULL, NULL_ERROR);
    LOGG("Finding Labels\n");

    size_t pos = 0;
    size_t cmd_id = 0;
    size_t n_args = 0;
    size_t reg_args = 0;
    
    for (size_t i = 0; i < compiler->code.n_lines; i++) {
        LOGG("Compiling code str number %zd\n", i + 1);

        char cmd_name[MAX_CMD_LEN] = {};
        sscanf(compiler->code.data_ind[i].str, MAX_CMD_LEN_SCAN, cmd_name);
        cmd_id = GetCmdIdByName(cmd_name);

        if (cmd_id == NOT_FOUND_CMD) {
            if (cmd_name[0] == ':') {
                AddLabel(compiler, cmd_name + 1, pos);
                char* args = compiler->code.data_ind[i].str + strlen(cmd_name);
                
                CheckStringForEmpty(args);
                continue;
            }

            if (cmd_name[0] == ';' || strlen(cmd_name) == 0)
                continue;
            
            LOGG("<%s>\n", cmd_name);
            LOGG("Str num %zu\n", i);
            COMPILER_FAIL(LINE_CMD_ERROR);
        }

        n_args   = (cmd_id >> N_ARGS_POS)   & FIELD;
        reg_args = (cmd_id >> REG_ARGS_POS) & FIELD;

        if (cmd_id == PUSH || cmd_id == POP)
            n_args = 2;
        
        pos += n_args + reg_args + 1;
    }
}

/////////////////////////////////////////////////////////// TRANSLATE ///////////////////////////////////////////////////////////
void TranslateCode(struct Compiler* compiler) {
    HARD_ASSERT(compiler != NULL, NULL_ERROR);
    LOGG("Compiling code\n");

    FILE* file_out = fopen(compiler->name_program_out, "w");
    if (file_out == NULL) {
        LOGG("cannot open '%s': %s\n", compiler->name_program_out, strerror(errno));
        COMPILER_FAIL(CANT_OPEN_FILE);
    }

    FILE* bin_out = fopen(compiler->name_bin_program_out, "wb");
    if (bin_out == NULL) {
        LOGG("cannot open '%s': %s\n", compiler->name_program_out, strerror(errno));
        COMPILER_FAIL(CANT_OPEN_FILE);
    }

    size_t cmd_id = 0;
    size_t n_args = 0;
    size_t reg_args = 0;
    
    for (size_t i = 0; i < compiler->code.n_lines; i++) {
        LOGG("Compiling code str number %zd\n", i + 1);

        char cmd_name[MAX_CMD_LEN] = {};
        sscanf(compiler->code.data_ind[i].str, MAX_CMD_LEN_SCAN, cmd_name);
        cmd_id = GetCmdIdByName(cmd_name);

        if (cmd_id == NOT_FOUND_CMD) {
            if (cmd_name[0] == ':')
                continue;
            if (cmd_name[0] == ';' || strlen(cmd_name) == 0)
                continue;
            
            LOGG("<%s>\n", cmd_name);
            LOGG("Str num %zu\n", i);
            COMPILER_FAIL(LINE_CMD_ERROR);
        }
        
        char* args = compiler->code.data_ind[i].str + strlen(cmd_name);
        
        n_args   = (cmd_id >> N_ARGS_POS)   & FIELD;
        reg_args = (cmd_id >> REG_ARGS_POS) & FIELD;

        if (cmd_id == PUSH || cmd_id == POP)
            n_args = 2;

        struct stack_t arguments = {};
        StackInit(&arguments, MAX((size_t)1, n_args + reg_args));

        GetCmdArgs(compiler, &cmd_id, args, &arguments);
        
        fprintf(file_out, "%zx ", cmd_id);
        for (size_t j = 0; j < n_args + reg_args; j++)
            fprintf(file_out, STACK_ELEM_PRINT " ", arguments.data[j]);
        fprintf(file_out, "\n");
        
        stack_elem_t cmd_word = (stack_elem_t)cmd_id;
        fwrite(&cmd_word, sizeof(cmd_word), 1, bin_out);
        fwrite(arguments.data, sizeof(arguments.data[0]), n_args + reg_args, bin_out);
        StackDestroy(&arguments);
    }

    fclose(file_out);
    fclose(bin_out);
}

/////////////////////////////////////////////////////////// GET CMD ARGS ///////////////////////////////////////////////////////////
void GetCmdArgs(struct Compiler* compiler, size_t* cmd_id, char *args, struct stack_t* arguments) { 
    ALOGG;
    HARD_ASSERT(compiler != NULL, NULL_ERROR);
    HARD_ASSERT(cmd_id != NULL, NULL_ERROR);
    HARD_ASSERT(args != NULL, NULL_ERROR);
    HARD_ASSERT(arguments != NULL, NULL_ERROR);

    if ((*cmd_id >> FUNC_POS) % FIELD_SIZE == 1) {     // JMP - ы
        GetJMPArgs(compiler, args, arguments);
        return;
    }

    if (*cmd_id == PUSH) { GetPushArgs(cmd_id, args, arguments); return; }
    if (*cmd_id == POP)  { GetPopArgs(cmd_id, args, arguments);  return; }

    size_t n_args   = (*cmd_id >> N_ARGS_POS)   & FIELD;
    size_t reg_args = (*cmd_id >> REG_ARGS_POS) & FIELD;

    ////========== обработка регистровых параметра ==========////
    for (size_t i = 0; i < reg_args; i++) {
        int count = 0;
        char reg_name[10] = {};
        sscanf(args, "%9s%n", reg_name, &count);
        uint64_t reg_id = GetRegisterIdByName(reg_name);

        if (reg_id >= proc_registers_sz) {
            int64_t value = 0;
            if (sscanf(args, "%lld%n", &value, &count) != 1)
                COMPILER_FAIL(WRONG_ARG);
            StackPush(arguments, (stack_elem_t)value);
        } else {
            StackPush(arguments, (stack_elem_t)reg_id);
        }
        args += count;
    }

    ////========== обработка числовых параметра ==========////
    for (size_t i = 0; i < n_args; i++) {
        int count = 0;
        int64_t value = 0;
        if (sscanf(args, "%lld%n", &value, &count) != 1)
            COMPILER_FAIL(WRONG_ARG);
        StackPush(arguments, (stack_elem_t)value);
        args += count;
    }

    CheckStringForEmpty(args);
}

void GetJMPArgs(struct Compiler* compiler, char *args, struct stack_t* arguments) {
    char label_name[MAX_LABEL_NAME] = {};
    sscanf(args, "%" MAX_LABEL_NAME_SCAN "s", label_name);

    int pos = GetLabelPos(compiler, label_name);
    if (pos == -1) {
        LOGG("Label: <%s>\n", label_name);
        COMPILER_FAIL(NO_LABEL);
    }
    
    StackPush(arguments, (stack_elem_t)pos);
}

/////////////////////////////////////////////////////////// PUSH ///////////////////////////////////////////////////////////
void DoubleParamPush(char* plus_ch, size_t* cmd_id, char *params, struct stack_t* arguments) {
    HARD_ASSERT(plus_ch != NULL, NULL_ERROR);
    HARD_ASSERT(cmd_id != NULL, NULL_ERROR);
    HARD_ASSERT(params != NULL, NULL_ERROR);
    HARD_ASSERT(arguments != NULL, NULL_ERROR);

    plus_ch[0] = '\0';
    plus_ch++;

    *cmd_id |= (1u << REG_ARGS_POS);
    *cmd_id |= (1u << N_ARGS_POS);

    uint64_t reg_id = GetRegisterIdByName(params);
    if (reg_id >= proc_registers_sz) {
        LOGG("unknown register '%s' before '+' in PUSH\n", params);
        COMPILER_FAIL(WRONG_ARG);
    }
    StackPush(arguments, (stack_elem_t)reg_id);

    int count = 0;
    int64_t arg = 0;
    if (sscanf(plus_ch, "%lld%n", &arg, &count) != 1) {
        LOGG("cannot parse integer after '+' in PUSH: '%s'\n", plus_ch);
        COMPILER_FAIL(WRONG_ARG);
    }
    StackPush(arguments, (stack_elem_t)arg);
    plus_ch += count;

    CheckStringForEmpty(plus_ch);
}

void GetPushArgs(size_t* cmd_id, char *args, struct stack_t* arguments) {
    HARD_ASSERT(cmd_id != NULL, NULL_ERROR);
    HARD_ASSERT(args != NULL, NULL_ERROR);
    HARD_ASSERT(arguments != NULL, NULL_ERROR);

    char parameters[40] = {};
    int count = 0;
    sscanf(args, "%39s%n", parameters, &count);

    char *params     = parameters;
    size_t params_sz = strlen(params);

    if (params_sz >= 2 && params[0] == '[' && params[params_sz - 1] == ']') {
        *cmd_id |= (1u << RAM_ARGS_POS);
        params[params_sz - 1] = '\0';
        params++;
    }

    char *plus_ch = strchr(params, '+'); 
    if (plus_ch != NULL) {
        DoubleParamPush(plus_ch, cmd_id, params, arguments);
        return;
    }

    uint64_t reg_id = GetRegisterIdByName(params);
    if (reg_id >= proc_registers_sz) {
        int64_t arg = 0;
        if (sscanf(params, "%lld", &arg) != 1) {
            LOGG("POP: cannot parse '%s' as register or integer\n", params);
            COMPILER_FAIL(WRONG_ARG);
        }

        StackPush(arguments, 0);
        StackPush(arguments, (stack_elem_t)arg);
        *cmd_id |= (1u << N_ARGS_POS);
    } else {
        StackPush(arguments, (stack_elem_t)reg_id);
        StackPush(arguments, 0);
        *cmd_id |= (1u << REG_ARGS_POS);
    }

    CheckStringForEmpty(args + count);
}

/////////////////////////////////////////////////////////// POP ///////////////////////////////////////////////////////////
void DoubleParamPop(char* plus_ch, size_t* cmd_id, char *params, struct stack_t* arguments) {
    HARD_ASSERT(plus_ch != NULL, NULL_ERROR);
    HARD_ASSERT(cmd_id != NULL, NULL_ERROR);
    HARD_ASSERT(params != NULL, NULL_ERROR);
    HARD_ASSERT(arguments != NULL, NULL_ERROR);

    plus_ch[0] = '\0';
    plus_ch++;

    *cmd_id |= (1u << REG_ARGS_POS);
    *cmd_id |= (1u << N_ARGS_POS);

    uint64_t reg_id = GetRegisterIdByName(params);
    if (reg_id >= proc_registers_sz) {
        LOGG("unknown register '%s' before '+' in PUSH\n", params);
        COMPILER_FAIL(WRONG_ARG);
    }
    StackPush(arguments, (stack_elem_t)reg_id);

    int count = 0;
    int64_t arg = 0;
    if (sscanf(plus_ch, "%lld%n", &arg, &count) != 1) {
        LOGG("cannot parse integer after '+' in POP: '%s'\n", plus_ch);
        COMPILER_FAIL(WRONG_ARG);
    }
    StackPush(arguments, (stack_elem_t)arg);
    plus_ch += count;

    CheckStringForEmpty(plus_ch);
}

void GetPopArgs(size_t* cmd_id, char *args, struct stack_t* arguments) {
    HARD_ASSERT(cmd_id != NULL, NULL_ERROR);
    HARD_ASSERT(args != NULL, NULL_ERROR);
    HARD_ASSERT(arguments != NULL, NULL_ERROR);

    char parameters[40] = {};
    int count = 0;
    sscanf(args, "%39s%n", parameters, &count);
    
    char *params     = parameters;
    size_t params_sz = strlen(params);

    if (params_sz >= 2 && params[0] == '[' && params[params_sz - 1] == ']') {
        *cmd_id |= (1 << RAM_ARGS_POS);
        params[params_sz - 1] = '\0';
        params++;

        char *plus_ch = strchr(params, '+');
        if (plus_ch != NULL) {
            DoubleParamPop(plus_ch, cmd_id, params, arguments);
            return;
        }
    }

    uint64_t reg_id = GetRegisterIdByName(params);
    if (reg_id >= proc_registers_sz) {
        int64_t arg = 0;
        if (sscanf(params, "%lld", &arg) != 1) {
            LOGG("POP: cannot parse '%s' as register or integer\n", params);
            COMPILER_FAIL(WRONG_ARG);
        }

        StackPush(arguments, 0);
        StackPush(arguments, (stack_elem_t)arg);
        *cmd_id |= (1u << N_ARGS_POS);
    } else {
        StackPush(arguments, (stack_elem_t)reg_id);
        StackPush(arguments, 0);
        *cmd_id |= (1u << REG_ARGS_POS);
    }

    CheckStringForEmpty(args + count);
}

/////////////////////////////////////////////////////////// GET BY NAME ///////////////////////////////////////////////////////////
static int StrEqualNoCase(const char* a, const char* b) {
    HARD_ASSERT(a != NULL, NULL_ERROR);
    HARD_ASSERT(b != NULL, NULL_ERROR);

    while (*a != 0 && *b != 0) {
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b))
            return 0;
        a++; b++;
    }

    return *a == *b;
}

uint64_t GetCmdIdByName(const char* cmd_name) {
    HARD_ASSERT(cmd_name != NULL, NULL_ERROR);

    uint64_t cmd_hash = CalcHashToEOSUpper(cmd_name);
    for (size_t i = 0; i < comands_sz; i++) {
        if (cmd_hash != comands[i].hash)
            continue;
        
        if (StrEqualNoCase(cmd_name, comands[i].name.str))
            return comands[i].cmd_id;
    }
    return NOT_FOUND_CMD;
}

uint64_t GetRegisterIdByName(const char* reg_name) {
    HARD_ASSERT(reg_name != NULL, NULL_ERROR);

    uint64_t reg_hash = CalcHashToEOS(reg_name);
    for (size_t i = 0; i < proc_registers_sz; i++) {
        if (reg_hash != proc_registers[i].hash)
            continue;
        
        if (strcmp(reg_name, proc_registers[i].name.str) == 0)
            return proc_registers[i].reg_id;
    }
    return NOT_FOUND_REG;
}

/////////////////////////////////////////////////////////// ADDITIONAL ///////////////////////////////////////////////////////////
int CheckStringForEmpty(const char* source) {
    HARD_ASSERT(source != NULL, NULL_ERROR);

    char str[100] = "";
    if (sscanf(source, "%99s", str) <= 0)
        return 1;
    
    if (str[0] == ';')
        return 1;

    COMPILER_FAIL(WRONG_ARG);
    return 0;
}

/////////////////////////////////////////////////////////// HASH / PREPARE ///////////////////////////////////////////////////////////
void PrepareHash() {
    for (size_t i = 0; i < comands_sz; i++)
        comands[i].hash = CalcHashToEOSUpper(comands[i].name.str);

    for (size_t i = 0; i < proc_registers_sz; i++)
        proc_registers[i].hash = CalcHashToEOS(proc_registers[i].name.str);
}

void PrepareSz() {
    for (size_t i = 0; i < comands_sz; i++)
        comands[i].name.len = strlen(comands[i].name.str);

    for (size_t i = 0; i < proc_registers_sz; i++)
        proc_registers[i].name.len = strlen(proc_registers[i].name.str);
}

uint64_t CalcHashToEOS(const char* data) {  // хеш djb2
    HARD_ASSERT(data != NULL, NULL_ERROR);

    uint64_t hash = 5381;
    for (size_t i = 0; data[i] != '\0'; i++)
        hash = ((hash << 5) + hash) + (uint64_t)data[i];

    return hash;
}

uint64_t CalcHashToEOSUpper(const char* data) {  // хеш djb2
    HARD_ASSERT(data != NULL, NULL_ERROR);

    uint64_t hash = 5381;
    for (size_t i = 0; data[i] != 0; i++)
        hash = ((hash << 5) + hash) + (uint64_t)toupper(data[i]);

    return hash;
}

/////////////////////////////////////////////////////////// ARGS ///////////////////////////////////////////////////////////
void CodeNameAndPathFromArgs(const int argc, const char* argv[], char* code_name) {
    HARD_ASSERT(argv != NULL, NULL_ERROR);
    HARD_ASSERT(code_name != NULL, NULL_ERROR);

    if (argc != 2)
        COMPILER_FAIL(WRONG_COMP_PROG_ARGS);
    
    snprintf(code_name, CODE_NAME_SZ, "%s", argv[1]);
}

/////////////////////////////////////////////////////////// GLOBAL ///////////////////////////////////////////////////////////
struct comand comands[] = {
    {{"NOCMD", 0}, 0, NOCMD},

    {{"PUSH", 0}, 0, PUSH},
    {{"POP",  0}, 0, POP},

    {{"ADD",  0}, 0, ADD},
    {{"SUB",  0}, 0, SUB},
    {{"MUL",  0}, 0, MUL},
    {{"DIV",  0}, 0, DIV},
    {{"POW",  0}, 0, POW},

    {{"LT",   0}, 0, LT},
    {{"GT",   0}, 0, GT},
    {{"LE",   0}, 0, LE},
    {{"GE",   0}, 0, GE},
    {{"EQ",   0}, 0, EQ},
    {{"NE",   0}, 0, NE},
    {{"LAND", 0}, 0, LAND},
    {{"LOR",  0}, 0, LOR},

    {{"HLT",  0}, 0, HLT},
    {{"RET",  0}, 0, RET},
    {{"OUT",  0}, 0, OUT},
    {{"OUTC", 0}, 0, OUTC},
    {{"IN",   0}, 0, IN},

    {{"JMP",  0}, 0, JMP},
    {{"JA",   0}, 0, JA},
    {{"JB",   0}, 0, JB},
    {{"JAE",  0}, 0, JAE},
    {{"JBE",  0}, 0, JBE},
    {{"JE",   0}, 0, JE},
    {{"JNE",  0}, 0, JNE},
    {{"JZ",   0}, 0, JZ},
    {{"JNZ",  0}, 0, JNZ},
    {{"CALL", 0}, 0, CALL},

    {{"SQRT", 0}, 0, SQRT},
};

struct proc_register proc_registers[] = {
    {{"OX", 0}, 0, OX},
    {{"AX", 0}, 0, AX},
    {{"BX", 0}, 0, BX},
    {{"CX", 0}, 0, CX},
    {{"DX", 0}, 0, DX},
    {{"EX", 0}, 0, EX},
    {{"FX", 0}, 0, FX},
    {{"GX", 0}, 0, GX},
    {{"BP", 0}, 0, BP},
    {{"RX", 0}, 0, RX},
};

const size_t comands_sz = sizeof(comands) / sizeof(comands[0]);

const size_t proc_registers_sz = sizeof(proc_registers) / sizeof(proc_registers[0]);