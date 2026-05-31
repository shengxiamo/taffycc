# TaffyCC 文法定义（LL(1) 递归下降）

> 终结符（Token）由词法分析器产生，详见 `src/lexer/lexical_rules.md`。

---

## 终结符定义

| 类别 | 终结符 | 说明 |
|------|--------|------|
| 关键字 | `int` `float` `char` `void` | 类型关键字 |
| 关键字 | `if` `else` | 条件语句 |
| 关键字 | `for` `while` | 循环语句 |
| 关键字 | `return` `break` `continue` | 跳转语句 |
| 关键字 | `putchar` `getchar` | 内建输入输出（作为基本表达式） |
| 标识符 | `id` | `[a-zA-Z_][a-zA-Z0-9_]*` |
| 字面量 | `IntLiteral` | `[0-9]+` |
| 字面量 | `FloatLiteral` | `[0-9]+\.[0-9]+` |
| 字面量 | `CharLiteral` | `'([^'\\]\|\\.)'` |
| 运算符 | `=` | 赋值 |
| 运算符 | `\|\|` | 逻辑或 |
| 运算符 | `&&` | 逻辑与 |
| 运算符 | `==` `!=` | 相等比较 |
| 运算符 | `<` `>` `<=` `>=` | 关系比较 |
| 运算符 | `+` `-` | 加减 |
| 运算符 | `*` `/` `%` | 乘除模 |
| 运算符 | `!` `-`（一元） | 逻辑非、负号 |
| 分隔符 | `;` `,` `(` `)` `{` `}` | 分隔符 |

---

## 文法产生式

### 一、程序结构

```
1.  Program → TopLevelList

2.  TopLevelList → TopLevel TopLevelList
                  | ε

3.  TopLevel → Type id TopLevelTail
    // 顶层元素：类型 + 标识符 + 尾部
    // Type id 后根据前瞻token分流：
    //    '('  → 函数定义
    //    '=' | ',' | ';'  → 全局变量声明

4.  TopLevelTail → ( Params ) Block           // 函数定义
                  | VarInit MoreVarDef ;       // 全局变量声明
    // 函数定义：int foo(int x) { ... }
    // 全局变量：int g_count = 0;   float pi;   char c = 'A', d;
    //
    // LL(1) 关键：FIRST(( Params )) = { ( }
    //            FIRST(VarInit MoreVarDef ;) = { =, ,, ; }
    //            互不相交 ✓
```

### 二、类型

```
4.  Type → int
         | float
         | char
         | void
```

### 三、参数列表

```
5.  Params → ParamList
           | ε
           // ε：无参函数，如 int foo() { ... }

6.  ParamList → Param MoreParam

7.  MoreParam → , Param MoreParam
              | ε

8.  Param → Type id
    // 参数：类型 + 参数名，如 int x
```

### 四、语句块

```
9.  Block → { StmtList }

10. StmtList → Stmt StmtList
             | ε
```

### 五、语句

```
11. Stmt → DeclStmt
         | IfStmt
         | ForStmt
         | WhileStmt
         | ReturnStmt
         | BreakStmt
         | ContinueStmt
         | Block
         | ExprStmt

    // DeclStmt:   变量声明语句，如 int a, b = 5;
    // IfStmt:     if 条件语句
    // ForStmt:    for 循环语句
    // WhileStmt:  while 循环语句
    // ReturnStmt: return 返回语句
    // BreakStmt:  break 跳出语句
    // ContinueStmt: continue 继续语句
    // Block:      复合语句（代码块）
    // ExprStmt:   表达式语句（赋值、内建调用、函数调用等）
```

#### 5.1 变量声明

```
12. DeclStmt → Type VarDefList ;
    // 变量声明语句：类型 + 变量定义列表 + 分号
    // 示例：int a;   float x = 3.14, y;   char c = 'A';

13. VarDefList → VarDef MoreVarDef

14. VarDef → id VarInit
    // 变量定义：标识符 + 可选的初始化

15. VarInit → = Expr
            | ε
    // 变量初始化：= 表达式，或默认不初始化

16. MoreVarDef → , VarDef MoreVarDef
               | ε
    // 逗号分隔的后续变量定义
```

#### 5.2 if 语句

```
17. IfStmt → if ( Expr ) Stmt ElsePart
    // if 语句：if (条件) 语句 [else 语句]

18. ElsePart → else Stmt
             | ε
    // else 部分：悬空 else 通过 "最近未匹配 if" 规则解决（实现时优先匹配 else）
```

#### 5.3 for 循环

```
19. ForStmt → for ( ForInit ForCond ForIter ) Stmt
    // for 循环：for (初始化; 条件; 迭代) 循环体
    // 示例：for (int i = 0; i < 10; i = i + 1) { ... }
    //       for ( ; ; ) { ... }  ← 无限循环

20. ForInit → DeclStmt
            | ExprStmt
            | ;
    // for 初始化子句
    // DeclStmt:  for (int i = 0; ...)
    // ExprStmt:  for (i = 0; ...)
    // ;:         for (; ...)

21. ForCond → Expr ;
            | ;
    // for 条件子句：表达式; 或 空（恒真）

22. ForIter → Expr
            | ε
    // for 迭代子句：表达式 或 空
```

#### 5.4 while 循环

```
23. WhileStmt → while ( Expr ) Stmt
    // while 循环：while (条件) 循环体
```

#### 5.5 跳转语句

```
24. ReturnStmt → return Expr ;
               | return ;
    // return 语句：return 表达式; 或 return;

25. BreakStmt → break ;

26. ContinueStmt → continue ;
```

### 六、表达式（按优先级从低到高）

> 优先级层级：赋值 < 逻辑或 < 逻辑与 < 相等 < 关系 < 加减 < 乘除模 < 一元 < 基本

#### 6.1 赋值（最低优先级，右结合）

```
27. Expr → OrExpr AssignTail
    // 表达式入口：逻辑或表达式 + 可选赋值

28. AssignTail → = Expr
               | ε
    // 赋值尾部：= 表达式（右结合，允许 a = b = 5）
    // ε：非赋值表达式
```

#### 6.2 逻辑或

```
29. OrExpr → AndExpr OrTail

30. OrTail → || AndExpr OrTail
           | ε
```

#### 6.3 逻辑与

```
31. AndExpr → EqExpr AndTail

32. AndTail → && EqExpr AndTail
            | ε
```

#### 6.4 相等比较

```
33. EqExpr → RelExpr EqTail

34. EqTail → == RelExpr EqTail
           | != RelExpr EqTail
           | ε
```

#### 6.5 关系比较

```
35. RelExpr → AddExpr RelTail

36. RelTail → <  AddExpr RelTail
            | >  AddExpr RelTail
            | <= AddExpr RelTail
            | >= AddExpr RelTail
            | ε
```

#### 6.6 加减

```
37. AddExpr → MulExpr AddTail

38. AddTail → + MulExpr AddTail
            | - MulExpr AddTail
            | ε
```

#### 6.7 乘除模

```
39. MulExpr → UnaryExpr MulTail

40. MulTail → * UnaryExpr MulTail
            | / UnaryExpr MulTail
            | % UnaryExpr MulTail
            | ε
```

#### 6.8 一元运算符

```
41. UnaryExpr → ! UnaryExpr
              | - UnaryExpr
              | PrimaryExpr
    // ! 逻辑非：!flag
    // - 负号：  -x, -(a + b)
    // 支持连续一元：!!x, --a（注意：-- 是两次一元负号，不是自减）
```

#### 6.9 基本表达式（最高优先级）

```
42. PrimaryExpr → id PrimaryTail
                | putchar ( Expr )
                | getchar ( )
                | IntLiteral
                | FloatLiteral
                | CharLiteral
                | ( Expr )
    // id:            变量引用 或 函数调用
    // putchar(Expr): 字符输出内建函数，如 putchar('A')
    // getchar():     字符输入内建函数，如 c = getchar()
    // (Expr):        括号表达式，提升优先级

43. PrimaryTail → ( Args )
                | ε
    // 函数调用尾部：id(args) 中的参数部分
    // ε：普通变量引用，如 x, count
```

#### 6.10 函数调用参数

```
44. Args → Expr MoreArgs
         | ε
    // 实参列表：可为空（无参调用）

45. MoreArgs → , Expr MoreArgs
             | ε
    // 逗号分隔的后续实参
```

---

## FIRST 集与 FOLLOW 集（LL(1) 验证）

### FIRST 集

| 非终结符 | FIRST |
|----------|-------|
| `Program` | `{ int, float, char, void, ε }` |
| `TopLevelList` | `{ int, float, char, void, ε }` |
| `TopLevel` | `{ int, float, char, void }` |
| `TopLevelTail` | `{ (, =, ,, ; }` |
| `Type` | `{ int, float, char, void }` |
| `Params` | `{ int, float, char, void, ε }` |
| `ParamList` | `{ int, float, char, void }` |
| `MoreParam` | `{ , , ε }` |
| `Param` | `{ int, float, char, void }` |
| `Block` | `{ { }` |
| `StmtList` | `{ int, float, char, void, if, for, while, return, break, continue, {, id, IntLiteral, FloatLiteral, CharLiteral, (, !, -, putchar, getchar, ε }` |
| `Stmt` | `{ int, float, char, void, if, for, while, return, break, continue, {, id, IntLiteral, FloatLiteral, CharLiteral, (, !, -, putchar, getchar }` |
| `DeclStmt` | `{ int, float, char, void }` |
| `VarDefList` | `{ id }` |
| `VarDef` | `{ id }` |
| `VarInit` | `{ =, ε }` |
| `MoreVarDef` | `{ , , ε }` |
| `IfStmt` | `{ if }` |
| `ElsePart` | `{ else, ε }` |
| `ForStmt` | `{ for }` |
| `ForInit` | `{ int, float, char, void, id, IntLiteral, FloatLiteral, CharLiteral, (, !, -, putchar, getchar, ; }` |
| `ForCond` | `{ id, IntLiteral, FloatLiteral, CharLiteral, (, !, -, putchar, getchar, ; }` |
| `ForIter` | `{ id, IntLiteral, FloatLiteral, CharLiteral, (, !, -, putchar, getchar, ε }` |
| `WhileStmt` | `{ while }` |
| `ReturnStmt` | `{ return }` |
| `BreakStmt` | `{ break }` |
| `ContinueStmt` | `{ continue }` |
| `Expr` | `{ id, IntLiteral, FloatLiteral, CharLiteral, (, !, -, putchar, getchar }` |
| `AssignTail` | `{ =, ε }` |
| `OrExpr` | `{ id, IntLiteral, FloatLiteral, CharLiteral, (, !, -, putchar, getchar }` |
| `OrTail` | `{ \|\|, ε }` |
| `AndExpr` | `{ id, IntLiteral, FloatLiteral, CharLiteral, (, !, -, putchar, getchar }` |
| `AndTail` | `{ &&, ε }` |
| `EqExpr` | `{ id, IntLiteral, FloatLiteral, CharLiteral, (, !, -, putchar, getchar }` |
| `EqTail` | `{ ==, !=, ε }` |
| `RelExpr` | `{ id, IntLiteral, FloatLiteral, CharLiteral, (, !, -, putchar, getchar }` |
| `RelTail` | `{ <, >, <=, >=, ε }` |
| `AddExpr` | `{ id, IntLiteral, FloatLiteral, CharLiteral, (, !, -, putchar, getchar }` |
| `AddTail` | `{ +, -, ε }` |
| `MulExpr` | `{ id, IntLiteral, FloatLiteral, CharLiteral, (, !, -, putchar, getchar }` |
| `MulTail` | `{ *, /, %, ε }` |
| `UnaryExpr` | `{ id, IntLiteral, FloatLiteral, CharLiteral, (, !, -, putchar, getchar }` |
| `PrimaryExpr` | `{ id, IntLiteral, FloatLiteral, CharLiteral, (, putchar, getchar }` |
| `PrimaryTail` | `{ (, ε }` |
| `Args` | `{ id, IntLiteral, FloatLiteral, CharLiteral, (, !, -, putchar, getchar, ε }` |
| `MoreArgs` | `{ , , ε }` |

### 关键 LL(1) 验证

- **TopLevelTail** 两候选项 FIRST 互不相交：`{(}` ∩ `{=, ,, ;}` = ∅ ✓
- **Stmt** 各候选项 FIRST 互不相交：`{int,float,char,void}` ∩ `{if}` ∩ `{for}` ∩ `{while}` ∩ `{return}` ∩ `{break}` ∩ `{continue}` ∩ `{{}` ∩ FIRST(Expr) = ∅ ✓
- **ForInit** 三候选项：FIRST(DeclStmt) = `{int,float,char,void}`, FIRST(ExprStmt) = FIRST(Expr), `{;}` — 互不相交 ✓
- **ForCond** 两候选项：FIRST(Expr ;) ∩ `{;}` = ∅ ✓
- **ReturnStmt** 两候选项：FIRST(Expr) ∩ `{;}` = ∅ ✓
- **PrimaryExpr** 各候选项 FIRST：`{id}` ∩ `{putchar}` ∩ `{getchar}` ∩ `{IntLiteral}` ∩ `{FloatLiteral}` ∩ `{CharLiteral}` ∩ `{(}` — 互不相交 ✓
- **AssignTail** — 注意 `=` 不在任何表达式运算符的 FIRST 中，`Expr → OrExpr AssignTail` 中 OrExpr 不会消费 `=`，由 AssignTail 处理 ✓

---

## 递归下降实现要点

1. **顶层解析**：`TopLevel → Type id TopLevelTail`，消费 `Type id` 后前瞻一个 token：`(` 则进入函数定义，`=` `,` `;` 则进入全局变量声明。
2. **消除左递归**：所有产生式已写成右递归形式，每个二元运算符对应一个 `XxxTail` 产生式，直接翻译为 `while` 循环。
3. **悬空 else**：`ElsePart → else Stmt | ε`，实现时遇到 `else` 优先匹配（即 else 绑定到最近的未匹配 if）。
4. **for 循环**：`ForInit` 和 `ForCond` 都以分号结尾，`ForIter` 以 `)` 结尾（通过 FOLLOW 判定 ε）。
5. **函数调用**：`PrimaryTail → ( Args ) | ε`，当 `PrimaryExpr` 解析完 `id` 后，前瞻一个 token：若为 `(` 则进入函数调用，否则为普通变量。
6. **负号 vs 减号**：一元 `-` 和二元 `-` 在文法中自然区分——`UnaryExpr` 中 `-` 后跟 `UnaryExpr`，`AddTail` 中 `-` 后跟 `MulExpr`，实现时上下文决定。
7. **全局变量 vs 函数**：顶层解析 `Type id` 后前瞻：`(` → 函数定义，`=` `,` `;` → 全局变量声明。函数体内的 `Type id` 同理，`DeclStmt` 用 `VarInit MoreVarDef ;` 收尾形成局部声明。
