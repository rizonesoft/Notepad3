#include "DialogsFakes.h"
#include "Dialogs.h"
#include "FileJob.h"
#include "resource.h"
#include <catch_amalgamated.hpp>
#include <memory>

TEST_CASE("The wait dialog names the file, and Cancel reaches the job on the next poll", "[dialogs][filejob]")
{
    ResetDialogsFakes();
    std::shared_ptr<void> const release(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
    REQUIRE(release);
    bool const cancel = GENERATE(false, true);
    auto const canceled = std::make_shared<std::atomic<bool>>(false);
    REQUIRE(StartFileJob(L"C:\\work\\document.txt", [release, canceled](const std::atomic<bool>& requested) {
        while (!requested && WaitForSingleObject(release.get(), 10) == WAIT_TIMEOUT) {}
        *canceled = requested.load();
    }));
    dialogs.dialogScript = [&](HWND hwnd) {
        WCHAR text[256] = {};
        GetDlgItemTextW(hwnd, IDC_INFOBOXTEXT, text, ARRAYSIZE(text));
        CHECK(std::wstring(text) == L"Waiting C:\\work\\document.txt");
        SendMessageW(hwnd, WM_COMMAND, IDOK, 0);
        SendMessageW(hwnd, WM_TIMER, 1, 0);
        CHECK(dialogs.ended.empty());
        if (cancel) { SendMessageW(hwnd, WM_COMMAND, IDCANCEL, 0); }
        else { SetEvent(release.get()); }
        ULONGLONG const start = GetTickCount64();
        while (dialogs.ended.empty() && GetTickCount64() - start < 5000) {
            SendMessageW(hwnd, WM_TIMER, 1, 0);
            Sleep(5);
        }
    };
    CHECK(FileJobWaitDlg(L"C:\\work\\document.txt") == IDOK);
    CHECK(*canceled == cancel);
    CHECK(CanStartFileJob(L"C:\\work\\document.txt"));
}
