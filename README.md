# TaffyCC 编译原理课程设计报告

> **项目名称**：TaffyCC — 一个基于 LLVM 的类 C 语言编译器  
> **开发语言**：C++20  
> **目标平台**：Linux x86-64  
> **后端框架**：LLVM 14  
> **构建系统**：CMake 3.22+  

---

## 目录

1. [编译原理基础](#1-编译原理基础)
   - 1.1 [词法分析的形式化基础](#11-词法分析的形式化基础)
   - 1.2 [语法分析的形式化基础](#12-语法分析的形式化基础)
2. [TaffyCC：C99 子集编译器](#2-taffycc一个-c99-子集编译器)
   - 2.1 [已实现的功能清单](#21-已实现的功能清单)
   - 2.2 [核心特色一：嵌套块级作用域](#22-核心特色一嵌套块级作用域)
   - 2.3 [核心特色二：结构体与后缀表达式](#23-核心特色二结构体与后缀表达式)
   - 2.4 [尚未实现](#24-尚未实现未来扩展方向)
   - 2.5 [开发与运行环境](#25-开发与运行环境)
3. [系统架构](#3-系统架构)
4. [词法分析实现](#4-词法分析实现)
5. [语法分析实现](#5-语法分析实现)
6. [抽象语法树](#6-抽象语法树)
7. [LLVM 代码生成](#7-llvm-代码生成)
   - 7.1 [LLVM 基础](#71-llvm-基础)
   - 7.2 [代码生成器架构](#72-代码生成器架构)
   - 7.3 [案例一：二元表达式 → IR](#73-案例一二元表达式--ir)
   - 7.4 [案例二：for 循环 → IR](#74-案例二for-循环--ir)
   - 7.5 [编译流水线](#75-编译流水线)
   - 7.6 [内建 I/O：putchar 与 getchar](#76-内建-ioputchar-与-getchar)
8. [LLVM 代码优化](#8-llvm-代码优化)
   - 8.1 [LLVM Pass 管线](#81-llvm-pass-管线)
   - 8.2 [关键优化 Pass 详解](#82-关键优化-pass-详解)
   - 8.3 [优化效果示例](#83-优化效果示例)
9. [测试与验证](#9-测试与验证)
10. [总结与展望](#10-总结与展望)

---

## 1. 编译原理基础

### 1.1 词法分析的形式化基础

#### 1.1.1 正规式（Regular Expression）与正规集

词法分析的任务是将源代码字符流转换为 Token 流。从形式语言理论的角度，**Token 的模式可以用正规式描述，每种 Token 对应的字符串集合构成一个正规集**。

TaffyCC 中每种 Token 的正规式定义如下：

**（1）关键字**

关键字是固定的保留字，其正规式直接写为字符串本身，加单词边界 `\b` 确保不与标识符混淆：

| Token | 正规式 | 正规集 |
|-------|--------|--------|
| `KwInt` | `int\b` | $\{\texttt{"int"}\}$ |
| `KwFloat` | `float\b` | $\{\texttt{"float"}\}$ |
| `KwChar` | `char\b` | $\{\texttt{"char"}\}$ |
| `KwVoid` | `void\b` | $\{\texttt{"void"}\}$ |
| `KwIf` | `if\b` | $\{\texttt{"if"}\}$ |
| `KwElse` | `else\b` | $\{\texttt{"else"}\}$ |
| `KwFor` | `for\b` | $\{\texttt{"for"}\}$ |
| `KwWhile` | `while\b` | $\{\texttt{"while"}\}$ |
| `KwReturn` | `return\b` | $\{\texttt{"return"}\}$ |
| `KwBreak` | `break\b` | $\{\texttt{"break"}\}$ |
| `KwContinue` | `continue\b` | $\{\texttt{"continue"}\}$ |
| `KwPutchar` | `putchar\b` | $\{\texttt{"putchar"}\}$ |
| `KwGetchar` | `getchar\b` | $\{\texttt{"getchar"}\}$ |
| `KwStruct` | `struct\b` | $\{\texttt{"struct"}\}$ |

**（2）运算符**

双字符运算符的正规式直接写出两个字符（注意 `|` 和 `*` 等正则元字符需转义）：

| Token | 正规式 | 正规集 |
|-------|--------|--------|
| `Eq` | `==` | $\{\texttt{"=="}\}$ |
| `Neq` | `!=` | $\{\texttt{"!="}\}$ |
| `Le` | `<=` | $\{\texttt{"<="}\}$ |
| `Ge` | `>=` | $\{\texttt{">="}\}$ |
| `And` | `&&` | $\{\texttt{"\&\&"}\}$ |
| `Or` | `\|\|` | $\{\texttt{"\|\|"}\}$ |

单字符运算符的正规式为其字符本身的转义形式：

| Token | 正规式 | Token | 正规式 |
|-------|--------|-------|--------|
| `Assign` | `=` | `Plus` | `\+` |
| `Minus` | `-` | `Star` | `\*` |
| `Slash` | `/` | `Percent` | `%` |
| `Lt` | `<` | `Gt` | `>` |
| `Not` | `!` |

**（3）字面量（常量）**

| Token | 正规式 | 正规集 |
|-------|--------|--------|
| `IntLiteral` | `[0-9]+` | $\{d^n \mid n \geq 1, d \in \{0,\dots,9\}\}$ |
| `FloatLiteral` | `[0-9]+\.[0-9]+` | $\{d^m . d^n \mid m,n \geq 1, d \in \{0,\dots,9\}\}$ |
| `CharLiteral` | `'([^'\\] \| \\.)'` | $\{\texttt{'c'} \mid c \in \Sigma \setminus \{\texttt{'},\texttt{\textbackslash}\}\} \cup \{\texttt{'\textbackslash x'} \mid x \in \{n,t,r,\textbackslash,'\}\}$ |
| `StringLiteral` | `"([^"\\]\|\\.)*"` | $\{\texttt{"} \cdot s \cdot \texttt{"} \mid s \in (\Sigma \setminus \{\texttt{"},\texttt{\textbackslash}\} \cup \{\texttt{\textbackslash}x \mid x \in \{n,t,r,\textbackslash,"\}\})^*\}$ |

**（4）标识符**

| Token | 正规式 | 正规集 |
|-------|--------|--------|
| `Identifier` | `[a-zA-Z_][a-zA-Z0-9_]*` | $\{L \cdot (L \mid D)^* \mid L \in \{a,\dots,z,A,\dots,Z,\_\}, D \in \{0,\dots,9\}\}$ |

**（5）分隔符**

| Token | 正规式 | Token | 正规式 |
|-------|--------|-------|--------|
| `Semicolon` | `;` | `Comma` | `,` |
| `LParen` | `\(` | `RParen` | `\)` |
| `LBrace` | `\{` | `RBrace` | `\}` |
| `LBracket` | `\[` | `RBracket` | `\]` |
| `Dot` | `\.` | | |

**（6）空白与注释（跳过，不产生 Token）**

| 类别 | 正规式 |
|------|--------|
| 空白字符 | `[ \t\n\r]+` |
| 单行注释 | `//[^\n]*` |
| 预处理指令 | `#[^\n]*` |

#### 1.1.2 从正规式到有限自动机

根据形式语言理论，**任何正规式都可以构造等价的非确定有限自动机（NFA），进而通过子集构造法确定化为 DFA**。在实际实现中，TaffyCC 使用 C++ 标准库的 `std::regex` 引擎，它内部通过 DFA 或回溯 NFA 实现了正规式的匹配。

词法分析器的核心循环等价于一个**最大匹配（Longest Match）**的 DFA 模拟过程：

```
while 未到达输入末尾:
    1. 跳过空白/注释（匹配优先）
    2. 从剩余输入起始位置尝试所有 Token 正规式
    3. 选择第一个匹配成功的模式（优先级从高到低）
    4. 消耗匹配的字符串，产生 Token
```

**正规式优先级（关键设计）**：由于正规式之间可能存在交集（如 `int` 同时匹配关键字 `int\b` 和标识符 `[a-zA-Z_][a-zA-Z0-9_]*`），必须按以下优先级排列：

1. **关键字 > 标识符**：确保 `int`、`struct` 被识别为关键字而非 `Identifier`
2. **双字符运算符 > 单字符运算符**：确保 `==` 不被拆成两个 `Assign`
3. **字符串 > 其他字面量**：确保 `"hello"` 不被拆为单个字符 Error Token
4. **浮点数 > 整数**：确保 `3.14` 不被拆为 `IntLiteral(3)` + `.` + `IntLiteral(14)`

### 1.2 语法分析的形式化基础

#### 1.2.1 上下文无关文法（CFG）

TaffyCC 的语法使用**上下文无关文法（Context-Free Grammar, CFG）**描述。形式化定义为一个四元组 $G = (V_N, V_T, P, S)$：

- **$V_N$（非终结符集合）**：`Program`, `TopLevel`, `FuncDecl`, `Stmt`, `Expr`, `AddExpr`, `MulExpr`, `PrimaryExpr` 等
- **$V_T$（终结符集合）**：词法分析器产生的 43 种 Token
- **$P$（产生式集合）**：共 47 条文法产生式（详见 §1.2.4）
- **$S$（开始符号）**：`Program`

#### 1.2.2 LL(1) 文法的判定

TaffyCC 的语法设计为 **LL(1) 文法**："从左向右扫描（Left-to-right），使用最左推导（Leftmost derivation），每次只需前瞻 1 个 Token（1 lookahead）即可唯一确定使用哪条产生式"。

**LL(1) 的三个判定条件**：

对于任意非终结符 $A$，设其所有候选产生式为 $A \to \alpha_1 \mid \alpha_2 \mid \dots \mid \alpha_n$：

1. **FIRST 集不相交**：$\text{FIRST}(\alpha_i) \cap \text{FIRST}(\alpha_j) = \emptyset \quad (i \neq j)$
2. **ε 候选唯一**：若存在 $\alpha_k \Rightarrow^* \varepsilon$，则 $\text{FIRST}(\alpha_k) \cap \text{FOLLOW}(A) = \emptyset$
3. **至多一个 ε 候选**

以 TaffyCC 中关键的 **TopLevelTail** 产生式为例验证 LL(1) 条件：

```
TopLevelTail → ( Params ) Block         (产生式 α₁)
             | VarInit MoreVarDef ;      (产生式 α₂)
```

- $\text{FIRST}(\alpha_1) = \{\ \texttt{(}\ \}$
- $\text{FIRST}(\alpha_2) = \{\ \texttt{=},\ \texttt{,},\ \texttt{;}\ \}$
- $\text{FIRST}(\alpha_1) \cap \text{FIRST}(\alpha_2) = \emptyset$ ✓

再以 **PrimaryExpr** 产生式为例：

```
PrimaryExpr → id PrimaryTail            (α₁)
            | putchar ( Expr )          (α₂)
            | getchar ( )               (α₃)
            | IntLiteral                (α₄)
            | FloatLiteral              (α₅)
            | CharLiteral               (α₆)
            | ( Expr )                  (α₇)
```

- $\text{FIRST}(\alpha_1) = \{\ \texttt{id}\ \}$
- $\text{FIRST}(\alpha_2) = \{\ \texttt{putchar}\ \}$
- $\text{FIRST}(\alpha_3) = \{\ \texttt{getchar}\ \}$
- $\text{FIRST}(\alpha_4) = \{\ \texttt{IntLiteral}\ \}$
- $\text{FIRST}(\alpha_5) = \{\ \texttt{FloatLiteral}\ \}$
- $\text{FIRST}(\alpha_6) = \{\ \texttt{CharLiteral}\ \}$
- $\text{FIRST}(\alpha_7) = \{\ \texttt{(}\ \}$

所有 FIRST 集两两不相交 ✓

#### 1.2.3 递归下降分析法

TaffyCC 使用 **递归下降（Recursive Descent）** 分析法，这是 LL(1) 文法最直接的实现方式：

- 每个非终结符对应一个解析函数（如 `parseExpression()`, `parseStatement()`）
- 函数内部根据当前 Token（前瞻 1 个）选择产生式
- 终结符通过 `match()` 消费；非终结符通过递归调用对应的解析函数

**左递归消除**是递归下降的关键前提。考虑标准的表达式文法：

```
E → E + T | E - T | T          ← 左递归！
```

若直接递归下降实现 `parseE()`，第一步调用 `parseE()` 将导致无限递归。必须改写为等价的**右递归**形式：

```
E  → T E'
E' → + T E' | - T E' | ε
```

在 TaffyCC 中，表达式解析的每一层都采用这种改写，并将 `E'` 的递归实现为 `while` 循环：

```
AddExpr → MulExpr AddTail
AddTail → + MulExpr AddTail  |  - MulExpr AddTail  |  ε
```

```cpp
auto left = parseMulExpr();              // 解析 T
while (match('+') || match('-')) {       // E' → + T E' | - T E' | ε
    auto right = parseMulExpr();
    left = makeBinary(op, left, right);  // 左结合
}
```

#### 1.2.4 完整文法产生式（BNF）

以下是 TaffyCC 的完整 BNF 文法，按优先级和语义分组。终结符用**粗体**或字面量表示，非终结符使用驼峰命名。

```
/* ========== 程序结构 ========== */
Program       → TopLevelList
TopLevelList  → TopLevel TopLevelList | ε
TopLevel      → FuncDecl
              | GlobalVarDecl
              | StructDecl
StructDecl    → struct id { StructFieldList } ;   /* 结构体定义 */
TopLevelTail  → ( Params ) Block              /* 函数定义 */
              | VarInit MoreVarDef ;           /* 全局变量声明 */

/* ========== 类型 ========== */
Type → int | float | char | void | struct id

/* ========== 结构体 ========== */
StructFieldList → StructField StructFieldList | ε
StructField     → Type [*] id [ArraySize] ;
ArraySize       → [ IntLiteral ] | ε

/* ========== 参数列表 ========== */
Params     → ParamList | ε
ParamList  → Param MoreParam
MoreParam  → , Param MoreParam | ε
Param      → Type id

/* ========== 语句块 ========== */
Block    → { StmtList }
StmtList → Stmt StmtList | ε

/* ========== 语句 ========== */
Stmt → DeclStmt | IfStmt | ForStmt | WhileStmt
     | ReturnStmt | BreakStmt | ContinueStmt
     | Block | ExprStmt

/* --- 变量声明 --- */
DeclStmt    → Type VarDefList ;
VarDefList  → VarDef MoreVarDef
VarDef      → id VarInit
VarInit     → = Expr | ε
MoreVarDef  → , VarDef MoreVarDef | ε

/* --- if 语句 --- */
IfStmt   → if ( Expr ) Stmt ElsePart
ElsePart → else Stmt | ε

/* --- for 循环 --- */
ForStmt  → for ( ForInit ForCond ForIter ) Stmt
ForInit  → DeclStmt | ExprStmt | ;
ForCond  → Expr ; | ;
ForIter  → Expr | ε

/* --- while 循环 --- */
WhileStmt → while ( Expr ) Stmt

/* --- 跳转语句 --- */
ReturnStmt   → return Expr ; | return ;
BreakStmt    → break ;
ContinueStmt → continue ;

/* ========== 表达式（按优先级从低到高，共 7 层） ========== */

/* 第 0 层：赋值（最低优先级，右结合） */
Expr       → OrExpr AssignTail
AssignTail → = Expr | ε

/* 第 1 层：逻辑或 */
OrExpr   → AndExpr OrTail
OrTail   → || AndExpr OrTail | ε

/* 第 2 层：逻辑与 */
AndExpr   → EqExpr AndTail
AndTail   → && EqExpr AndTail | ε

/* 第 3 层：相等比较 */
EqExpr   → RelExpr EqTail
EqTail   → == RelExpr EqTail | != RelExpr EqTail | ε

/* 第 4 层：关系比较 */
RelExpr  → AddExpr RelTail
RelTail  → < AddExpr RelTail  |  > AddExpr RelTail
         | <= AddExpr RelTail | >= AddExpr RelTail | ε

/* 第 5 层：加减 */
AddExpr  → MulExpr AddTail
AddTail  → + MulExpr AddTail | - MulExpr AddTail | ε

/* 第 6 层：乘除模 */
MulExpr  → UnaryExpr MulTail
MulTail  → * UnaryExpr MulTail | / UnaryExpr MulTail | % UnaryExpr MulTail | ε

/* 第 7 层：一元 */
UnaryExpr → ! UnaryExpr | - UnaryExpr | PrimaryExpr

/* 第 8 层：基本表达式（最高优先级） */
PrimaryExpr → id PostfixChain
            | putchar ( Expr )
            | getchar ( )
            | IntLiteral | FloatLiteral | CharLiteral | StringLiteral
            | ( Expr )
            | { InitList }
PostfixChain → PostfixOp PostfixChain | ε
PostfixOp    → [ Expr ]               /* 数组下标 */
             | . id                   /* 成员访问 */
             | ( Args )               /* 函数调用 */
             | ++                     /* 后缀自增 */
InitList     → Expr MoreInitValues | ε
MoreInitValues → , Expr MoreInitValues | ε

/* ========== 函数参数 ========== */
Args → Expr MoreArgs
MoreArgs → , Expr MoreArgs | ε
```

#### 1.2.5 表达式优先级链

上述文法的核心设计是**通过非终结符的嵌套层次编码运算符优先级**。从 `PrimaryExpr`（最内层/最高优先级）到 `Expr`（最外层/最低优先级），形成一条确定的推导路径：

```mermaid
graph TD
    Expr["Expr (赋值 =)"] --> OrExpr["OrExpr (逻辑或 ||)"]
    OrExpr --> AndExpr["AndExpr (逻辑与 &&)"]
    AndExpr --> EqExpr["EqExpr (相等 == !=)"]
    EqExpr --> RelExpr["RelExpr (关系 < > <= >=)"]
    RelExpr --> AddExpr["AddExpr (加减 + -)"]
    AddExpr --> MulExpr["MulExpr (乘除模 * / %)"]
    MulExpr --> UnaryExpr["UnaryExpr (一元 ! -)"]
    UnaryExpr --> PrimaryExpr["PrimaryExpr (字面量/变量/调用/括号)"]
```

每一层的左递归已通过引入 Tail 非终结符消除，保证了 LL(1) 特性。同时，循环实现方式确保了**同级运算符的左结合性**（如 `a - b - c` 被解析为 `(a - b) - c`），而赋值运算符通过递归调用 `parseExpression()` 实现**右结合性**（`a = b = 5` 解析为 `a = (b = 5)`）。

---

## 2. TaffyCC：一个 C99 子集编译器

TaffyCC 并非实现完整的 C99 标准，而是选取了一个**精心设计的子集**——在保持语言核心表达力的前提下，确保编译器每个阶段都可以从编译原理层面清晰解释。

### 2.1 已实现的功能清单

#### 2.1.1 类型系统

| 类型 | 对应 C99 类型 | LLVM IR 映射 | 说明 |
|------|-------------|-------------|------|
| `int` | `int`（32 位有符号整数） | `i32` | 默认整数类型 |
| `float` | `float`（IEEE 754 单精度） | `float` | 浮点运算 |
| `char` | `char`（8 位） | `i8` | 支持转义 `\n \t \r \\ \'` |
| `void` | `void` | `void` | 无返回值函数 |
| `struct` | `struct`（C 风格结构体） | `[N x i8]` 字节数组 | 支持多字段、嵌套初始化、成员访问 |

结构体类型以 `[N x i8]` 字节数组形式分配（N = 各字段大小之和），通过 GEP 计算字节偏移实现成员访问。支持指针字段（8 字节）和数组字段的嵌套初始化。

#### 2.1.2 运算符（含优先级与结合性）

TaffyCC 完整实现了 C 语言的运算符优先级体系（从低到高共 8 层）：

| 层级 | 运算符 | 结合性 | 说明 |
|------|--------|--------|------|
| 1 | `=` | 右结合 | 赋值 |
| 2 | `\|\|` | 左结合 | 逻辑或（当前为非短路求值） |
| 3 | `&&` | 左结合 | 逻辑与（当前为非短路求值） |
| 4 | `==` `!=` | 左结合 | 相等/不等比较 |
| 5 | `<` `>` `<=` `>=` | 左结合 | 关系比较 |
| 6 | `+` `-` | 左结合 | 加减 |
| 7 | `*` `/` `%` | 左结合 | 乘除模 |
| 8 | `!` `-`（一元） | 右结合 | 逻辑非、算术取负 |
| 9 | `++`（后缀） | — | 后缀自增，等价于 `x = x + 1` |

赋值运算符的**右结合性**通过 `parseExpression()` 自递归实现，其他运算符的左结合性通过 while 循环累加实现（详见 §1.2.3）。后缀 `++` 通过 `parsePostfix()` 前瞻检查两个连续 `+` Token 实现，语义上转换为 `AssignExpr`。

#### 2.1.3 语句

| 语句类别 | 语法形式 | 实现状态 |
|----------|---------|---------|
| **复合语句** | `{ ... }` | ✅ 支持嵌套，每个 `{}` 引入新作用域 |
| **变量声明** | `Type name;` 或 `Type name = expr;` | ✅ 支持逗号分隔多变量声明，支持 struct 类型 |
| **结构体变量** | `struct S v = {val1, val2, ...};` | ✅ 支持嵌套初始化列表 |
| **赋值** | `lvalue = expr;` | ✅ 左值限定为已有标识符 |
| **if** | `if (cond) stmt` 或 `if (cond) stmt else stmt` | ✅ 支持嵌套和 else-if 链 |
| **for** | `for (init; cond; iter) stmt` | ✅ 三种子句均可省略 |
| **while** | `while (cond) stmt` | ✅ |
| **return** | `return expr;` 或 `return;` | ✅ 无返回值函数隐式插入 `ret void` |
| **break** | `break;` | ✅ 跳出最内层 for/while |
| **continue** | `continue;` | ✅ 跳到最内层 for/while 的下一轮 |

#### 2.1.4 函数

| 特性 | 说明 |
|------|------|
| 多参数 | `Type name(Type p1, Type p2, ...)` |
| 递归调用 | ✅ 通过两遍翻译（预声明 + 函数体）支持 |
| 前向引用 | ✅ 函数可调用定义在后面的函数 |
| 参数遮蔽全局变量 | ✅ 函数参数可遮蔽同名全局变量 |
| 内建函数 | `putchar(expr)` 输出字符、`getchar()` 读取字符 |
| 外部函数 | `printf(fmt, ...)` 通过 libc 链接（同 putchar 机制） |

#### 2.1.5 字面量

| 字面量 | 示例 | 说明 |
|--------|------|------|
| 整数字面量 | `0`, `42`, `999` | 十进制 |
| 浮点数字面量 | `3.14`, `0.5` | 必须有小数点 |
| 字符字面量 | `'A'`, `'\n'`, `'\\'` | 支持 5 种转义序列 |
| 字符串字面量 | `"hello"`, `"%d\n"` | 支持转义序列，映射为 LLVM 全局常量 |

#### 2.1.6 预处理与注释

| 类别 | 支持情况 |
|------|---------|
| `//` 单行注释 | ✅ 自动跳过 |
| `#include`, `#define` 等预处理指令 | ✅ 自动跳过整行（不展开） |

### 2.2 核心特色一：嵌套块级作用域

TaffyCC 的**作用域实现**是相比同类课程项目的显著特色。它不仅支持函数级作用域，还完整实现了 C 标准要求的嵌套块级作用域与变量遮蔽（Variable Shadowing）。

#### 2.2.1 设计动机

C 语言中，每对 `{}` 都引入一个新的作用域。在 `main()` 中可以定义变量 `x`，在 `main()` 的某个 `if` 分支中又可以定义同名变量 `x`——内层 `x` 遮蔽外层 `x`，离开内层 `{}` 后外层 `x` 的值不受影响。`for (int i = 0; ...)` 中的 `i` 也只在此循环内可见。

#### 2.2.2 数据结构：作用域栈

```cpp
// 每个作用域是一个独立的符号表（string → alloca）
std::vector<std::map<std::string, llvm::AllocaInst*>> scopes;

void pushScope() { scopes.emplace_back(); }    // 进入新作用域
void popScope()  { scopes.pop_back(); }         // 离开当前作用域

// 变量添加到最内层（栈顶）作用域
void addVar(name, alloca) { scopes.back()[name] = alloca; }

// 从栈顶向栈底查找——自然实现"内层遮蔽外层"
llvm::AllocaInst* lookupVar(name) {
    for (auto it = scopes.rbegin(); it != scopes.rend(); ++it)
        if (auto found = it->find(name); found != it->end())
            return found->second;
    return nullptr;  // 查不到 → 回退到全局变量
}
```

#### 2.2.3 作用域的 push/pop 时机

| AST 节点 | pushScope | popScope | 效果 |
|----------|-----------|----------|------|
| `FuncDecl` | 函数入口 | 下次 `FuncDecl` 时 `scopes.clear()` | 函数参数在此作用域 |
| `BlockStmt` | 进入 `{` | 退出 `}` | 块内变量离开后销毁 |
| `ForStmt` | init 之前 | 循环完全结束后 | `for(int i=...;...)` 的 `i` 只在循环内可见 |

#### 2.2.4 实际效果验证

测试程序 `test_complex.c` 中的验证代码：

```c
int sum3 = 0;
for (int i = 1; i < 6; i = i + 1)
    sum3 = sum3 + i;                // sum3 = 15
{   int sum3 = 999;                 // 内层 sum3 遮蔽外层
    sum3 = sum3 + 1; }             // 内层变为 1000，但外层的 sum3 不变
if (sum3 == 15) putchar('4');      // ✓ 外层 sum3 仍为 15
// i 此时不可见（已随 for 作用域弹出）
```

### 2.3 核心特色二：结构体与后缀表达式

TaffyCC 支持 C 风格的结构体定义、初始化及成员访问，通过 **字节级布局计算 + GEP 偏移寻址** 实现。

#### 2.3.1 结构体定义与布局

```c
struct student {
    char *name;      // offset 0, size 8 (x86-64 指针)
    int num;         // offset 8, size 4
    int age;         // offset 12, size 4
    int score[5];    // offset 16, size 20
};
```

解析时记录每个字段的字节偏移和大小，总大小为各字段之和（上例中 36 字节）。结构体变量在 LLVM 中分配为 `[N x i8]` 字节数组，通过 `CreateGEP` 按字节偏移寻址每个字段。

#### 2.3.2 后缀表达式链

成员访问 (`.`) 和数组下标 (`[]`) 作为后缀运算符（Postfix Operator），与函数调用统一在 `parsePostfix()` 中处理：

```
Li.score[i]  →  SubscriptExpr(MemberExpr(Variable("Li"), "score"), Variable("i"))
```

代码生成时，`MemberExpr` 通过 GEP 定位到字段起始偏移并返回指针，`SubscriptExpr` 在此基础上再做 GEP 偏移并 load。后缀 `++`（`i++`）通过前瞻检查两个连续 `+` Token 与二元加法区分，语义等价于 `i = i + 1`。

### 2.4 尚未实现（未来扩展方向）

以下 C 语言特性在当前版本中**尚未实现**，作为未来扩展方向：

| 类别 | 未实现特性 |
|------|-----------|
| **聚合类型** | 独立数组声明 `int arr[10]`（仅支持结构体内数组字段）、独立指针声明 `int *p`（仅支持结构体内指针字段） |
| **存储类** | `const`、`static`、`extern` |
| **运算符** | 自减 `--`、复合赋值 `+=` `-=` 等、位运算 `&` `\|` `^` `~` `<<` `>>` |
| **控制流** | `do-while`、`switch-case`、`goto` |
| **函数** | 函数指针、可变参数、前向声明（仅原型） |
| **预处理** | `#include` 语义展开、宏定义 `#define`、条件编译 `#ifdef` |
| **类型系统** | `double`、`long`、`unsigned`、类型检查/类型推断 |
| **调试** | DWARF 调试信息、gdb 源码级调试 |

### 2.5 开发与运行环境

| 组件 | 版本/说明 |
|------|----------|
| 操作系统 | Ubuntu 22.04 LTS |
| C++ 编译器 | GCC 11+（`-std=c++20`） |
| LLVM | 14.x（IR 生成 + Pass 管线优化） |
| 汇编器 | `llc-14`（LLVM IR → AT&T 汇编） |
| 链接器 | `gcc -no-pie`（汇编 → ELF 可执行文件） |
| 标准库链接 | GNU C Library (glibc)，通过 `gcc` 自动链接 |
| 测试框架 | Google Test (gtest) |
| 构建系统 | CMake 3.22+ |

---

## 3. 系统架构

### 3.1 整体流水线

```mermaid
flowchart LR
    A[源文件 .c] --> B[Lexer<br/>词法分析]
    B -->|Token 流| C[Parser<br/>语法分析]
    C -->|AST| D[LLVMCodeGen<br/>代码生成]
    D -->|LLVM IR| E[llc-14<br/>IR → 汇编]
    E -->|.s| F[gcc<br/>汇编 → 可执行文件]
    F --> G[可执行文件]
```

### 3.2 模块划分

```
TaffyCC/
├── include/taffycc/
│   ├── lexer.h      # 词法分析器接口
│   ├── parser.h     # 语法分析器接口
│   ├── ast.h        # AST 节点定义 + Visitor 模式
│   └── codegen.h    # LLVM IR 代码生成器接口
├── src/
│   ├── main.cpp             # 主入口：编排流水线
│   ├── lexer/lexer.cpp      # 词法分析器实现
│   ├── parser/parser.cpp    # 递归下降解析器实现
│   └── codegen/codegen.cpp  # LLVM IR 代码生成实现
├── tests/
│   ├── test_lexer.cpp       # 词法分析单元测试 (7 个)
│   ├── test_parser.cpp      # 语法分析单元测试 (83 个)
│   └── samples/             # 测试用例源文件
└── CMakeLists.txt
```

### 3.3 构建系统

```cmake
# 三个静态库
taffycc_lexer   → 词法分析
taffycc_parser  → 语法分析（依赖 lexer）
taffycc_codegen → LLVM IR 生成（依赖 LLVM）

# 一个可执行文件
TaffyCC → 链接 parser + codegen + LLVM

# 两个测试可执行文件
test_lexer  → 链接 lexer + GTest
test_parser → 链接 parser + GTest
```

---

## 4. 词法分析实现

### 4.1 设计思路

词法分析器采用**正则表达式匹配 + 优先级驱动**的设计。每次从源代码剩余部分的起始位置尝试所有正则模式，选择**第一个匹配成功且优先级最高**的模式，消耗匹配字符串并产生 Token。

### 4.2 Token 定义

```cpp
enum class TokenKind {
    // 关键字 (14个)
    KwInt, KwFloat, KwChar, KwVoid,
    KwIf, KwElse, KwFor, KwWhile,
    KwReturn, KwBreak, KwContinue,
    KwPutchar, KwGetchar, KwStruct,

    // 运算符 (15个)
    Eq, Neq, Le, Ge, And, Or,
    Assign, Plus, Minus, Star, Slash, Percent,
    Lt, Gt, Not,

    // 分隔符 (9个)
    Semicolon, Comma, LParen, RParen, LBrace, RBrace,
    LBracket, RBracket, Dot,

    // 字面量 (4个)
    FloatLiteral, IntLiteral, CharLiteral, StringLiteral,

    // 其他
    Identifier, EndOfFile, Error
};
```

Token 值使用 `std::variant` 存储，支持 6 种类型：
- `std::monostate` — 关键字/运算符/分隔符（无附加数据）
- `std::string` — 标识符名、字符串字面量（已处理转义）
- `int` — 整数字面量
- `float` — 浮点数字面量
- `char` — 字符字面量（已处理转义）

### 4.3 匹配优先级

正则模式按以下顺序组织，确保**最长匹配 + 优先级**：

```
优先级 1: 跳过规则（空白、注释、预处理指令）
        → [ \t\n\r]+    // 空白
        → //[^\n]*       // 单行注释
        → #[^\n]*        // 预处理指令（#include 等被自动跳过）

优先级 2: 关键字（使用 \b 单词边界避免误匹配）
        → struct\b, int\b, float\b, char\b, void\b, if\b, else\b, ...

优先级 3: 双字符运算符（必须在单字符之前，避免 == 被拆成两个 =）
        → ==  !=  <=  >=  &&  ||

优先级 4: 字面量（字符串必须在其他字面量之前；浮点数在整数之前）
        → "([^"\\]|\\.)*"  (字符串，支持转义)
        → [0-9]+\.[0-9]+   (浮点数)
        → [0-9]+            (整数)
        → '([^'\\]|\\.)'    (字符，支持转义)

优先级 5: 标识符
        → [a-zA-Z_][a-zA-Z0-9_]*

优先级 6: 单字符运算符和分隔符
        → = + - * / % < > ! ; , ( ) { } [ ] .

优先级 7: 错误回退
        → .  (匹配任意单个字符，标记为 Error)
```

### 4.4 字符转义处理

```cpp
char Lexer::parseCharLiteral(const std::string& lexeme) {
    // 输入如 "'a'", "'\n'", "'\\'", "'\''"
    std::string inner = lexeme.substr(1, lexeme.size() - 2);
    if (inner[0] == '\\') {
        switch (inner[1]) {
            case 'n':  return '\n';
            case 't':  return '\t';
            case 'r':  return '\r';
            case '\\': return '\\';
            case '\'': return '\'';
            default:   return inner[1];
        }
    }
    return inner[0];
}
```

### 4.5 核心实现

```cpp
void Lexer::tokenize() {
    while (pos < source_code.size()) {
        // 1. 跳过空白/注释/预处理
        while (auto skipLen = trySkipLength())
            pos += skipLen;

        // 2. 尝试匹配 Token
        auto [lexeme, kind] = tryToken();
        if (lexeme.empty()) {
            lexeme = source_code.substr(pos, 1);
            kind = TokenKind::Error;
        }

        // 3. 根据 TokenKind 填充语义值
        Token tok;
        tok.kind = kind;
        switch (kind) {
            case TokenKind::Identifier:   tok.value = lexeme; break;
            case TokenKind::IntLiteral:   tok.value = std::stoi(lexeme); break;
            case TokenKind::FloatLiteral: tok.value = std::stof(lexeme); break;
            case TokenKind::CharLiteral:  tok.value = parseCharLiteral(lexeme); break;
            default: tok.value = std::monostate{};
        }
        tokens.push_back(tok);
        pos += lexeme.size();
    }
    tokens.push_back({TokenKind::EndOfFile, std::monostate{}});
}
```

---

## 5. 语法分析实现

### 5.1 设计思路

语法分析器采用**递归下降（Recursive Descent）**方法，严格按照预定义的 LL(1) 文法进行自顶向下解析。每个非终结符对应一个 `parseXxx()` 方法。

### 5.2 文法设计（LL(1) 兼容）

> 完整的 43 条 BNF 产生式见 **[§1.2.4 完整文法产生式](#124-完整文法产生式bnf)**。本节聚焦于实现层面的关键技术决策。

**关键 LL(1) 决策**：以程序顶层为例，`Type id` 后通过前瞻 1 个 Token 区分函数定义和变量声明：
- 看到 `(` → 函数定义
- 看到 `=` `,` `;` → 全局变量

#### 表达式优先级表

TaffyCC 实现 7 层运算符优先级（从高到低），每层对应一个解析函数。左递归消除后的结构见 §1.2.4。

**左递归消除策略**：对于 `E → E op T | T` 形式的左递归，改写为标准右递归形式，实现时转换为 while 循环：
```
E  → T E'
E' → op T E' | ε
```
实现时转换为 while 循环：
```cpp
auto left = parseT();
while (match(op)) {
    auto right = parseT();
    left = makeBinary(op, left, right);  // 左结合
}
```

### 5.3 解析器核心实现

```cpp
class Parser {
    const std::vector<Token>& tokens;
    size_t pos = 0;                       // 当前 Token 指针
    std::vector<std::string> errors;      // 错误收集（不抛异常中止）

    const Token& peek() const;            // 查看当前 Token
    Token advance();                      // 消费当前 Token 并返回
    bool match(TokenKind kind);           // 匹配并消费
    bool check(TokenKind kind) const;     // 前瞻检查
};
```

### 5.4 语句解析的分发机制

```cpp
std::unique_ptr<Stmt> Parser::parseStatement() {
    // 类型关键字开头 → 变量声明
    if (check(KwInt) || check(KwFloat) || check(KwChar)
        || check(KwVoid) || check(KwStruct))
        return parseVarDecl();

    // 标识符 + 下一个是 '=' → 赋值语句（需要前瞻 2 个 Token）
    if (check(Identifier) && tokens[pos+1].kind == Assign)
        return parseAssignStmt();

    // 控制流关键字
    if (match(KwIf))      return parseIfStmt();
    if (match(KwWhile))   return parseWhileStmt();
    if (match(KwFor))     return parseForStmt();
    if (match(KwReturn))  return parseReturnStmt();
    if (match(KwBreak))   return parseBreakStmt();
    if (match(KwContinue))return parseContinueStmt();

    // 其他 → 表达式语句
    return parseExprStmt();
}
```

### 5.5 错误恢复

```cpp
void Parser::synchronize() {
    // 跳过 Token 直到遇到同步点：; 或 }
    while (pos < tokens.size() &&
           tokens[pos].kind != Semicolon &&
           tokens[pos].kind != RBrace &&
           tokens[pos].kind != EndOfFile)
        pos++;
    if (pos < tokens.size() && tokens[pos].kind == Semicolon)
        pos++;   // 跳过分号
    else if (pos < tokens.size() && tokens[pos].kind == RBrace)
        pos++;   // 跳过右花括号，避免死循环
}
```

解析过程中遇到错误不立即终止，而是记录错误信息后调用 `synchronize()` 跳至下一个语句边界，继续解析剩余代码，尽可能多地报告语法错误。

---

## 6. 抽象语法树

### 6.1 节点层次结构

```mermaid
classDiagram
    ASTNode <|-- TopLevel
    ASTNode <|-- Stmt
    ASTNode <|-- Expr

    TopLevel <|-- FuncDecl
    TopLevel <|-- GlobalVarDecl
    TopLevel <|-- StructDecl

    Stmt <|-- BlockStmt
    Stmt <|-- VarDeclStmt
    Stmt <|-- IfStmt
    Stmt <|-- ForStmt
    Stmt <|-- WhileStmt
    Stmt <|-- ReturnStmt
    Stmt <|-- BreakStmt
    Stmt <|-- ContinueStmt
    Stmt <|-- ExprStmt

    Expr <|-- IntLiteral
    Expr <|-- FloatLiteral
    Expr <|-- CharLiteral
    Expr <|-- StringLiteral
    Expr <|-- Variable
    Expr <|-- BinaryExpr
    Expr <|-- UnaryExpr
    Expr <|-- CallExpr
    Expr <|-- AssignExpr
    Expr <|-- SubscriptExpr
    Expr <|-- MemberExpr
    Expr <|-- InitListExpr
```

### 6.2 Visitor 模式

AST 使用经典的 **Visitor 设计模式** 实现操作与数据结构的分离：

```cpp
class ASTVisitor {
public:
    virtual ~ASTVisitor() = default;
    virtual void visit(Program&)       = 0;
    virtual void visit(FuncDecl&)      = 0;
    virtual void visit(GlobalVarDecl&) = 0;
    virtual void visit(BlockStmt&)     = 0;
    virtual void visit(VarDeclStmt&)   = 0;
    virtual void visit(IfStmt&)        = 0;
    virtual void visit(ForStmt&)       = 0;
    // ... 共 26 个 visit 方法
};
```

每个 AST 节点实现 `accept()`：
```cpp
class BinaryExpr final : public Expr {
    BinaryOp op;
    std::unique_ptr<Expr> left, right;
    void accept(ASTVisitor& v) override { v.visit(*this); }
};
```

**优势**：
- 新增操作（如打印 AST、生成 IR、类型检查）无需修改节点类
- 编译器保证所有节点类型都被处理（纯虚函数强制实现）

### 6.3 关键节点示例

**ForStmt** — 最复杂的语句节点，完整支持 C 风格 for 循环的三种子句变体：

```cpp
class ForStmt final : public Stmt {
    std::vector<std::unique_ptr<Stmt>> init;  // VarDeclStmt / ExprStmt / 空
    std::unique_ptr<Expr> cond;               // nullptr → 恒真（无限循环）
    std::unique_ptr<Expr> iter;               // nullptr → 无迭代
    std::unique_ptr<Stmt> body;
};
```

支持的所有 for 循环形式：
- `for (int i=0; i<10; i=i+1) {...}` — 完整形式
- `for (i=0; ; i=i+1) {...}` — 空条件 = 恒真
- `for (;;) {...}` — 无限循环
- `for (int i=0; i<10; ) {...}` — 无迭代表达式

---

## 7. LLVM 代码生成

AST 构建完成后，进入代码生成阶段。TaffyCC 选择 **LLVM** 作为后端——不是直接生成 x86 汇编，而是生成 **LLVM IR（中间表示）**，再由 LLVM 工具链完成 IR → 汇编 → 机器码的转换。

### 7.1 LLVM 基础

#### 7.1.1 什么是 LLVM

LLVM（Low Level Virtual Machine）是一套编译器基础设施，核心设计理念是：

1. **统一的中间表示（LLVM IR）**：所有语言的前端只需将 AST 翻译为 LLVM IR，LLVM 后端负责将 IR 优化并生成任意目标平台的机器码。这使 TaffyCC 天生具备跨平台能力（x86、ARM、RISC-V 等）。
2. **SSA 形式（Static Single Assignment）**：LLVM IR 中的每个虚拟寄存器只被赋值一次，极大简化了数据流分析和优化。
3. **模块化 Pass 管线**：优化和代码生成以 Pass 为单位，可自由组合（详见 §8）。

#### 7.1.2 TaffyCC 使用的 LLVM 核心组件

| 组件 | 类型 | 作用 |
|------|------|------|
| `llvm::LLVMContext` | 全局上下文 | 管理 LLVM 全局状态，所有 IR 对象的核心工厂 |
| `llvm::Module` | 编译单元 | 代表一个 `.ll` 文件，包含函数、全局变量等顶层实体 |
| `llvm::IRBuilder<>` | IR 构造器 | 提供 `CreateAdd()`、`CreateBr()` 等工厂方法，简化 IR 指令创建 |
| `llvm::Function` | 函数 | 包含参数列表、基本块列表 |
| `llvm::BasicBlock` | 基本块 | 无分支的线性指令序列，以跳转指令结尾 |
| `llvm::AllocaInst` | 栈分配 | 在栈帧上分配空间（类似 C 的局部变量） |

```cpp
// TaffyCC 中 LLVM 组件的初始化
LLVMCodeGen::LLVMCodeGen(const std::string& moduleName) {
    ctx     = std::make_unique<llvm::LLVMContext>();
    module  = std::make_unique<llvm::Module>(moduleName, *ctx);
    builder = std::make_unique<llvm::IRBuilder<>>(*ctx);
}
```

#### 7.1.3 LLVM IR 的三种表现形式

LLVM IR 有三种等价形式，TaffyCC 主要涉及前两种：

| 形式 | 说明 | TaffyCC 中的用途 |
|------|------|-----------------|
| **内存表示**（In-Memory） | C++ 对象图（`Value`, `Instruction`, `BasicBlock`...） | `LLVMCodeGen` 通过 `IRBuilder` 构造 |
| **文本表示**（`.ll` 文件） | 人类可读的 SSA 汇编 | `module->print()` 输出，`llc` 编译 |
| **位码表示**（`.bc` 文件） | 紧凑的二进制格式 | LTO 链接时优化（未使用） |

### 7.2 代码生成器架构

```cpp
class LLVMCodeGen final : public ASTVisitor {
    std::unique_ptr<llvm::LLVMContext> ctx;       // LLVM 全局上下文
    std::unique_ptr<llvm::Module>      module;    // 编译单元（.ll 文件的内容）
    std::unique_ptr<llvm::IRBuilder<>> builder;   // IR 指令工厂

    // 符号表：分 scope（局部变量）和 globals（全局变量）
    std::vector<std::map<std::string, llvm::AllocaInst*>> scopes;
    std::map<std::string, llvm::GlobalVariable*> globalVars;

    // break/continue 跳转目标栈
    std::stack<LoopCtx> loopStack;

    // 表达式求值的"最后值"暂存（避免每个 visit 方法都要返回值）
    llvm::Value* lastValue = nullptr;
};
```

**"最后值" 栈的设计理由**：ASTVisitor 接口的 `visit()` 方法返回 `void`——这是 Visitor 模式的限制。为在表达式节点之间传递求值结果，TaffyCC 使用一个单槽暂存器：

```cpp
void setLast(llvm::Value* v) { lastValue = v; }
llvm::Value* popLast() { auto v = lastValue; lastValue = nullptr; return v; }
// 类似于栈机的一条"push/pop"，但只支持单深度
```

### 7.3 案例一：二元表达式 → IR

**这是最核心的表达式翻译逻辑。** 以 `a + b * c` 为例，AST 结构为：

```
BinaryExpr(+)
├── Variable('a')
└── BinaryExpr(*)
    ├── Variable('b')
    └── Variable('c')
```

#### 7.3.1 源代码

```cpp
void LLVMCodeGen::visit(BinaryExpr& b) {
    // 短路求值的逻辑运算符特殊处理（当前为简化非短路版本）
    if (b.op == BinaryOp::And || b.op == BinaryOp::Or) { /* 略 */ return; }

    // Step 1: 递归求值左右子表达式
    b.left->accept(*this);   auto* lhs = popLast();  // 左操作数 → LLVM Value
    b.right->accept(*this);  auto* rhs = popLast();  // 右操作数 → LLVM Value

    // Step 2: 类型提升 —— 解决 char/int/float 混算问题
    // char(i8) 提升到 i32，int 在混入 float 时提升到 float
    if (lhs->getType()->isFloatingPointTy() && rhs->getType()->isIntegerTy())
        rhs = builder->CreateSIToFP(rhs, lhs->getType(), "conv");
    else if (rhs->getType()->isFloatingPointTy() && lhs->getType()->isIntegerTy())
        lhs = builder->CreateSIToFP(lhs, rhs->getType(), "conv");
    else if (lhs->getType()->isIntegerTy() && lhs->getType()->getIntegerBitWidth() < 32)
        lhs = builder->CreateSExt(lhs, int32Ty(), "ext");
    if (rhs->getType()->isIntegerTy() && rhs->getType()->getIntegerBitWidth() < 32)
        rhs = builder->CreateSExt(rhs, int32Ty(), "ext");

    // Step 3: 根据运算符发出 LLVM IR 指令
    bool isFloat = lhs->getType()->isFloatingPointTy();
    switch (b.op) {
        case BinaryOp::Add:
            setLast(isFloat ? builder->CreateFAdd(lhs, rhs, "addtmp")
                            : builder->CreateAdd(lhs, rhs, "addtmp")); break;
        case BinaryOp::Mul:
            setLast(isFloat ? builder->CreateFMul(lhs, rhs, "multmp")
                            : builder->CreateMul(lhs, rhs, "multmp")); break;
        case BinaryOp::Eq:
            setLast(isFloat ? builder->CreateFCmpOEQ(lhs, rhs, "eqtmp")
                            : builder->CreateICmpEQ(lhs, rhs, "eqtmp")); break;
        case BinaryOp::Lt:
            setLast(isFloat ? builder->CreateFCmpOLT(lhs, rhs, "lttmp")
                            : builder->CreateICmpSLT(lhs, rhs, "lttmp")); break;
        // ... Sub / Div / Mod / Neq / Gt / Le / Ge 类似
    }
}
```

#### 7.3.2 生成的 IR

对于 `a + b * c`（假设 `a=1, b=2, c=3`，均为 `int`）：

```llvm
%a      = load i32, i32* %a.addr          ; 加载变量 a → i32
%b      = load i32, i32* %b.addr          ; 加载变量 b → i32
%c      = load i32, i32* %c.addr          ; 加载变量 c → i32
%multmp = mul  i32 %b, %c                 ; b * c = 6
%addtmp = add  i32 %a, %multmp            ; a + (b*c) = 7
```

#### 7.3.3 设计要点分析

**为什么需要类型提升？** C 语言的隐式类型转换规则（usual arithmetic conversions）要求运算前统一操作数类型。例如 `char + int`——`char` 存储为 `i8`，`int` 为 `i32`，直接相加会导致 LLVM 类型错误。TaffyCC 在发出运算指令前插入 `sext`（符号扩展）或 `sitofp`（整数转浮点）解决此问题。

**为什么比较运算符分为整数版和浮点版？** LLVM IR 严格区分整数比较（`icmp`）和浮点比较（`fcmp`），且浮点比较还需指定 NaN 行为（`oeq` = ordered equal）。TaffyCC 根据操作数类型自动选择正确的 LLVM 指令。

### 7.4 案例二：for 循环 → IR

**这是控制流翻译中最复杂的结构。** 以 `for (int i = 0; i < 10; i = i + 1) { body; }` 为例。

#### 7.4.1 源代码

```cpp
void LLVMCodeGen::visit(ForStmt& f) {
    pushScope();  // for 循环作用域（i 仅在此可见）

    auto* func = builder->GetInsertBlock()->getParent();

    // 分配 4 个基本块
    auto* condBB  = llvm::BasicBlock::Create(*ctx, "forcond",  func);
    auto* bodyBB  = llvm::BasicBlock::Create(*ctx, "forbody",  func);
    auto* iterBB  = llvm::BasicBlock::Create(*ctx, "foriter",  func);
    auto* afterBB = llvm::BasicBlock::Create(*ctx, "forafter", func);

    // Step 1: 初始化 (int i = 0)
    for (auto& s : f.init) s->accept(*this);  // 在当前作用域创建 i 的 alloca

    // Step 2: 记录 break/continue 跳转目标
    loopStack.push({iterBB, afterBB});  // continue→iter, break→after

    builder->CreateBr(condBB);  // 跳转到条件判断

    // Step 3: 条件判断 (i < 10)
    builder->SetInsertPoint(condBB);
    if (f.cond) {
        f.cond->accept(*this);
        auto* cv = popLast();
        if (!cv->getType()->isIntegerTy(1))
            cv = builder->CreateICmpNE(cv,
                llvm::ConstantInt::get(cv->getType(), 0), "forcond");
        builder->CreateCondBr(cv, bodyBB, afterBB);  // 条件分支
    } else {
        builder->CreateBr(bodyBB);  // 空条件 → 恒真
    }

    // Step 4: 循环体
    builder->SetInsertPoint(bodyBB);
    f.body->accept(*this);
    if (!builder->GetInsertBlock()->getTerminator())
        builder->CreateBr(iterBB);  // body 结束后跳到迭代

    // Step 5: 迭代 (i = i + 1)
    builder->SetInsertPoint(iterBB);
    if (f.iter) f.iter->accept(*this);
    builder->CreateBr(condBB);  // 回到条件判断

    // Step 6: 循环后
    builder->SetInsertPoint(afterBB);
    loopStack.pop();
    popScope();  // i 的作用域结束
}
```

#### 7.4.2 生成的 IR

```llvm
    ; --- init: int i = 0 ---
    %i.addr = alloca i32                   ; 在栈上分配 i
    store i32 0, i32* %i.addr              ; i = 0
    br label %forcond

forcond:
    %i = load i32, i32* %i.addr            ; 加载 i
    %cmp = icmp slt i32 %i, 10             ; i < 10 → i1
    br i1 %cmp, label %forbody, label %forafter

forbody:
    ; ... 循环体语句 ...
    br label %foriter

foriter:
    %i2 = load i32, i32* %i.addr           ; 加载 i
    %inc = add i32 %i2, 1                   ; i + 1
    store i32 %inc, i32* %i.addr            ; i = i + 1
    br label %forcond

forafter:
    ; ... 后续代码 ...
```

#### 7.4.3 设计要点分析

**为什么用 4 个基本块而不是 3 个？** 许多简单编译器只使用 cond → body → cond 的结构，将迭代逻辑放在 body 块的末尾。这样做的问题是：`continue` 语句需要跳过 body 剩余部分但仍执行迭代——如果没有独立的 `iter` 块，就无法实现正确的 `continue` 语义。TaffyCC 的 4 块设计（cond → body → iter → cond）完全模拟了 C 语言 for 循环的执行模型：

```
init → cond ──false──→ after
         │
        true
         ↓
       body ──continue──→ iter ──→ cond
         │                          ↑
        break ──→ after            │
         │                          │
        (正常结束) ────────────────→┘
```

**`loopStack` 的作用**：在 `visit(BreakStmt)` 中，`builder->CreateBr(loopStack.top().breakBlock)` 直接跳转到 `afterBB`；在 `visit(ContinueStmt)` 中，跳转到 `iterBB`。栈结构意味着嵌套循环中 `break` 总是跳出最内层——与 C 语义一致。

### 7.5 编译流水线

TaffyCC 的完整编译流程将前端输出与 LLVM 工具链串联：

```cpp
// 1. 词法 + 语法
lexer.tokenize();
auto program = parser.parse();

// 2. AST → LLVM IR（内存表示）
LLVMCodeGen cg("taffycc");
cg.generate(*program);

// 3. LLVM IR → 文本文件
std::ofstream ofs("output.ll");
cg.printIR(ofs);

// 4. LLVM IR → 汇编（通过 llc，优化级别由 -O 参数控制，默认 -O2）
std::string cmd = "llc-14 -O" + std::to_string(optLevel) + " output.ll -o output.s";
system(cmd.c_str());

// 5. 汇编 → 可执行文件
system("gcc output.s -o output -no-pie");
```

**命令行用法**：

```
./TaffyCC source.c                  # 默认 -O2 优化
./TaffyCC source.c -O0              # 无优化（调试友好）
./TaffyCC source.c -O3              # 激进优化
./TaffyCC source.c -o myprog -O1    # 自定义输出名 + 基本优化
./TaffyCC source.c -v               # 详细模式（打印 Token 流和 AST）
```

**为什么使用 `-no-pie`？** GCC 默认生成 PIE（Position Independent Executable）需要 `crtbeginS.o` 等启动文件，而 `-no-pie` 生成传统 ELF，避免链接时缺少启动文件的错误。

### 7.6 外部函数：putchar / getchar / printf

TaffyCC 只实现了 `putchar(ch)` 和 `getchar()` 两个 I/O 原语。它们并非在 TaffyCC 内部实现，而是以**外部函数声明**的方式委托给 C 标准库（libc）。

#### 7.6.1 实现原理：外部函数声明

在 LLVM IR 层面，`putchar`、`getchar` 和 `printf` 被声明为 `ExternalLinkage` 函数——即"此函数由外部提供，链接时从 libc 中解析"：

```cpp
void LLVMCodeGen::declareBuiltins() {
    // int putchar(int)
    auto* putTy = llvm::FunctionType::get(int32Ty(), {int32Ty()}, false);
    putcharFunc = module->getOrInsertFunction("putchar", putTy);

    // int getchar()
    auto* getTy = llvm::FunctionType::get(int32Ty(), {}, false);
    getcharFunc = module->getOrInsertFunction("getchar", getTy);

    // int printf(const char*, ...)
    auto* printfTy = llvm::FunctionType::get(int32Ty(),
        {llvm::PointerType::get(charTy(), 0)}, true);
    printfFunc = module->getOrInsertFunction("printf", printfTy);
}
```

生成的 LLVM IR 中体现为：

```llvm
declare i32 @putchar(i32)    ; 外部符号，链接时从 libc 解析
declare i32 @getchar()       ; 外部符号，链接时从 libc 解析
declare i32 @printf(i8*, ...) ; 外部符号，链接时从 libc 解析
```

#### 7.6.2 调用时的类型适配

TaffyCC 的 `char` 类型映射为 LLVM 的 `i8`，但 libc 的 `putchar` 签名是 `int putchar(int)`。因此在调用前需要自动插入类型转换：

```cpp
void LLVMCodeGen::visit(CallExpr& c) {
    // ...
    if (c.callee == "putchar") {
        auto* val = args[0];
        // char(i8) → int(i32): 符号扩展以匹配 libc 签名
        if (val->getType()->isIntegerTy(8))
            val = builder->CreateSExt(val, int32Ty(), "ext");
        setLast(builder->CreateCall(putcharFunc, {val}, "putchar"));
    } else if (c.callee == "getchar") {
        // getchar() 直接调用，返回值 i32 可赋值给 int 或 char
        setLast(builder->CreateCall(getcharFunc, {}, "getchar"));
    }
    // ...
}
```

#### 7.6.3 为什么选择这种方式

| 方案 | 实现方式 | 优缺点 |
|------|---------|--------|
| **外部声明（当前方案）** | `declare` + gcc 链接 libc | ✅ 零实现成本，✅ 行为与 C 完全一致，✅ 链接器自动解析 |
| 内建 IR 实现 | 在 LLVM IR 中手写 syscall | ❌ 平台相关（x86 vs ARM 的 syscall 号不同），❌ 无法利用 libc 缓冲 |
| JIT 回调 | 在 JIT 执行时注册 C++ 回调 | ❌ 仅适用于 JIT 模式，不适合 AOT 编译 |

选择外部声明方案，核心原因是 TaffyCC 使用 `gcc` 链接汇编输出，而 `gcc` 默认链接 libc。`putchar` 和 `getchar` 正是 libc 提供的标准函数——编译器只需声明签名，链接器会自动完成符号解析。这是**最简且最可靠**的方案。

#### 7.6.4 完整数据流

```
TaffyCC 源码:                    putchar('A' + 1);
                                   ↓
词法分析:         KwPutchar → LParen → CharLiteral('A') → Plus → IntLiteral(1) → RParen → Semicolon
                                   ↓
AST:              CallExpr("putchar", BinaryExpr(+, CharLiteral('A'), IntLiteral(1)))
                                   ↓
LLVM IR:          %0 = sext i8 66 to i32         ; 'A'+1='B'=66, char→int
                  %1 = call i32 @putchar(i32 %0)  ; 调用 libc putchar
                                   ↓
汇编(.s):         movl $66, %edi
                  call putchar@PLT                 ; 通过 PLT 调用 libc
                                   ↓
链接:             ld 将 putchar@PLT 解析为 libc.so 中的 putchar 实现
                                   ↓
运行时:           内核 write() 系统调用 → 终端输出 'B'
```

---

## 8. LLVM 代码优化

TaffyCC 的一个**天然优势**是：由于输出的是标准 LLVM IR，可以零成本利用 LLVM 成熟的优化管线。TaffyCC 编译器的前端专注于正确性（生成语义正确的 IR），优化完全交给 LLVM 后端。用户通过 `-O0` / `-O1` / `-O2` / `-O3` 命令行参数（默认 `-O2`）一键切换优化级别。

### 8.1 LLVM Pass 管线

LLVM 的优化以 **Pass** 为单位组织。每个 Pass 完成一种特定的代码变换（分析或变换）。Pass 可以串联成管线（Pipeline），由 Pass Manager 按依赖关系调度执行。

LLVM 14 提供 4 个标准优化级别，每个级别启用不同的 Pass 组合：

| 级别 | `llc` 参数 | 包含的关键 Pass | 编译速度 | 运行速度 |
|------|-----------|----------------|---------|---------|
| `-O0` | 默认 | 无优化 | 最快 | 最慢 |
| `-O1` | `llc -O1` | mem2reg, dce, instcombine, simplifycfg | 快 | 较快 |
| `-O2` | `llc -O2` | + gvn, licm, loop-unroll, inline, sroa | 中等 | 快 |
| `-O3` | `llc -O3` | + argpromotion, loop-vectorize | 慢 | 最快 |

TaffyCC 当前默认使用 `-O0`（调试友好），只需将 `llc-14 -O0` 改为 `llc-14 -O2` 即可启用中等优化，改为 `llc-14 -O3` 可启用激进优化。

### 8.2 关键优化 Pass 详解

以下是 LLVM 对 TaffyCC 生成的 IR 最有效的几个 Pass：

#### 8.2.1 mem2reg（内存到寄存器提升）

**问题**：TaffyCC 将所有局部变量分配在栈上（`alloca`），每次读写都需要 `load`/`store` 指令。这导致大量冗余的内存访问。

**解决**：`-mem2reg` 分析 `alloca` 的使用模式，将仅作为局部变量使用的 `alloca` 提升为 SSA 虚拟寄存器，消除 `load`/`store`。

```llvm
; 优化前（TaffyCC 生成）           ; 优化后（mem2reg）
%x.addr = alloca i32               ; （alloca 被消除）
store i32 5, i32* %x.addr          ; （store 被消除）
%x1 = load i32, i32* %x.addr       ; （load 被消除）
%y.addr = alloca i32
store i32 3, i32* %y.addr
%y1 = load i32, i32* %y.addr
%sum = add i32 %x1, %y1            ; %sum = add i32 5, 3
```

**这是对 TaffyCC IR 最重要的优化**——因为 TaffyCC 的代码生成策略是"能 alloca 就 alloca"，几乎所有变量都走 `alloca → store → load` 路径。

#### 8.2.2 instcombine（指令合并）

将多条简单指令合并为更高效的等价形式：

```llvm
; 优化前                            ; 优化后
%t1 = add i32 %x, 0                 ; （恒等操作被消除，直接用 %x）
%t2 = mul i32 %y, 2                 ; %t2 = shl i32 %y, 1    (乘法→移位)
%t3 = add i32 %t2, %t2              ; %t3 = mul i32 %y, 4    (合并为乘法)
```

#### 8.2.3 dce / adce（死代码消除）

删除计算结果从未被使用的指令。在 TaffyCC 生成的 IR 中，未初始化的变量、未使用的函数返回值等都会产生死代码。

#### 8.2.4 simplifycfg（控制流图简化）

合并冗余的基本块、消除不可达分支、将 `if-else` 转为 `select` 指令等：

```llvm
; 优化前                            ; 优化后
    br i1 %cond, label %then, label %else
then:
    br label %merge
else:
    br label %merge                  ; 三个基本块合并为一个
merge:
    %phi = phi i32 [1, %then], [2, %else]
```

#### 8.2.5 inline（函数内联）

将小型函数的调用展开为函数体本身。对 TaffyCC 中频繁调用的小函数（如 `max(a,b)`、`square(x)`、递归基准条件等）效果显著——消除调用开销，同时为后续优化（如常量折叠）创造条件。

```llvm
; 优化前                            ; 优化后（square 被内联）
%r = call i32 @square(i32 5)        ; %r = 25  (5*5 在编译时算出)
```

#### 8.2.6 gvn（全局值编号）

消除冗余计算。如果同一表达式在多个位置出现，GVN 会复用第一次的计算结果。

#### 8.2.7 licm（循环不变量外提）

将循环内不变的计算移到循环外：

```c
// 源代码（TaffyCC 层面）
for (int i = 0; i < n; i = i + 1) {
    x = a + b;   // a+b 在每次迭代中不变
    putchar(x + '0');
}
```

```llvm
; 优化后（LICM）
%inv = add i32 %a, %b          ; 提到循环外
br label %forcond
forcond:
    ; %inv 在循环内直接使用，不再重复计算
```

### 8.3 优化效果示例

以 `test_complex.c` 中的递归阶乘函数为例，展示优化前后的 IR 差异：

**优化前（`-O0`）**：

```llvm
define i32 @fact(i32 %n) {
entry:
  %n.addr = alloca i32
  store i32 %n, i32* %n.addr
  %n1 = load i32, i32* %n.addr
  %cmp = icmp sle i32 %n1, 1
  br i1 %cmp, label %then, label %else
then:
  ret i32 1
else:
  %n2 = load i32, i32* %n.addr
  %sub = sub i32 %n2, 1
  %call = call i32 @fact(i32 %sub)
  %n3 = load i32, i32* %n.addr
  %mul = mul i32 %n3, %call
  ret i32 %mul
}
```

**优化后（`-O2`，启用 mem2reg + instcombine + inline）**：

对于调用 `fact(5)`，LLVM 能够：

1. `mem2reg` 消除所有 `alloca`/`load`/`store`，将参数和局部变量提升为寄存器
2. `inline` 内联递归调用（受限于内联深度阈值）
3. `instcombine` 进行编译期常量折叠，在编译时直接算出 `fact(5) = 120`

**如何启用优化**：通过命令行参数指定优化级别，默认为 `-O2`：

```
./TaffyCC source.c -O0    # 无优化（调试友好，生成的代码直接对应 AST 结构）
./TaffyCC source.c        # 默认 -O2（生产推荐）
./TaffyCC source.c -O3    # 激进优化（含循环向量化）
```

---

## 9. 测试与验证

### 9.1 单元测试

使用 Google Test 框架，共计 **90 个**单元测试用例：

```
词法分析测试 (7 个)：
  Keywords           — 13 个关键字识别
  Identifiers        — 标识符识别
  NumericLiterals    — 整数/浮点数解析
  CharLiterals       — 字符常量（含转义序列）
  OperatorsAndDelimiters — 运算符和分隔符
  CommentsAreSkipped — 注释正确跳过
  ComplexProgram     — 综合词法测试

语法分析测试 (83 个)：
  - 基础类型和变量声明 (6)
  - 赋值语句 (2)
  - 字面量 (3)
  - 二元表达式（算术、关系、相等、逻辑）(8)
  - 运算符优先级 (4)
  - 一元表达式 (4)
  - if/else 语句 (4)
  - while 循环 (2)
  - for 循环 (7)
  - 跳转语句 (5)
  - 嵌套块和作用域 (2)
  - 内建 I/O 函数 (5)
  - 综合复杂程序 (8)
  - 错误恢复 (4)
  - ...
```

测试运行结果：**全部 90 个测试通过**（7 + 83 = 90 PASSED）。

### 9.2 综合正确性测试

编写了 `test_complex.c`，一次性覆盖所有语言特性：

```c
int g = 100;

int square(int x) { return x * x; }        // 参数遮蔽全局变量

int fact(int n) {                           // 递归函数
    if (n <= 1) return 1;
    return n * fact(n - 1);
}

int main() {
    if (2 + 3 * 4 == 14)         putchar('1');  // 算术优先级
    if (square(3 + 2) == 25)     putchar('2');  // 函数调用
    // for 循环求和 1..5
    int sum3 = 0;
    for (int i = 1; i < 6; i = i + 1) sum3 = sum3 + i;
    if (sum3 == 15)              putchar('3');  // for 循环
    { int sum3 = 999; sum3 = sum3 + 1; }
    if (sum3 == 15)              putchar('4');  // 嵌套块作用域
    if (5 > 3 && 2 < 4 && 5 == 5 && 3 != 4)
                                 putchar('5');  // 关系+逻辑
    if (!(5 < 3))                putchar('6');  // 逻辑非
    if (17 / 5 == 3 && 17 % 5 == 2)
                                 putchar('7');  // 整除取模
    int n8 = -5;
    if (-n8 == 5)                putchar('8');  // 一元取负
    // if/else 多分支
    int score = 85, grade = 0;
    if (score > 90) grade = 3;
    else if (score > 80) grade = 2;
    else if (score > 70) grade = 1;
    else grade = 0;
    if (grade == 2)              putchar('9');  // if/else 链
    if (fact(5) == 120)          putchar('R');  // 递归阶乘

    // I/O 测试
    int n = getchar();
    int cnt = n - '0';
    for (int k = 0; k < cnt; k = k + 1) putchar('*');
    while (cnt > 0) { putchar('#'); cnt = cnt - 1; }
    return 0;
}
```

**输入 `'3'` 时输出**：
```
123456789R
***
###
```

所有 10 个字母标记全部通过，循环输出次数正确，验证了：
- ✅ 8 种运算符的优先级和结合性
- ✅ 函数调用含表达式参数
- ✅ for/while 循环
- ✅ 嵌套块作用域与变量遮蔽
- ✅ 关系、相等、逻辑运算符
- ✅ if/else 多分支（嵌套条件）
- ✅ 递归函数调用（fact(5)=120）
- ✅ getchar/putchar I/O

---

## 10. 总结与展望

### 10.1 项目成果

成功实现了一个功能完整的类 C 语言编译器，核心指标：

| 指标 | 数值 |
|------|------|
| 源代码行数 | ~1500 行 C++ |
| AST 节点类型 | 25 个 |
| Token 类型 | 43 个 |
| 文法产生式 | 47 条 |
| 单元测试 | 90 个（全部通过） |
| 支持的语言特性 | 类型系统、结构体、后缀表达式、9层运算符、5种语句、递归函数、块级作用域 |

### 10.2 技术亮点

1. **严格 LL(1) 递归下降**：47 条产生式全部消除左递归，确保确定性的自顶向下解析，FIRST 集两两不相交
2. **嵌套块级作用域**：`vector<map>` 作用域栈实现变量遮蔽，精确模拟 C 语义（§2.2）
3. **结构体布局与成员访问**：字节级偏移计算 + GEP 寻址，支持嵌套初始化列表和 `a.b[i]` 后缀表达式链（§2.3）
4. **后缀表达式链**：统一的 `parsePostfix()` 处理 `[ ]`、`.`、`( )`、`++`，支持链式组合如 `Li.score[i]`
5. **Visitor 模式 AST**：25 种节点类型，操作与数据分离，LLVM 代码生成和 AST 打印共享同一套 Visitor 接口
6. **两遍函数翻译**：预声明 + 函数体生成，自然支持前向引用和递归调用
7. **外部函数声明**：`putchar`/`getchar`/`printf` 通过 LLVM `declare` + gcc 链接 libc 实现，零实现成本
8. **LLVM IR 代码生成**：生成标准的 SSA 形式 LLVM IR，支持完整的控制流（4 块 for 循环、条件分支、循环跳转）
9. **天生支持代码优化**：借助 LLVM Pass 管线，从 `-O0` 到 `-O3` 一键切换，mem2reg/instcombine/inline 等 Pass 自动生效（§8）
10. **自动类型转换**：char/int/float 混合运算时自动插入 LLVM 类型转换指令，i1→i32 比较结果自动 zext
11. **错误恢复**：`synchronize()` 同步点策略确保遇到语法错误后继续解析，一次性报告多个错误
12. **完善的测试**：90 个单元测试 + 综合正确性测试（全部通过），覆盖正常路径和错误路径

### 10.3 未来扩展方向

| 方向 | 描述 |
|------|------|
| **聚合类型增强** | 独立数组声明 `int arr[10]`、独立指针声明 `int *p` |
| **运算符扩展** | 自减 `--`、复合赋值 `+=` `-=` `*=`、位运算 `&` `\|` `^` |
| **控制流** | `do-while`、`switch-case` |
| **短路求值** | `&&` 和 `\|\|` 用基本块跳转实现真正的短路语义 |
| **类型系统增强** | `double`、`long`、`unsigned`、类型检查 Pass |
| **预处理语义** | `#include` 文件展开、`#define` 宏定义、条件编译 |
| **LLVM 优化集成** | Pass Manager 嵌入 TaffyCC，不依赖外部 llc 命令 |
| **调试信息** | DWARF 调试信息生成，支持 gdb 源码级调试 |
| **更多后端** | ARM、RISC-V 目标平台（LLVM 天然支持交叉编译） |

### 10.4 心得体会

通过本次课程设计，深入理解了编译器的完整工作流程：

- **词法分析**是"翻译"的起点，正则表达式的优先级设计至关重要——浮点数必须在整数之前、双字符运算符必须在单字符之前、关键字必须在标识符之前
- **语法分析**中，递归下降方法直观且易于调试；左递归消除是所有自顶向下解析器必须面对的挑战
- **AST 设计**决定了编译器的可扩展性；Visitor 模式虽然增加了初始复杂度，但为后续 Pass 的添加提供了极大便利
- **代码生成**阶段，LLVM IR 的 SSA 形式与 C 语言的左值语义之间存在阻抗——需要在参数 alloca、变量 store/load 等方面仔细处理
- **作用域管理**看似简单，但要做到与 C 标准一致的嵌套块级作用域 + 变量遮蔽，需要一个精心设计的作用域栈数据结构
- **测试驱动开发**对于编译器项目尤为重要——每一个新特性都应该伴随对应的测试用例

---

*报告完成日期：2026年5月31日*
