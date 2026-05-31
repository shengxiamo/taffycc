// ============================================================
// TaffyCC 综合正确性测试
// 覆盖：算术、函数调用、循环、作用域、分支、递归、I/O
// 用法：echo -n "3" | ./test_complex
// 预期输出（输入 '3'）：123456789R\n***\n###\n
// ============================================================

int g = 100;

// 参数遮蔽全局变量
int square(int x) {
    return x * x;
}

// 递归：阶乘
int fact(int n) {
    if (n <= 1)
        return 1;
    return n * fact(n - 1);
}

int main() {
    // --- Test 1: 算术优先级 2+3*4=14 ---
    int t1 = 2 + 3 * 4;
    if (t1 == 14)
        putchar('1');

    // --- Test 2: 函数调用 (3+2)^2=25 ---
    int t2 = square(3 + 2);
    if (t2 == 25)
        putchar('2');

    // --- Test 3: for 循环 1+2+3+4+5=15 ---
    int sum3 = 0;
    for (int i = 1; i < 6; i = i + 1)
        sum3 = sum3 + i;
    if (sum3 == 15)
        putchar('3');

    // --- Test 4: 嵌套块作用域（内层 sum3 遮蔽外层）---
    {
        int sum3 = 999;
        sum3 = sum3 + 1;
    }
    if (sum3 == 15)
        putchar('4');

    // --- Test 5: 关系 + 逻辑与 ---
    if (5 > 3 && 2 < 4 && 5 == 5 && 3 != 4)
        putchar('5');

    // --- Test 6: 逻辑非 ---
    if (!(5 < 3))
        putchar('6');

    // --- Test 7: 整除和取模 17/5=3, 17%5=2 ---
    if (17 / 5 == 3 && 17 % 5 == 2)
        putchar('7');

    // --- Test 8: 一元取负 -(-5)=5 ---
    int n8 = -5;
    if (-n8 == 5)
        putchar('8');

    // --- Test 9: if/else 多分支（成绩等级）---
    int score = 85;
    int grade = 0;
    if (score > 90) {
        grade = 3;
    } else {
        if (score > 80) {
            grade = 2;
        } else {
            if (score > 70) {
                grade = 1;
            } else {
                grade = 0;
            }
        }
    }
    // score=85 → grade=2
    if (grade == 2)
        putchar('9');

    // --- Test R: 递归阶乘 fact(5)=120 ---
    if (fact(5) == 120)
        putchar('R');

    // --- I/O 测试: getchar + for 循环 ---
    putchar('\n');
    int n = getchar();
    int cnt = n - '0';
    for (int k = 0; k < cnt; k = k + 1)
        putchar('*');
    putchar('\n');

    // --- I/O 测试: while 循环 ---
    int w = cnt;
    while (w > 0) {
        putchar('#');
        w = w - 1;
    }
    putchar('\n');

    return 0;
}
