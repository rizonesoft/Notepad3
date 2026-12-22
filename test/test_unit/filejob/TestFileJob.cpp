#include <catch_amalgamated.hpp>
#include "FileJob.h"
#include "../helpers/HelpersFakes.h"
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <string>

static std::function<INT_PTR(LPCWSTR)> waitDialog;
INT_PTR FileJobTestWaitDlg(LPCWSTR path)
{
    REQUIRE(waitDialog);
    return waitDialog(path);
}

namespace {

std::atomic<bool> const notCanceled = false;

// A pipe whose read blocks until data arrives: a stand-in for a share that does not answer.
struct BlockedPipe {
    BlockedPipe() { REQUIRE(CreatePipe(&read, &write, nullptr, 0)); }
    ~BlockedPipe()
    {
        Release();
        CloseHandle(read);
    }
    void Release()
    {
        if (write) { CloseHandle(write); }
        write = nullptr;
    }
    HANDLE read = nullptr;
    HANDLE write = nullptr;
};

struct JobFixture {
    ~JobFixture()
    {
        waitDialog = nullptr;
        ULONGLONG const start = GetTickCount64();
        while (IsFileJobRunning() && GetTickCount64() - start < 10000) { Sleep(10); }
        CHECK_FALSE(IsFileJobRunning());
    }
};

INT_PTR PollUntilEnd(bool cancel)
{
    for (;;) {
        FileJobPoll const poll = PollFileJob(cancel);
        if (poll != FileJobPoll::Running) { return poll == FileJobPoll::Ended ? IDOK : IDCANCEL; }
        Sleep(10);
    }
}

struct TemporaryFile {
    TemporaryFile()
    {
        static int counter = 0;
        folder = std::filesystem::temp_directory_path() /
            (L"np3-commit-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(++counter));
        REQUIRE(std::filesystem::create_directory(folder));
        path = (folder / L"document.txt").wstring();
    }
    ~TemporaryFile()
    {
        SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
        std::error_code ignored;
        std::filesystem::remove_all(folder, ignored);
    }
    void Write(std::string const& text) const { std::ofstream(path.c_str(), std::ios::binary) << text; }
    std::string Read() const
    {
        std::ifstream stream(path.c_str(), std::ios::binary);
        return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
    }
    size_t Files() const
    {
        return static_cast<size_t>(std::distance(std::filesystem::directory_iterator(folder), std::filesystem::directory_iterator()));
    }
    WIN32_FILE_ATTRIBUTE_DATA State() const
    {
        WIN32_FILE_ATTRIBUTE_DATA state = {};
        REQUIRE(GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &state));
        return state;
    }
    std::filesystem::path folder;
    std::wstring path;
};

void Fill(FileCommit& commit, TemporaryFile const& file, const char* text)
{
    commit.path = file.path;
    commit.data = text;
    commit.size = strlen(text);
}

struct WriteHook {
    ~WriteHook() { writeFileHook = nullptr; flushFileBuffersHook = nullptr; }
};

}

TEST_CASE("A quick file job ends without a dialog on another thread", "[filejob]")
{
    JobFixture fixture;
    auto const thread = std::make_shared<DWORD>(0);
    CHECK(RunFileJob(L"C:\\file.txt", [thread](const std::atomic<bool>&) { *thread = GetCurrentThreadId(); }));
    CHECK(*thread != 0);
    CHECK(*thread != GetCurrentThreadId());
    CHECK_FALSE(IsFileJobRunning());
}

TEST_CASE("A slow file job shows the dialog and only one job runs", "[filejob]")
{
    JobFixture fixture;
    BlockedPipe pipe;
    int dialogs = 0;
    waitDialog = [&](LPCWSTR path) -> INT_PTR {
        ++dialogs;
        CHECK(std::wstring(path) == L"C:\\file.txt");
        CHECK(IsWaitingForFileJob());
        CHECK_FALSE(CanStartFileJob(L"C:\\file.txt"));
        CHECK_FALSE(StartFileJob(L"Q:\\other.txt", [](const std::atomic<bool>&) {}));
        CHECK_FALSE(WaitForFileJob(0));
        pipe.Release();
        return PollUntilEnd(false);
    };
    CHECK(RunFileJob(L"C:\\file.txt", [read = pipe.read](const std::atomic<bool>&) {
        char byte;
        DWORD count;
        (void)ReadFile(read, &byte, 1, &count, nullptr);
    }));
    CHECK(dialogs == 1);
    CHECK_FALSE(IsWaitingForFileJob());
}

TEST_CASE("Cancel ends a blocked read, also one that starts later", "[filejob]")
{
    JobFixture fixture;
    BlockedPipe pipe;
    DWORD const delay = GENERATE(0, 700);
    waitDialog = [](LPCWSTR) { return PollUntilEnd(true); };
    struct Result { bool canceled = false; DWORD error = ERROR_SUCCESS; };
    auto const result = std::make_shared<Result>();
    CHECK(RunFileJob(L"C:\\file.txt", [read = pipe.read, delay, result](const std::atomic<bool>& canceled) {
        Sleep(delay);
        char byte;
        DWORD count;
        if (!ReadFile(read, &byte, 1, &count, nullptr)) { result->error = GetLastError(); }
        result->canceled = canceled;
    }));
    CHECK(result->canceled);
    CHECK(result->error == ERROR_OPERATION_ABORTED);
}

TEST_CASE("A job that ignores Cancel is given up and blocks its drive", "[filejob]")
{
    JobFixture fixture;
    std::shared_ptr<void> const release(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
    REQUIRE(release);
    waitDialog = [](LPCWSTR) { return PollUntilEnd(true); };
    CHECK_FALSE(RunFileJob(L"\\\\server\\share\\file.txt", [release](const std::atomic<bool>&) { WaitForSingleObject(release.get(), 10000); }));
    CHECK(IsFileJobRunning());
    CHECK_FALSE(IsWaitingForFileJob());
    CHECK(WaitForFileJob()); // the given-up job is not waited for again
    CHECK_FALSE(CanStartFileJob(L"\\\\server\\share\\file.txt"));
    CHECK_FALSE(CanStartFileJob(L"\\\\other\\share\\file.txt"));
    CHECK_FALSE(RunFileJob(L"\\\\server\\share\\file.txt", [](const std::atomic<bool>&) { FAIL("started"); }));

    WCHAR windows[MAX_PATH] = {};
    REQUIRE(GetWindowsDirectoryW(windows, ARRAYSIZE(windows)) > 0);
    auto const ran = std::make_shared<bool>(false);
    CHECK(RunFileJob(windows, [ran](const std::atomic<bool>&) { *ran = true; }));
    CHECK(*ran);

    SetEvent(release.get());
    ULONGLONG const start = GetTickCount64();
    while (IsFileJobRunning() && GetTickCount64() - start < 5000) { Sleep(10); }
    CHECK(CanStartFileJob(L"\\\\server\\share\\file.txt"));
}

TEST_CASE("Without a dialog the wait lasts until the job ends", "[filejob]")
{
    JobFixture fixture;
    waitDialog = [](LPCWSTR) -> INT_PTR { return -1; };
    auto const ended = std::make_shared<bool>(false);
    CHECK(RunFileJob(L"C:\\file.txt", [ended](const std::atomic<bool>&) { Sleep(800); *ended = true; }));
    CHECK(*ended);
}

TEST_CASE("A commit writes the bytes and reports the file's state", "[filejob][commit]")
{
    TemporaryFile file;
    FileCommit commit;
    commit.atomic = GENERATE(false, true);
    std::string expected = "text";
    Fill(commit, file, "text");
    SECTION("A missing file") {}
    SECTION("A longer file") { file.Write("previous contents"); }
    SECTION("With a BOM") { commit.bom = "\xEF\xBB\xBF"; expected = "\xEF\xBB\xBF" "text"; }
    SECTION("An empty document") { file.Write("previous contents"); Fill(commit, file, ""); expected.clear(); }
    CommitFile(commit, notCanceled);
    CHECK(commit.succeeded);
    CHECK(commit.error == ERROR_SUCCESS);
    CHECK(file.Read() == expected);
    CHECK(file.Files() == 1);
    REQUIRE(commit.state);
    CHECK(SameFileWatchState(*commit.state, file.State()));
}

TEST_CASE("A commit keeps the time stamp on request", "[filejob][commit]")
{
    TemporaryFile file;
    file.Write("original");
    std::filesystem::last_write_time(file.path, std::filesystem::last_write_time(file.path) - std::chrono::hours(24));
    WIN32_FILE_ATTRIBUTE_DATA const before = file.State();
    FileCommit commit;
    commit.atomic = GENERATE(false, true);
    commit.preserveTimeStamp = GENERATE(false, true);
    Fill(commit, file, "text");
    CommitFile(commit, notCanceled);
    REQUIRE(commit.succeeded);
    WIN32_FILE_ATTRIBUTE_DATA const after = file.State();
    CHECK((CompareFileTime(&after.ftLastWriteTime, &before.ftLastWriteTime) == 0) == commit.preserveTimeStamp);
}

TEST_CASE("An automatic commit writes neither a read-only nor a changed file", "[filejob][commit]")
{
    TemporaryFile file;
    file.Write("original");
    FileCommit commit;
    commit.atomic = GENERATE(false, true);
    commit.automatic = true;
    commit.expected = file.State();
    Fill(commit, file, "text");
    DWORD error = ERROR_SUCCESS;
    std::string expected = "text";
    SECTION("The expected file") {}
    SECTION("A changed file") { file.Write("changed elsewhere"); error = ERROR_FILE_INVALID; expected = "changed elsewhere"; }
    SECTION("A read-only file") {
        REQUIRE(SetFileAttributesW(file.path.c_str(), FILE_ATTRIBUTE_READONLY));
        error = ERROR_FILE_READ_ONLY;
        expected = "original";
    }
    SECTION("A missing file") { std::filesystem::remove(file.path); }
    CommitFile(commit, notCanceled);
    CHECK(commit.error == error);
    CHECK(commit.changed == (error == ERROR_FILE_INVALID));
    CHECK(file.Read() == expected);
    CHECK(file.Files() == 1);
}

TEST_CASE("A canceled commit leaves the file", "[filejob][commit]")
{
    TemporaryFile file;
    file.Write("original");
    FileCommit commit;
    Fill(commit, file, "text");
    std::atomic<bool> canceled = false;
    WriteHook hook;
    SECTION("Before a direct write") { canceled = true; }
    SECTION("Before an atomic write") { commit.atomic = true; canceled = true; }
    SECTION("During the write of the temporary file") {
        commit.atomic = true;
        writeFileHook = [&](HANDLE handle, LPCVOID data, DWORD size, LPDWORD written, LPOVERLAPPED overlapped) -> BOOL {
            canceled = true;
            return WriteFile(handle, data, size, written, overlapped);
        };
    }
    CommitFile(commit, canceled);
    CHECK_FALSE(commit.succeeded);
    CHECK(commit.error == ERROR_OPERATION_ABORTED);
    CHECK(file.Read() == "original");
    CHECK(file.Files() == 1);
}

TEST_CASE("A failed commit reports the step that failed", "[filejob][commit]")
{
    TemporaryFile file;
    file.Write("original");
    FileCommit commit;
    commit.atomic = true;
    Fill(commit, file, "text");
    WriteHook hook;
    DWORD error = ERROR_DISK_FULL;
    SECTION("The write, although the flush succeeds") {
        writeFileHook = [](HANDLE, LPCVOID, DWORD, LPDWORD written, LPOVERLAPPED) -> BOOL {
            *written = 0;
            SetLastError(ERROR_DISK_FULL);
            return FALSE;
        };
        flushFileBuffersHook = [](HANDLE) -> BOOL { SetLastError(ERROR_SUCCESS); return TRUE; };
    }
    SECTION("The flush") {
        flushFileBuffersHook = [](HANDLE) -> BOOL { SetLastError(ERROR_WRITE_FAULT); return FALSE; };
        error = ERROR_WRITE_FAULT;
    }
    SECTION("The folder is missing") {
        commit.path = (file.folder / L"missing" / L"document.txt").wstring();
        error = ERROR_PATH_NOT_FOUND;
    }
    CommitFile(commit, notCanceled);
    CHECK_FALSE(commit.succeeded);
    CHECK(commit.error == error);
    CHECK_FALSE(commit.state);
    CHECK(file.Read() == "original");
    CHECK(file.Files() == 1);
}
