#include "DialogsFakes.h"
#include "DialogsInternal.h"
#include <shellapi.h>
#include <catch_amalgamated.hpp>
#include <string>

namespace {

// An icon task input of the recent-files dialog, released at the end of its scope.
class IconInput {
public:
    explicit IconInput(LPCWSTR path) : input(FileMRUCreateIconInput(path)) { REQUIRE(input); }
    ~IconInput() { FileMRUFreeIconInput(input); }
    IconInput(const IconInput&) = delete;
    IconInput& operator=(const IconInput&) = delete;
    LVITEMW Lookup(bool noFadeHidden) const
    {
        LVITEMW item = {};
        FileMRULookupIcon(input, noFadeHidden, &item);
        return item;
    }
private:
    void* input;
};

std::wstring Executable()
{
    WCHAR path[MAX_PATH];
    REQUIRE(GetModuleFileNameW(nullptr, path, ARRAYSIZE(path)) > 0);
    return path;
}

}

TEST_CASE("A recent file's icon comes from the file, or from its name when it is missing or remote", "[dialogs][mru]")
{
    ResetDialogsFakes();
    CHECK(FileMRUCreateIconInput(nullptr) == nullptr);

    SECTION("An existing file shows the overlay of its shell attributes")
    {
        std::wstring const executable = Executable();
        dialogs.shellAttributes = SFGAO_LINK | SFGAO_SHARE;
        LVITEMW const item = IconInput(executable.c_str()).Lookup(true);
        REQUIRE(dialogs.fileInfoCalls.size() == 1);
        CHECK(dialogs.fileInfoCalls[0].path == executable);
        CHECK((dialogs.fileInfoCalls[0].flags & SHGFI_ATTRIBUTES) != 0);
        CHECK((dialogs.fileInfoCalls[0].flags & SHGFI_USEFILEATTRIBUTES) == 0);
        CHECK((item.mask & LVIF_IMAGE) != 0);
        CHECK((item.state & LVIS_OVERLAYMASK) == INDEXTOOVERLAYMASK(2));
    }
    SECTION("The input keeps its own copy of the path")
    {
        std::wstring const executable = Executable();
        std::wstring changed = executable;
        IconInput const input(changed.c_str());
        changed[0] = L'X';
        input.Lookup(true);
        REQUIRE(dialogs.fileInfoCalls.size() == 1);
        CHECK(dialogs.fileInfoCalls[0].path == executable);
    }
    SECTION("A missing file is looked up by its attributes")
    {
        std::wstring const missing = Executable() + L".missing";
        LVITEMW const item = IconInput(missing.c_str()).Lookup(true);
        REQUIRE(dialogs.fileInfoCalls.size() == 1);
        CHECK((dialogs.fileInfoCalls[0].flags & SHGFI_USEFILEATTRIBUTES) != 0);
        CHECK((dialogs.fileInfoCalls[0].flags & SHGFI_ATTRIBUTES) == 0);
        CHECK((item.mask & LVIF_IMAGE) != 0);
    }
    SECTION("A network path is looked up by its name, without overlay or fading")
    {
        LPCWSTR const path = GENERATE(L"\\\\server\\share\\folder\\document.txt", L"\\\\?\\UNC\\server\\share\\folder\\document.txt");
        CAPTURE(path);
        dialogs.shellAttributes = SFGAO_LINK | SFGAO_SHARE;
        LVITEMW const item = IconInput(path).Lookup(false);
        REQUIRE(dialogs.fileInfoCalls.size() == 1);
        CHECK(dialogs.fileInfoCalls[0].path == L"document.txt");
        CHECK((dialogs.fileInfoCalls[0].flags & SHGFI_USEFILEATTRIBUTES) != 0);
        CHECK((item.state & (LVIS_CUT | LVIS_OVERLAYMASK)) == 0);
    }
}

TEST_CASE("A hidden recent file is faded unless fading is off", "[dialogs][mru]")
{
    ResetDialogsFakes();
    WCHAR directory[MAX_PATH];
    WCHAR file[MAX_PATH];
    DWORD const length = GetTempPathW(ARRAYSIZE(directory), directory);
    REQUIRE((length > 0 && length < ARRAYSIZE(directory)));
    REQUIRE(GetTempFileNameW(directory, L"mru", 0, file));
    REQUIRE(SetFileAttributesW(file, FILE_ATTRIBUTE_HIDDEN));
    {
        IconInput const input(file);
        dialogs.shellAttributes = 0;
        CHECK((input.Lookup(false).state & LVIS_CUT) != 0);
        CHECK((input.Lookup(true).state & LVIS_CUT) == 0);
    }
    CHECK(SetFileAttributesW(file, FILE_ATTRIBUTE_NORMAL));
    CHECK(DeleteFileW(file));
}
