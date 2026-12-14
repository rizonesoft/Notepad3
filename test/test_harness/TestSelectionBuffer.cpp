#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>

using DocPos = ptrdiff_t;
static char* s_SelectionBuffer;
static const char* selection = "";
static bool multiSelection;
static bool failReAlloc;

static LPVOID AllocMem(size_t numBytes, DWORD dwFlags) { return HeapAlloc(GetProcessHeap(), dwFlags, numBytes); }
static LPVOID ReAllocMem(LPVOID lpMem, size_t numBytes, DWORD dwFlags) { return failReAlloc ? nullptr : HeapReAlloc(GetProcessHeap(), dwFlags, lpMem, numBytes); }
static size_t SizeOfMem(LPCVOID lpMem) { return lpMem ? HeapSize(GetProcessHeap(), 0, lpMem) : 0; }
static bool Sci_IsMultiOrRectangleSelection() { return multiSelection; }
static size_t SciCall_GetSelText(char* text) { if (text) { std::memcpy(text, selection, std::strlen(selection) + 1); } return std::strlen(selection); }
static void Sci_GetSelectionTextN(char* pBuffer, size_t count) { strncpy_s(pBuffer, count, selection, _TRUNCATE); }

#include "SelectionBuffer.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

static bool Encloses(const char* text, char op, char cl, const char* expected)
{
    selection = text;
    _SaveSelectionToBuffer();
    DocPos const len = _EncloseSelectionBuffer(op, cl);
    return (len == static_cast<DocPos>(std::strlen(expected))) && (std::strcmp(s_SelectionBuffer, expected) == 0);
}

int main()
{
    s_SelectionBuffer = static_cast<char*>(AllocMem(128, HEAP_ZERO_MEMORY));
    CHECK(Encloses("word", '"', '"', "\"word\""));
    CHECK(Encloses("", '(', ')', "()"));
    multiSelection = true;
    CHECK(Encloses("word", '[', ']', "["));
    multiSelection = false;
    char longSelection[300] = {};
    std::memset(longSelection, 'x', sizeof(longSelection) - 1);
    char* const before = s_SelectionBuffer;
    failReAlloc = true;
    // a failed reallocation keeps the buffer and inserts only the typed character
    CHECK(Encloses(longSelection, '{', '}', "{") && s_SelectionBuffer == before);
    failReAlloc = false;
    CHECK(Encloses(longSelection, '{', '}', (std::string("{") + longSelection + "}").c_str()));
    HeapFree(GetProcessHeap(), 0, s_SelectionBuffer);
    if (failures) { return 1; }
    std::puts("Selection buffer checks passed.");
    return 0;
}
