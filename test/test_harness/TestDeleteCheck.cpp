#include <windows.h>
#include <cstdio>

constexpr int SCI_CHARRIGHT = 2306, SCI_DELETEBACK = 2326;
struct SCNotification { INT_PTR position; const char* text; INT_PTR length; };
static struct { bool AutoCloseQuotes, AutoCloseBrackets; } Settings;
static char charAfter;
static int deleteBacks;

static char SciCall_GetCharAt(INT_PTR) { return charAfter; }
static void SciCall_PostMsg(int msg, WPARAM, LPARAM) { if (msg == SCI_DELETEBACK) { ++deleteBacks; } }

#include "HandleDeleteCheck.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

static bool DeletesPair(const char* deleted, char after)
{
    SCNotification scn = { 0, deleted, 1 };
    charAfter = after;
    deleteBacks = 0;
    _HandleDeleteCheck(&scn);
    return deleteBacks == 1;
}

int main()
{
    Settings.AutoCloseBrackets = true;
    CHECK(DeletesPair("[", ']'));
    CHECK(DeletesPair("{", '}'));
    CHECK(DeletesPair("(", ')'));
    CHECK(!DeletesPair("{", ')'));
    CHECK(!DeletesPair("(", '}'));
    CHECK(!DeletesPair("\"", '"'));
    Settings.AutoCloseBrackets = false;
    CHECK(!DeletesPair("{", '}'));
    Settings.AutoCloseQuotes = true;
    CHECK(DeletesPair("\"", '"'));
    if (failures) { return 1; }
    std::puts("Delete-pair checks passed.");
    return 0;
}
