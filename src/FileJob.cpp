// encoding: UTF-8
#include "FileJob.h"
#include <cstring>
#include <exception>
#include <memory>
#include <objbase.h>
#include <process.h>
#include <utility>
#include "Dialogs.h"
#include "PathLib.h"

namespace {

constexpr DWORD FILE_JOB_QUIET_WAIT_MS = 500;
constexpr ULONGLONG FILE_JOB_CANCEL_GRACE_MS = 2000;

struct FileJob {
    std::wstring path;
    FileJobWork work;
    bool writes = false;
    std::atomic<bool> canceled = false;
    SRWLOCK cancelLock = SRWLOCK_INIT;
    bool mustFinish = false; // guarded by cancelLock: Cancel leaves its I/O alone
};

struct FileJobSlot {
    std::shared_ptr<FileJob> job;
    HandlePtr thread;
};

FileJobSlot s_running;
FileJobSlot s_givenUp;
ULONGLONG s_cancelStarted = 0;
bool s_waiting = false;
thread_local FileJob* t_job = nullptr; // the worker's own job

bool HasEnded(FileJobSlot& slot)
{
    if (slot.job && WaitForSingleObject(slot.thread.get(), 0) == WAIT_OBJECT_0) {
        slot = {};
    }
    return !slot.job;
}

// 0 for a network path, without asking the network.
WCHAR LocalDriveLetter(LPCWSTR path)
{
    if (wcsncmp(path, L"\\\\?\\", 4) == 0) { path += 4; }
    if (!path[0] || path[1] != L':') { return 0; }
    WCHAR const root[] = { path[0], L':', L'\\', L'\0' };
    UINT const type = GetDriveTypeW(root);
    if (type == DRIVE_REMOTE || type == DRIVE_NO_ROOT_DIR || type == DRIVE_UNKNOWN) { return 0; }
    return static_cast<WCHAR>(path[0] & ~0x20);
}

unsigned int WINAPI FileJobThread(LPVOID parameter) noexcept
{
    std::set_terminate(FatalTerminateHandler);
    std::unique_ptr<std::shared_ptr<FileJob>> const job(static_cast<std::shared_ptr<FileJob>*>(parameter));
    bool const com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)); // path normalization resolves shell links
    t_job = job->get();
    t_job->work(t_job->canceled);
    t_job->work = nullptr; // its data is not kept until the window's thread next asks about the job
    if (com) { CoUninitialize(); }
    return 0;
}

}

// Called before the work damages its file: a later Cancel only ends the wait. False if the job is already canceled.
static bool KeepFileJobRunning(const std::atomic<bool>& canceled)
{
    if (!t_job) { return !canceled; }
    AcquireSRWLockExclusive(&t_job->cancelLock);
    t_job->mustFinish = !canceled;
    bool const keeps = t_job->mustFinish;
    ReleaseSRWLockExclusive(&t_job->cancelLock);
    return keeps;
}

bool CanStartFileJob(LPCWSTR path)
{
    if (!HasEnded(s_running)) { return false; }
    if (HasEnded(s_givenUp)) { return true; }
    WCHAR const drive = LocalDriveLetter(path);
    return drive && drive != LocalDriveLetter(s_givenUp.job->path.c_str());
}

bool StartFileJob(LPCWSTR path, FileJobWork work, bool writes)
{
    if (!CanStartFileJob(path)) { return false; }
    auto job = std::make_shared<FileJob>();
    job->path = path;
    job->work = std::move(work);
    job->writes = writes;
    auto parameter = std::make_unique<std::shared_ptr<FileJob>>(job);
    auto const thread = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, FileJobThread, parameter.get(), 0, nullptr));
    if (!thread) { return false; }
    (void)parameter.release(); // the thread's
    s_running = { std::move(job), HandlePtr(thread) };
    return true;
}

bool IsFileWriteRunning()
{
    return (!HasEnded(s_running) && s_running.job->writes) || (!HasEnded(s_givenUp) && s_givenUp.job->writes);
}

bool IsWaitingForFileJob() { return s_waiting; }

bool WaitForFileJob(DWORD timeout)
{
    if (s_running.job) { WaitForSingleObject(s_running.thread.get(), timeout); }
    return HasEnded(s_running);
}

bool WaitForFileJob()
{
    if (WaitForFileJob(FILE_JOB_QUIET_WAIT_MS)) { return true; }
    bool const wasWaiting = std::exchange(s_waiting, true); // the dialog's messages can start another wait
    std::wstring const path = s_running.job->path;
    INT_PTR const answer = FileJobWaitDlg(path.c_str());
    s_waiting = wasWaiting;
    if (answer == IDOK || answer == IDCANCEL) { return answer == IDOK; }
    return WaitForFileJob(INFINITE); // the dialog could not be shown
}

bool RunFileJob(LPCWSTR path, FileJobWork work, bool writes)
{
    if (!WaitForFileJob() || !CanStartFileJob(path)) { return false; }
    if (StartFileJob(path, work, writes)) { return WaitForFileJob(); }
    work(false); // no thread
    return true;
}

FileJobPoll PollFileJob(bool cancel)
{
    if (HasEnded(s_running)) { return FileJobPoll::Ended; }
    if (!cancel) { return FileJobPoll::Running; }
    AcquireSRWLockExclusive(&s_running.job->cancelLock);
    if (!s_running.job->canceled.exchange(true)) { s_cancelStarted = GetTickCount64(); }
    if (!s_running.job->mustFinish) { CancelSynchronousIo(s_running.thread.get()); }
    ReleaseSRWLockExclusive(&s_running.job->cancelLock);
    if (GetTickCount64() - s_cancelStarted < FILE_JOB_CANCEL_GRACE_MS) { return FileJobPoll::Running; }
    if (HasEnded(s_givenUp)) { s_givenUp = std::exchange(s_running, {}); }
    return FileJobPoll::GivenUp;
}

//=============================================================================
//
//  OpenFileRead(), ReadFileData()
//
static DWORD _OpenFileRead(FileRead& read)
{
    LPCWSTR const path = read.path.c_str();
    read.file = MakeHandlePtr(Path_CreateFilePath(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                                  FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (!read.file) { return GetLastError(); }
    WIN32_FILE_ATTRIBUTE_DATA current;
    read.state.dwFileAttributes = Path_QueryAttributesPath(path, &current) == ERROR_SUCCESS ? current.dwFileAttributes : INVALID_FILE_ATTRIBUTES;
    read.hasWriteTime = GetFileTime(read.file.get(), nullptr, nullptr, &read.state.ftLastWriteTime);
    LARGE_INTEGER size = {};
    if (!GetFileSizeEx(read.file.get(), &size)) { return GetLastError(); }
    read.state.nFileSizeHigh = static_cast<DWORD>(size.HighPart);
    read.state.nFileSizeLow = size.LowPart;
    return ERROR_SUCCESS;
}

static DWORD _ReadFileData(FileRead& read)
{
    auto const fileSize = static_cast<size_t>(read.FileSize());
    read.data.reset(static_cast<char*>(AllocMem(fileSize + 2, HEAP_ZERO_MEMORY)));
    if (!read.data) { return ERROR_NOT_ENOUGH_MEMORY; }
    SetLastError(ERROR_SUCCESS);
    if (ReadFileXL(read.file.get(), read.data.get(), fileSize, &read.size)) { return ERROR_SUCCESS; }
    DWORD const error = GetLastError();
    return error ? error : ERROR_HANDLE_EOF; // the file shrank
}

void OpenFileRead(FileRead& read, const std::atomic<bool>& canceled)
{
    read.error = _OpenFileRead(read);
    if (canceled) { read.error = ERROR_OPERATION_ABORTED; }
    if (read.error) { read.file.reset(); }
}

void ReadFileData(FileRead& read, const std::atomic<bool>& canceled)
{
    read.error = _ReadFileData(read);
    if (canceled) { read.error = ERROR_OPERATION_ABORTED; }
    read.file.reset();
}

//=============================================================================
//
//  CommitFile()
//
bool _PrepareAtomicSaveTemporaryFile(LPCWSTR file, LPWSTR tempFile)
{
    std::wstring const directory(Path_DirectoryViewText(file));
    return !directory.empty() && GetTempFileNameW(directory.c_str(), L"NP3", 0, tempFile);
}

static HandlePtr _OpenSaveTarget(LPCWSTR path, DWORD* error)
{
    auto const open = [&](DWORD attributes) {
        HandlePtr file = MakeHandlePtr(Path_CreateFilePath(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                                           nullptr, OPEN_ALWAYS, attributes, nullptr));
        *error = file ? ERROR_SUCCESS : GetLastError();
        return file;
    };
    HandlePtr file = open(FILE_ATTRIBUTE_NORMAL);
    if (!file) {
        // a hidden or system file opens only with these attributes given
        DWORD const attributes = Path_GetFileAttributesPath(path);
        if (attributes != INVALID_FILE_ATTRIBUTES) {
            file = open(FILE_ATTRIBUTE_NORMAL | (attributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)));
        }
    }
    return file;
}

static DWORD _WriteCommitData(HANDLE file, const FileCommit& commit)
{
    if (commit.size == 0) {
        return SetEndOfFile(file) ? ERROR_SUCCESS : GetLastError();
    }
    SetEndOfFile(file);
    auto const bomSize = static_cast<DWORD>(strlen(commit.bom));
    DWORD bomWritten = 0;
    if (bomSize && !WriteFile(file, commit.bom, bomSize, &bomWritten, nullptr)) { return GetLastError(); }
    if (bomWritten != bomSize) { return ERROR_WRITE_FAULT; }
    // its flush is the single sync point after all writes
    FileWriteXLResult const result = WriteFileXLWithResult(file, commit.data, commit.size);
    if (result.Succeeded(commit.size)) { return ERROR_SUCCESS; }
    if (result.writeError) { return result.writeError; }
    return result.flushError ? result.flushError : ERROR_WRITE_FAULT;
}

static DWORD _ReplaceSaveTarget(LPCWSTR path, LPCWSTR tempFile)
{
    // ReplaceFile keeps ACLs, alternate data streams and the creation time.
    // A failed query tries it too: only a missing target needs the move.
    WIN32_FILE_ATTRIBUTE_DATA original;
    if ((Path_QueryAttributesPath(path, &original) != ERROR_SUCCESS || original.dwFileAttributes != INVALID_FILE_ATTRIBUTES) &&
        Path_ReplaceFilePath(path, tempFile)) {
        return ERROR_SUCCESS;
    }
    return Path_MoveFileExPath(tempFile, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) ? ERROR_SUCCESS : GetLastError();
}

static DWORD _CommitFile(FileCommit& commit, const std::atomic<bool>& canceled)
{
    LPCWSTR const path = commit.path.c_str();
    if (commit.automatic) {
        WIN32_FILE_ATTRIBUTE_DATA current;
        DWORD const queried = Path_QueryAttributesPath(path, &current);
        if (queried != ERROR_SUCCESS) { return queried; }
        if (current.dwFileAttributes != INVALID_FILE_ATTRIBUTES) {
            if (IsReadOnly(current.dwFileAttributes)) { return ERROR_FILE_READ_ONLY; }
            if (commit.expected && !SameFileWatchState(*commit.expected, current)) {
                commit.changed = true;
                return ERROR_FILE_INVALID;
            }
        }
    }

    FILETIME modTime = {};
    bool haveModTime = false;
    WCHAR tempFile[MAX_PATH_EXPLICIT + 1] = { L'\0' };
    HandlePtr file;
    bool useTempFile = commit.atomic && !commit.target;
    if (useTempFile) {
        if (commit.preserveTimeStamp) {
            HandlePtr const original = MakeHandlePtr(Path_CreateFilePath(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                                                         OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
            haveModTime = original && GetFileTime(original.get(), nullptr, nullptr, &modTime);
        }
        useTempFile = !canceled && _PrepareAtomicSaveTemporaryFile(path, tempFile);
        if (useTempFile) {
            file = MakeHandlePtr(CreateFileW(tempFile, GENERIC_READ | GENERIC_WRITE, 0, nullptr, TRUNCATE_EXISTING,
                                             FILE_ATTRIBUTE_NORMAL, nullptr));
            if (!file) {
                DeleteFileW(tempFile);
                useTempFile = false;
            }
        }
    }
    DWORD error = ERROR_SUCCESS;
    if (!file && !commit.target) {
        // A canceled save must not go on to truncate the target.
        if (canceled) { return ERROR_OPERATION_ABORTED; }
        file = _OpenSaveTarget(path, &error);
        if (!file) { return error; }
    }
    HANDLE const output = commit.target ? commit.target : file.get();
    if (commit.preserveTimeStamp && !haveModTime) {
        haveModTime = GetFileTime(output, nullptr, nullptr, &modTime);
    }

    bool const mayWrite = useTempFile ? !canceled : KeepFileJobRunning(canceled); // a direct write empties the file first
    error = mayWrite ? _WriteCommitData(output, commit) : ERROR_OPERATION_ABORTED;
    if (haveModTime) { SetFileTime(output, nullptr, nullptr, &modTime); }
    file.reset();

    if (useTempFile) {
        if (error == ERROR_SUCCESS) {
            error = KeepFileJobRunning(canceled) ? _ReplaceSaveTarget(path, tempFile) : ERROR_OPERATION_ABORTED;
        }
        if (error != ERROR_SUCCESS) { DeleteFileW(tempFile); }
    }
    return error;
}

void CommitFile(FileCommit& commit, const std::atomic<bool>& canceled)
{
    commit.error = _CommitFile(commit, canceled);
    commit.succeeded = commit.error == ERROR_SUCCESS;
    WIN32_FILE_ATTRIBUTE_DATA state;
    if (commit.succeeded && Path_QueryAttributesPath(commit.path.c_str(), &state) == ERROR_SUCCESS &&
        state.dwFileAttributes != INVALID_FILE_ATTRIBUTES) {
        commit.state = state;
    }
}
