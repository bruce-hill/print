// This file must fail to compile: print() doesn't support structs.
#include "../print.h"
struct S { int a; };
int main(void) {
    struct S s = {1};
    print(s);
}
