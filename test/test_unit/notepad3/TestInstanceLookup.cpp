#include "AppFakes.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "PathLib.h"
#include <catch_amalgamated.hpp>
#include <wininet.h>
#include <fstream>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace {

WCHAR const instanceClass[] = L"Notepad3LookupTest";
WCHAR const fileNameClass[] = L"Notepad3LookupTestFileName";

// Runs once, when a file-name control is next read.
std::function<void()> onRead;

LRESULT CALLBACK FileNameProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_GETTEXT && onRead) {
        std::exchange(onRead, nullptr)();
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

// Other instances as hidden windows of the main window class, each with its file in the file-name control;
// EnumWindows walks only these.
class InstanceFixture {
public:
    InstanceFixture() : previousClass(s_wchWndClass)
    {
        WNDCLASSW instance{ 0, DefWindowProcW, 0, 0, GetModuleHandleW(nullptr), nullptr, nullptr, nullptr, nullptr, instanceClass };
        WNDCLASSW fileName{ 0, FileNameProc, 0, 0, GetModuleHandleW(nullptr), nullptr, nullptr, nullptr, nullptr, fileNameClass };
        REQUIRE(RegisterClassW(&instance));
        REQUIRE(RegisterClassW(&fileName));
        REQUIRE(SUCCEEDED(StringCchCopyW(s_wchWndClass, ARRAYSIZE(s_wchWndClass), instanceClass)));
        Paths.WorkingDirectory = L"C:\\lookup";
    }
    ~InstanceFixture()
    {
        for (HWND const hwnd : app.windows) { DestroyWindow(hwnd); }
        UnregisterClassW(fileNameClass, GetModuleHandleW(nullptr));
        UnregisterClassW(instanceClass, GetModuleHandleW(nullptr));
        StringCchCopyW(s_wchWndClass, ARRAYSIZE(s_wchWndClass), previousClass.c_str());
        onRead = nullptr;
        s_argFilePath.clear();
    }
    InstanceFixture(const InstanceFixture&) = delete;
    InstanceFixture& operator=(const InstanceFixture&) = delete;

    // An instance holding a file; without one it has no file-name control.
    HWND Instance(std::wstring const& file, bool withFileName = true)
    {
        HWND const hwnd = CreateWindowExW(0, instanceClass, L"", 0, 0, 0, 0, 0, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        REQUIRE(hwnd);
        app.windows.push_back(hwnd);
        if (withFileName) {
            REQUIRE(CreateWindowExW(0, fileNameClass, file.c_str(), WS_CHILD, 0, 0, 0, 0, hwnd,
                                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_FILENAME)), GetModuleHandleW(nullptr), nullptr));
        }
        return hwnd;
    }

private:
    std::wstring const previousClass;
};

}

TEST_CASE("Another instance is found by its file, compared as a path", "[notepad3][instances]")
{
    InstanceFixture fixture;
    fixture.Instance(L"C:\\lookup\\inner.txt");
    HWND const outer = fixture.Instance(L"C:\\lookup\\outer.txt");
    HWND found = nullptr;

    SECTION("The same path")
    {
        CHECK(FindOtherInstance(&found, L"C:\\lookup\\outer.txt") == InstanceLookupResult::Found);
        CHECK(found == outer);
    }
    SECTION("In another case")
    {
        CHECK(FindOtherInstance(&found, L"C:\\LOOKUP\\OUTER.TXT") == InstanceLookupResult::Found);
        CHECK(found == outer);
    }
    SECTION("With dot segments")
    {
        CHECK(FindOtherInstance(&found, L"C:\\lookup\\folder\\..\\outer.txt") == InstanceLookupResult::Found);
        CHECK(found == outer);
    }
    SECTION("Relative to the working directory")
    {
        CHECK(FindOtherInstance(&found, L"outer.txt") == InstanceLookupResult::Found);
        CHECK(found == outer);
    }
    SECTION("Another file")
    {
        found = outer;
        CHECK(FindOtherInstance(&found, L"C:\\lookup\\missing.txt") == InstanceLookupResult::NotFound);
        CHECK(found == nullptr);
    }
    SECTION("No file, without looking")
    {
        found = outer;
        CHECK(FindOtherInstance(&found, L"") == InstanceLookupResult::NotFound);
        CHECK(found == nullptr);
        CHECK(app.windowEnumerations == 0);
    }
}

TEST_CASE("Another instance holding the file under a hard link is found", "[notepad3][instances]")
{
    InstanceFixture fixture;
    TemporaryDirectory const temporary{ L"np3-instances-" };
    std::wstring const file = (temporary.path / L"file.txt").wstring();
    std::wstring const link = (temporary.path / L"link.txt").wstring();
    std::ofstream(file).put('x');
    REQUIRE(CreateHardLinkW(link.c_str(), file.c_str(), nullptr));
    HWND const holder = fixture.Instance(link);
    HWND found = nullptr;
    CHECK(FindOtherInstance(&found, file.c_str()) == InstanceLookupResult::Found);
    CHECK(found == holder);
}

TEST_CASE("An instance without a file-name control is passed over", "[notepad3][instances]")
{
    InstanceFixture fixture;
    fixture.Instance(L"C:\\lookup\\outer.txt", false);
    HWND const outer = fixture.Instance(L"C:\\lookup\\outer.txt");
    HWND found = nullptr;
    CHECK(FindOtherInstance(&found, L"C:\\lookup\\outer.txt") == InstanceLookupResult::Found);
    CHECK(found == outer);
}

TEST_CASE("A lookup made while another one reads an instance finds its own instance", "[notepad3][instances]")
{
    InstanceFixture fixture;
    HWND const inner = fixture.Instance(L"C:\\lookup\\inner.txt");
    HWND const outer = fixture.Instance(L"C:\\lookup\\outer.txt");
    HWND nested = nullptr;
    InstanceLookupResult nestedResult = InstanceLookupResult::Failed;
    onRead = [&] { nestedResult = FindOtherInstance(&nested, L"C:\\lookup\\inner.txt"); };
    HWND found = nullptr;
    CHECK(FindOtherInstance(&found, L"C:\\lookup\\outer.txt") == InstanceLookupResult::Found);
    CHECK(found == outer);
    CHECK(nestedResult == InstanceLookupResult::Found);
    CHECK(nested == inner);
}

TEST_CASE("An instance's file may be as long as a URL and longer, up to the longest path", "[notepad3][instances]")
{
    InstanceFixture fixture;
    std::wstring boundary = L"C:\\lookup\\";
    boundary.resize(INTERNET_MAX_URL_LENGTH - 1, L'x');
    std::wstring longest = L"C:\\lookup\\";
    longest.resize(PATHLONG_MAX_CCH - 1, L'x');
    HWND found = nullptr;

    SECTION("As long as a URL")
    {
        HWND const holder = fixture.Instance(boundary);
        CHECK(FindOtherInstance(&found, boundary.c_str()) == InstanceLookupResult::Found);
        CHECK(found == holder);
    }
    SECTION("One character longer is another file")
    {
        HWND const holder = fixture.Instance(boundary + L"x");
        CHECK(FindOtherInstance(&found, boundary.c_str()) == InstanceLookupResult::NotFound);
        CHECK(FindOtherInstance(&found, (boundary + L"x").c_str()) == InstanceLookupResult::Found);
        CHECK(found == holder);
    }
    SECTION("The longest path")
    {
        HWND const holder = fixture.Instance(longest);
        CHECK(FindOtherInstance(&found, longest.c_str()) == InstanceLookupResult::Found);
        CHECK(found == holder);
    }
}

TEST_CASE("An instance's file longer than a path fails the lookup and is reported, before a later instance matches", "[notepad3][instances]")
{
    InstanceFixture fixture;
    std::wstring tooLong = L"C:\\lookup\\";
    tooLong.resize(PATHLONG_MAX_CCH, L'x');
    fixture.Instance(tooLong);
    fixture.Instance(L"C:\\lookup\\outer.txt");
    HWND found = reinterpret_cast<HWND>(1);

    SECTION("The lookup")
    {
        CHECK(FindOtherInstance(&found, L"C:\\lookup\\outer.txt") == InstanceLookupResult::Failed);
        CHECK(found == nullptr);
    }
    SECTION("A single-file instance loads nothing")
    {
        Flags.bSingleFileInstance = true;
        CHECK_FALSE(FileLoad(L"C:\\lookup\\outer.txt", FLF_DontSave, 0, 0));
    }
    SECTION("A single-file instance starts no window")
    {
        Flags.bSingleFileInstance = true;
        s_argFilePath = L"C:\\lookup\\outer.txt";
        CHECK(ActivatePrevInst(true));
    }
    REQUIRE(app.errors.size() == 1);
    CHECK(app.errors[0].context == L"FindOtherInstance");
    CHECK(app.errors[0].error == ERROR_INSUFFICIENT_BUFFER);
}
