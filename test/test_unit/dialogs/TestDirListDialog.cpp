#include "DialogsFakes.h"
#include "DialogsInternal.h"
#include <catch_amalgamated.hpp>
#include <string>

namespace {

constexpr int idList = 100;
constexpr int idBrowse = 101;

// A dialog without controls.
struct EmptyDialogTemplate {
    DLGTEMPLATE header;
    WORD menu;
    WORD windowClass;
    WORD title;
};

// The Open With or Favorites dialog on the given setting, hidden; WM_INITDIALOG has run when it returns.
class DirListDialogWindow {
public:
    DirListDialogWindow(LPCWSTR context, std::wstring& setting)
        : data{ nullptr, &setting, &cx, &cy, idList, idBrowse, 0, 0, context, nullptr }
    {
        alignas(4) static const EmptyDialogTemplate dialog = { { WS_POPUP, 0, 0, 0, 0, 100, 100 }, 0, 0, 0 };
        hwnd = CreateDialogIndirectParamW(GetModuleHandleW(nullptr), &dialog.header, nullptr, DirListDlgProc,
                                          reinterpret_cast<LPARAM>(&data));
        REQUIRE(hwnd);
    }
    ~DirListDialogWindow() { DestroyWindow(hwnd); }
    DirListDialogWindow(const DirListDialogWindow&) = delete;
    DirListDialogWindow& operator=(const DirListDialogWindow&) = delete;

    void Browse() { SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(idBrowse, BN_CLICKED), 0); }

private:
    int cx = 0;
    int cy = 0;
    DirListDialog data;
    HWND hwnd = nullptr;
};

// Dialogs.cpp's error format, from DialogsStrings.rc: context|system text|error code.
void CheckReported(LPCWSTR context, DWORD error)
{
    REQUIRE(dialogs.messages.size() == 1);
    std::wstring const& message = dialogs.messages.front();
    CAPTURE(message);
    CHECK(message.starts_with(std::wstring(context) + L"|"));
    CHECK(message.ends_with(L"|" + std::to_wstring(error)));
}

}

TEST_CASE("The directory-list dialogs fill their list from the setting and end when it cannot be filled", "[dialogs][dirlist]")
{
    for (LPCWSTR const context : { L"OpenWithDlg", L"FavoritesDlg" }) {
        CAPTURE(context);
        std::wstring setting = L"C:\\Previous";

        ResetDialogsFakes();
        dialogs.initResult = false;
        {
            DirListDialogWindow window(context, setting);
            CHECK(dialogs.ended == std::vector<INT_PTR>{ IDCANCEL });
            CHECK(dialogs.filled.empty());
            CheckReported(context, ERROR_ACCESS_DENIED);
        }

        ResetDialogsFakes();
        dialogs.fillResult = -1;
        {
            DirListDialogWindow window(context, setting);
            CHECK(dialogs.ended == std::vector<INT_PTR>{ IDCANCEL });
            CHECK(dialogs.filled == std::vector<std::wstring>{ L"C:\\Previous" });
            window.Browse();
            CHECK(dialogs.ended == std::vector<INT_PTR>{ IDCANCEL, IDCANCEL });
            CHECK(dialogs.iconThreads == 0);
            CHECK(dialogs.messages.empty());
        }

        ResetDialogsFakes();
        setting = L"C:\\Previous";
        {
            DirListDialogWindow window(context, setting);
            CHECK(dialogs.filled == std::vector<std::wstring>{ L"C:\\Previous" });
            CHECK(dialogs.iconThreads == 1);
            window.Browse();
            CHECK(setting == L"C:\\Selected");
            CHECK(dialogs.filled == std::vector<std::wstring>{ L"C:\\Previous", L"C:\\Selected" });
            CHECK(dialogs.iconThreads == 2);
            CHECK(dialogs.ended.empty());
            CHECK(dialogs.messages.empty());
        }
    }
}

TEST_CASE("Browsing keeps the directory when cancelled or failed, and reports only the failure", "[dialogs][dirlist]")
{
    ResetDialogsFakes();
    std::wstring setting = L"C:\\Previous";
    DirListDialogWindow window(L"OpenWithDlg", setting);
    dialogs.filled.clear();

    dialogs.browseError = ERROR_CANCELLED;
    window.Browse();
    CHECK(setting == L"C:\\Previous");
    CHECK(dialogs.messages.empty());

    dialogs.browseError = ERROR_OUTOFMEMORY;
    window.Browse();
    CHECK(setting == L"C:\\Previous");
    CheckReported(L"OpenWithDlg", ERROR_OUTOFMEMORY);
    CHECK(dialogs.filled.empty());
    CHECK(dialogs.ended.empty());
}
