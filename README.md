# ProgLang — компилируемый язык программирования

ProgLang — небольшой императивный язык с явной типизацией (только `int`), поддержкой функций, условий, циклов и встроенного ввода-вывода. Исходный код компилируется в ассемблер собственной стековой виртуальной машины (SPU), транслируется в байткод и исполняется.

Компилятор разделён на **4 независимых бинаря**, связанных через промежуточные файлы:

```
code.txt ──► ast_builder ──► build/savefile.txt
                                 ──► code_generator ──► build/code/gen.asm
                                                           ──► assembler ──► build/code/bin_gen.bin
                                                                               ──► vm (SPU) ──► результат
```

Каждый этап можно пересобирать и запускать отдельно. Между этапами — только текстовые артефакты (AST-файл и `.asm`), что позволяет независимо менять парсер, кодоген и ассемблер.

---

## Синтаксис языка

### Ключевые слова

| Ключевое слово | Назначение |
|---|---|
| `func` | объявление функции |
| `int` | объявление переменной (единственный тип) |
| `if` / `else` | условный оператор |
| `while` | цикл с предусловием |
| `print` | печать значения |
| `input` | ввод значения с клавиатуры |
| `return` | возврат из функции |
| `call` | вызов функции как statement (опционально) |
| `sqrt` | квадратный корень (унарный оператор) |

### Операторы

`+` `-` `*` `/` — арифметика  
`<` `>` `<=` `>=` `==` `!=` — сравнения  
`&&` `||` — логические И / ИЛИ  
`=` — присваивание  
`@ ... @` — комментарий (любые символы внутри)

### Типы

Один тип — знаковое целое (`long long`, 64 бита). `int x = 5;` — объявление с инициализацией. `int a, b, c;` — цепочка объявлений.

### Обязательные правила

> [!WARNING]
> **Первая функция в файле должна быть `main`** и иметь 0 параметров. Иначе — ошибка парсинга.
> **`func` нельзя объявлять внутри другой функции.** Функции — только на верхнем уровне.

### Пример

```c
@ программа вычисляет число Фибоначчи @
func main() {
    int n;
    input n;
    print(fib(n));
}

func fib(n) {
    if (n <= 2) {
        return 1;
    }
    return fib(n - 1) + fib(n - 2);
}
```

---

## Структура AST

```c
enum Node_type {
    TYPE_UNKNOWN = 0,
    TYPE_VAL,       // число (atom.value.num)
    TYPE_VAR,       // имя переменной (atom.value.var_name)
    TYPE_OP,        // оператор: + - * / < > <= >= == != && || sqrt
    TYPE_ASSIGN,    // left = lhs, right = rhs
    TYPE_IF,        // left = cond, right = then; then->next = else
    TYPE_WHILE,     // left = cond, right = body
    TYPE_DECL,      // atom = имя; left = init (или NULL); next = DECL-цепочка
    TYPE_BLOCK,     // left = первый stmt; цепочка через ->next
    TYPE_PRINT,     // left = выражение
    TYPE_INPUT,     // atom = имя переменной
    TYPE_FUNC,      // atom = имя; left = params; right = body
    TYPE_CALL,      // atom = имя; left = args (expr-цепочка)
    TYPE_RETURN,    // left = expr (или NULL)
};

typedef struct Node {
    enum Node_type type;
    Atom atom;              // значение узла: num / var_name / op_code / kw / punct
    struct Node* left;
    struct Node* right;
    struct Node* next;      // сиблинг (цепочки: блоки, decl, args)
    struct Node* parent;
} Node;

struct bin_tree {
    Node* root;             // корень (первая функция, обычно main)
};
```

Каждый узел AST — **бинарный** (`left`/`right`), а списки (statements в блоке, аргументы вызова, цепочки `int a, b, c;`) — через `next`. `parent` — производное поле, для навигации вверх (не сериализуется в save-файл, восстанавливается при загрузке).

### Таблицы

Помимо дерева, парсер заполняет две таблицы:

```c
typedef struct {
    char*  name;
    int    slot;            // per-function: 0..frame_size-1
    int    func_id;
    int    use_count;
    size_t decl_line, decl_col;
} VarSymbol;

typedef struct {
    VarSymbol* data;
    size_t count, cap;
    int    func_slot_counter[MAX_FUNCS];
} VarTable;

typedef struct {
    char*  name;
    int    arg_count;       // -1 = ещё не известно
    size_t decl_line, decl_col;
} FuncEntry;

typedef struct {
    FuncEntry* data;
    size_t count, cap;
} FuncTable;
```

`func_id` = индекс в `FuncTable.data[]`. `0 = main`. `slot` — позиция переменной **внутри своего фрейма** (не глобальный индекс).

---

## Компоненты

### `ast_builder` — парсер

`code.txt` → `build/savefile.txt`

Загружает файл, токенизирует, рекурсивно-нисходящим парсером строит AST, заполняет `VarTable` и `FuncTable`, дампит дерево в `build/dump/*.png` через Graphviz и сериализует AST в `build/savefile_<name>.txt`.

В конце — предупреждения о неиспользуемых переменных (`use_count == 0`) и о переобъявлениях.

### `code_generator` — кодогенератор

`build/savefile.txt` → `build/code/gen.asm`

Загружает AST из save-файла, прогоняет **верификатор** (проверка корректности AST, таблиц, вызовов) и генерирует ассемблер SPU. Соглашение вызова — BP-фрейм:

```
Caller:  PUSH BP; <args>; BP += caller_fs; CALL callee
Callee:  POP [BP+i]; <body>; POP RX; JMP epilogue
Epilogue: POP BP; RET
```

Регистры: `BP` (база фрейма, 8), `RX` (возврат, 9), `OX` (scratch, 0), `AX..GX` (общие, 1..7).

### `assembler` — ассемблер

`build/code/gen.asm` → `build/code/bin_gen.bin`

Читает текстовый ассемблер, разрешает метки (`:label`), кодирует команды в бинарный формат (одно слово `stack_elem_t` с битовыми полями опкода/аргументов) и записывает две копии: текстовый дамп `build/code/byte_code/byte_gen.bin` и бинарник `build/code/bin_gen.bin`.

### `vm` — стековая виртуальная машина (SPU)

`build/code/bin_gen.bin` → исполнение

Стековая машина с 5000 слов кода, 5000 слов RAM, 16 регистров (используются: `OX, AX..GX, BP, RX`). Команды:

- арифметика: `ADD SUB MUL DIV POW SQRT`
- сравнения: `LT GT LE GE EQ NE LAND LOR`
- переходы: `JMP JA JB JAE JBE JE JNE JZ JNZ CALL RET`
- ввод-вывод: `IN OUT OUTC HLT`
- стек: `PUSH POP`

Каждая команда — одно слово с битовыми полями:

| Биты | Поле | Смысл |
|---|---|---|
| 0..7 | opcode | номер команды |
| 8 | jmp | 1 = переход (аргумент — адрес) |
| 16..19 | n_args_stk | сколько операндов со стека (0/1/2) |
| 20 | ram | 1 = адрес из RAM |
| 24..27 | n_args | числовой аргумент (для PUSH/POP) |
| 28..31 | reg_args | регистровый аргумент (для PUSH/POP) |

---

## Формат `savefile.txt`

Промежуточный файл между `ast_builder` и `code_generator` — текстовый, S-выражение:

```
ASTSAVE 1

VARS <count>
<name> <slot> <func_id> <use_count> <decl_line> <decl_col>
...

FUNCS <count>
<name> <arg_count> <decl_line> <decl_col>
...

(<type> <atom_kind> <value> <left> <right> <next>)
```

`<left>`, `<right>`, `<next>` — снова узел или `#` (NULL). Пример строки дерева:

```
(11 2 main # (8 0 0 (7 2 n # # (10 2 n # # (9 0 0 (12 2 fib (2 2 n # # #) # #) # #))) # #) ...........)
```

---

## Логирование и дамп

Для визуализации AST используется:

```c
TreeDump(&tree, "message", NO_VIEW);
```

> [!NOTE]
> Флаги `NO_VIEW` / `YES_VIEW` управляют открытием окна просмотра через Graphviz.
> Логи и дампы сохраняются в `build/logs/logg.htm` (HTML — удобно смотреть в браузере).

Для отладки лексера можно включить печать токенов:

```c
TokenizeCode(&tc, src, len);
TokenizedCodePrint(&tc, stderr);   // по флагу SPY_DEBUG_TOKENS
```

Пример дампа AST:

картинка

---

## Верификатор

Перед кодогенерацией AST и таблицы проверяются отдельным проходом (`verify.c`):

- `FuncTable`: `main` первая, `arg_count == 0`, нет дубликатов, `count == число TYPE_FUNC в AST`
- `VarTable`: `name != NULL`, `slot ∈ [0, 5000)`, `func_id ∈ [0, ft->count)`, нет дубликатов `(name, func_id)`
- AST: для каждого `TYPE_*` — валидный `atom.kind`, наличие обязательных детей, валидный `op_code`, `lhs == TYPE_VAR` у `ASSIGN`, объявленность переменных, совпадение `argc == entry->arg_count` у `CALL`, отсутствие `FUNC` внутри функции

Лимиты: `slots ≤ 5000`, глубина ≤ 10000, длина `next`-цепочки ≤ 100000, ошибок ≤ 100 (иначе стоп).

Верификатор **накапливает** ошибки (не abort на первой), **никогда не отключается** (`DEBUG_ON` не влияет) и работает **до** кодогенерации — так что кодоген получает заведомо корректный AST.

> [!NOTE]
> Верификатор не ловит «использование до объявления» — `int x = x;` проходит проверку. Это структурная, а не семантическая верификация; парсер уже предупреждает о `VarTableUse` для необъявленных.

---

## Сборка

```bat
build_all.bat
```

Собирает 4 бинаря в `bin/`:

| Бинарь | Что делает |
|---|---|
| `ast_builder.exe` | `code.txt` → `build/savefile_<name>.txt` |
| `code_generator.exe` | `build/savefile_<name>.txt` → `build/code/<name>.asm` |
| `assembler.exe` | `build/code/<name>.asm` → `build/code/bin_<name>.bin` |
| `vm.exe` | исполняет `build/code/bin_<name>.bin` |

Требуется:

- **GCC** (MinGW на Windows, `-std=c11`)
- **Graphviz** (`dot.exe`) — для дампов AST. Путь настраивается в макросе `GRAPHVIZ_DOT_PATH` (`tree.h`)

Пример ручной сборки одного из бинарей:

```bat
gcc -std=c11 -Wall -Wextra -Ibase -Ishared -Ifrontend ^
    base\base.c shared\atom.c ^
    frontend\tokenizer.c frontend\tree.c frontend\symtab.c ^
    frontend\functab.c frontend\parser.c frontend\save_tree.c ^
    ast_builder\ast_builder.c ^
    -o bin\ast_builder.exe
```

---

## Запуск

```bat
run_all.bat code
```

Последовательно выполняет 4 шага:

```
=== Step 1/4: code.txt -> build\savefile.txt ===
=== Step 2/4: build\savefile.txt -> build\code\gen.asm ===
=== Step 3/4: build\code\gen.asm -> build\code\bin_gen.bin ===
=== Step 4/4: run build\code\bin_gen.asm.bin ===
```

`code` — имя файла без расширения (`code.txt` должен лежать в корне проекта).

---

## Пример работы

Исходник `fib.txt`:

```c
func main() {
    int n;
    input n;
    print(fib(n));
}

func fib(n) {
    if (n <= 2) {
        return 1;
    }
    return fib(n - 1) + fib(n - 2);
}
```

Запуск:

```
$ bin\ast_builder.exe fib
ok

$ bin\code_generator.exe fib
generated build/code/fib.asm
ok

$ bin\assembler.exe fib.asm
ok

$ bin\vm.exe bin_fib.asm.bin
10
55
ok
```

Сгенерированный ассемблер `build/code/fib.asm` (фрагмент):

```
push 0
pop BP
push BP
call main
hlt

:main
pop [BP+0]
push BP
push [BP+0]
in
pop [BP+0]
...
```

---

## Необходимое ПО

1. **GCC** (MinGW для Windows) — компиляция
2. **Graphviz** — визуализация AST (`.dot` → `.png`)

---

## Авторские права

© 2026 [yaroslonix-gif](https://github.com/yaroslonix-gif)