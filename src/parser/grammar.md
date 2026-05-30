Program        → FuncDecl
FuncDecl       → Type ID '(' ')' Block

Block          → '{' { Stmt } '}'

Stmt           → VarDecl
| AssignStmt
| IfStmt
| WhileStmt
| ForStmt
| ReturnStmt
| BreakStmt
| ContinueStmt
| PutcharStmt
| GetcharStmt
| Block
| ExprStmt

VarDecl        → Type ID [ '=' Expr ] ';'
AssignStmt     → ID '=' Expr ';'
IfStmt         → 'if' '(' Expr ')' Stmt [ 'else' Stmt ]
WhileStmt      → 'while' '(' Expr ')' Stmt
ForStmt        → 'for' '(' [ Expr ] ';' [ Expr ] ';' [ Expr ] ')' Stmt
ReturnStmt     → 'return' [ Expr ] ';'
BreakStmt      → 'break' ';'
ContinueStmt   → 'continue' ';'
PutcharStmt    → 'putchar' '(' Expr ')' ';'
GetcharStmt    → 'getchar' '(' ')' ';'
ExprStmt       → Expr ';'

Expr           → LogicalOr

LogicalOr      → LogicalAnd { '||' LogicalAnd }
LogicalAnd     → Equality { '&&' Equality }
Equality       → Relational { ('==' | '!=') Relational }
Relational     → Additive { ('<' | '>' | '<=' | '>=') Additive }
Additive       → Multiplicative { ('+' | '-') Multiplicative }
Multiplicative → Unary { ('*' | '/' | '%') Unary }
Unary          → ( '!' | '-' ) Unary
| Primary

Primary        → IntLiteral
| FloatLiteral
| CharLiteral
| ID
| '(' Expr ')'
| PutcharExpr
| GetcharExpr

PutcharExpr    → 'putchar' '(' Expr ')'
GetcharExpr    → 'getchar' '(' ')'

Type           → 'int' | 'float' | 'char' | 'void'