#pragma once

#define MANY_10(f, p) f(p##0) f(p##1) f(p##2) f(p##3) f(p##4) f(p##5) f(p##6) f(p##7) f(p##8) f(p##9)
#define MANY_100(f, p) \
    MANY_10(f, p##0)   \
    MANY_10(f, p##1)   \
    MANY_10(f, p##2)   \
    MANY_10(f, p##3)   \
    MANY_10(f, p##4)   \
    MANY_10(f, p##5)   \
    MANY_10(f, p##6)   \
    MANY_10(f, p##7)   \
    MANY_10(f, p##8)   \
    MANY_10(f, p##9)
#define MANY_MEMBER(x) int x = 0;
#define MANY_NAME(x) x,
