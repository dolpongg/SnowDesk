#pragma once
#include <cmath>
#include <cstdio>
#include <vector>

namespace testing {

struct Case { const char* name; void (*fn)(); };
inline std::vector<Case>& cases() { static std::vector<Case> c; return c; }
inline int& failures() { static int f = 0; return f; }
struct Register { Register(const char* n, void (*f)()) { cases().push_back({n, f}); } };
inline void fail(const char* file, int line, const char* what) {
    std::printf("  %s(%d): CHECK failed: %s\n", file, line, what);
    ++failures();
}

}  // namespace testing

#define TEST(name) \
    static void name(); \
    static testing::Register reg_##name(#name, name); \
    static void name()
#define CHECK(expr) \
    do { if (!(expr)) testing::fail(__FILE__, __LINE__, #expr); } while (0)
#define CHECK_NEAR(a, b, eps) CHECK(std::fabs((a) - (b)) <= (eps))
