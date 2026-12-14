#include "TestMRUIconSupport.h"
#include <stdio.h>
#include <wchar.h>


static int failures;
static int calls;
static UINT seenFlags[8];
static WCHAR seenPaths[8][MAX_PATH];
static DWORD shellAttributes;
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

void DiagLog(const wchar_t* format, ...) { (void)format; }

DWORD_PTR WINAPI TestMRUGetFileInfo(LPCWSTR path, DWORD attributes, SHFILEINFOW* info, UINT size, UINT flags)
{
    (void)attributes;
    (void)size;
    if (calls < 8) {
        seenFlags[calls] = flags;
        StringCchCopyW(seenPaths[calls], ARRAYSIZE(seenPaths[calls]), path);
    }
    ++calls;
    info->iIcon = 0;
    info->dwAttributes = shellAttributes;
    return 1;
}

int main(void)
{
    WCHAR executable[MAX_PATH];
    CHECK(GetModuleFileNameW(NULL, executable, ARRAYSIZE(executable)) > 0);
    WCHAR missing[MAX_PATH];
    CHECK(SUCCEEDED(StringCchPrintfW(missing, ARRAYSIZE(missing), L"%s.missing", executable)));
    void* absent = FileMRUCreateIconInput(missing);
    void* present = FileMRUCreateIconInput(executable);
    void* unc = FileMRUCreateIconInput(L"\\\\server\\share\\folder\\document.txt");
    void* extended = FileMRUCreateIconInput(L"\\\\?\\UNC\\server\\share\\folder\\document.txt");
    CHECK(absent && present && unc && extended);
    if (absent && present && unc && extended) {
        LVITEMW first = { 0 }, second = { 0 }, third = { 0 }, fourth = { 0 };
        FileMRULookupIcon(absent, true, &first);
        shellAttributes = SFGAO_LINK | SFGAO_SHARE;
        FileMRULookupIcon(present, true, &second);
        FileMRULookupIcon(unc, false, &third);
        FileMRULookupIcon(extended, false, &fourth);
        CHECK(calls == 4);
        CHECK((seenFlags[0] & SHGFI_USEFILEATTRIBUTES) && !(seenFlags[0] & SHGFI_ATTRIBUTES));
        CHECK(!(seenFlags[1] & SHGFI_USEFILEATTRIBUTES) && (seenFlags[1] & SHGFI_ATTRIBUTES));
        CHECK(wcscmp(seenPaths[1], executable) == 0);
        CHECK((first.mask & LVIF_IMAGE) && (second.mask & LVIF_IMAGE));
        CHECK((second.state & LVIS_OVERLAYMASK) == INDEXTOOVERLAYMASK(2));
        CHECK((seenFlags[2] & SHGFI_USEFILEATTRIBUTES) && wcscmp(seenPaths[2], L"document.txt") == 0);
        CHECK((seenFlags[3] & SHGFI_USEFILEATTRIBUTES) && wcscmp(seenPaths[3], L"document.txt") == 0);
        CHECK(!(third.state & (LVIS_CUT | LVIS_OVERLAYMASK)) && !(fourth.state & (LVIS_CUT | LVIS_OVERLAYMASK)));
    }
    FileMRUFreeIconInput(extended);
    FileMRUFreeIconInput(unc);
    FileMRUFreeIconInput(absent);
    FileMRUFreeIconInput(present);

    WCHAR tempDir[MAX_PATH], tempFile[MAX_PATH];
    DWORD const tempLength = GetTempPathW(ARRAYSIZE(tempDir), tempDir);
    CHECK(tempLength > 0 && tempLength < ARRAYSIZE(tempDir));
    if (tempLength > 0 && tempLength < ARRAYSIZE(tempDir)) {
        UINT const created = GetTempFileNameW(tempDir, L"mru", 0, tempFile);
        CHECK(created != 0);
        if (created) {
            BOOL const hidden = SetFileAttributesW(tempFile, FILE_ATTRIBUTE_HIDDEN);
            CHECK(hidden);
            if (hidden) {
                void* input = FileMRUCreateIconInput(tempFile);
                CHECK(input != NULL);
                if (input) {
                    LVITEMW faded = { 0 }, unfaded = { 0 };
                    shellAttributes = 0;
                    FileMRULookupIcon(input, false, &faded);
                    FileMRULookupIcon(input, true, &unfaded);
                    CHECK((faded.state & LVIS_CUT) && !(unfaded.state & LVIS_CUT));
                    FileMRUFreeIconInput(input);
                }
            }
            CHECK(SetFileAttributesW(tempFile, FILE_ATTRIBUTE_NORMAL));
            CHECK(DeleteFileW(tempFile));
        }
    }
    if (failures) return 1;
    puts("MRU icon worker tests passed.");
    return 0;
}
