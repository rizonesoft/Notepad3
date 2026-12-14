#include <windows.h>
#include <cstdio>
#include <optional>
#include <string>

struct MRULIST {
    int iSize;
    std::optional<std::wstring> items[4];
};
using LPMRULIST = MRULIST*;

#include "MRUEnum.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    std::wstring const longText(5000, L'x');
    MRULIST mru = { 4, { L"first", L"", longText, std::nullopt } };
    CHECK(MRU_Count(&mru) == 3);
    CHECK(MRU_Enum(&mru, 0) == L"first");
    CHECK(MRU_Enum(&mru, 1).empty()); // an empty replace text is an entry
    CHECK(MRU_Enum(&mru, 2) == longText);
    CHECK(MRU_Enum(&mru, -1).empty() && MRU_Enum(&mru, 3).empty() && MRU_Enum(&mru, 4).empty());
    CHECK(MRU_Count(nullptr) == 0 && MRU_Enum(nullptr, 0).empty());
    mru.items[1].reset();
    CHECK(MRU_Count(&mru) == 1);
    if (failures) { return 1; }
    std::puts("MRU enumeration checks passed");
    return 0;
}
