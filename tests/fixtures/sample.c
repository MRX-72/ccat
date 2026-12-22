/* sample C file */
#include <stdio.h>

#define MAX 10

int add(int a, int b) {
    return a + b;
}

int main(void) {
    const char *msg = "hello\tworld\n";
    int total = 0;
    for (int i = 0; i < MAX; i++) {
        total += add(i, 1); /* accumulate */
    }
    printf("%s %d\n", msg, total);
    return 0;
}
