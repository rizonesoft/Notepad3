// encoding: UTF-8
#pragma once
#include "TargetVersion.h"
#include <atomic>
#include <functional>
#include <optional>
#include <string>
#include "Helpers.h"

// One file operation at a time on a worker thread; every function here except CommitFile is for the window's thread.
// The work owns its inputs and results: a wait can be given up while the work still uses them.
using FileJobWork = std::function<void(const std::atomic<bool>& canceled)>;

enum class FileJobPoll { Running, Ended, GivenUp };

// False while a job runs, or a given-up one unless path is on another local drive.
[[nodiscard]] bool CanStartFileJob(LPCWSTR path);
[[nodiscard]] bool StartFileJob(LPCWSTR path, FileJobWork work);
// Also true for a given-up job whose thread has not ended.
[[nodiscard]] bool IsFileJobRunning();
// Messages are dispatched during a wait: callers that load or save must return at once.
[[nodiscard]] bool IsWaitingForFileJob();
// Shows a dialog with Cancel if the job is slow; false if the user gave it up.
[[nodiscard]] bool WaitForFileJob();
// Waits without a dialog; false on timeout.
[[nodiscard]] bool WaitForFileJob(DWORD timeout);
// Starts a job and waits. False if it could not start or was given up: its results must not be read then.
[[nodiscard]] bool RunFileJob(LPCWSTR path, FileJobWork work);
// For the wait dialog. A cancel is repeated on every poll: one that arrives between two I/O calls is lost.
FileJobPoll PollFileJob(bool cancel);

struct FileCommit {
    std::wstring path;
    const char* bom = "";
    HeapMemPtr<char[]> buffer; // owns data; empty when data is the editor's memory
    const char* data = nullptr;
    size_t size = 0;
    bool atomic = false;
    bool preserveTimeStamp = false;
    HANDLE target = nullptr; // an open handle to write through instead of opening path
    // An automatic save writes neither a read-only file nor one that differs from expected.
    bool automatic = false;
    std::optional<WIN32_FILE_ATTRIBUTE_DATA> expected;

    bool succeeded = false;
    bool changed = false;
    DWORD error = ERROR_SUCCESS;
    std::optional<WIN32_FILE_ATTRIBUTE_DATA> state; // the existing file after the write
    std::atomic<bool> done = false; // set by a background save's work

    bool OwnsData() const noexcept { return buffer || size == 0; }
};

void CommitFile(FileCommit& commit, const std::atomic<bool>& canceled);

// Creates the temporary file of an atomic save in the file's directory; tempFile holds MAX_PATH characters.
bool _PrepareAtomicSaveTemporaryFile(LPCWSTR file, LPWSTR tempFile);

inline bool SameFileWatchState(const WIN32_FILE_ATTRIBUTE_DATA& a, const WIN32_FILE_ATTRIBUTE_DATA& b)
{
    return a.nFileSizeLow == b.nFileSizeLow && a.nFileSizeHigh == b.nFileSizeHigh &&
        CompareFileTime(&a.ftLastWriteTime, &b.ftLastWriteTime) == 0;
}
