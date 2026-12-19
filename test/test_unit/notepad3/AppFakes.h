#pragma once
// What notepad3_app_tests records and fakes for Notepad3.cpp (see AppFaults.h). Every run of a test case (each section
// and generated value) starts with these defaults, and the product globals are restored after it.
#include "Fakes.h"
#include <shellapi.h>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

struct AppFakes {
    // GetCommandLine's text.
    std::wstring commandLine;
    // Every ShellExecuteExW launch, recorded after onLaunch ran; it fails with launchError. A launch asking for its
    // process gets a fresh event as one.
    struct Launch { std::wstring verb, file, parameters; std::optional<std::wstring> directory; ULONG mask; };
    std::vector<Launch> launches;
    DWORD launchError = ERROR_SUCCESS;
    std::function<void(SHELLEXECUTEINFOW const&)> onLaunch;
    // GetTempPathW's directory, unless it fails with tempPathError.
    std::wstring tempPath;
    DWORD tempPathError = ERROR_SUCCESS;
    // WaitForMultipleObjects' result, and the timeouts it was given.
    DWORD waitResult = WAIT_OBJECT_0;
    std::vector<DWORD> waitTimeouts;
    // Path_CreateFilePath fails with createError, else it creates the file.
    DWORD createError = ERROR_SUCCESS;
    // EditSaveFile's calls; it fails with saveError, and onSave runs during it.
    struct Save { std::wstring path; FileSaveFlags flags; HANDLE target; };
    std::vector<Save> saves;
    DWORD saveError = ERROR_SUCCESS;
    std::function<void(Save const&)> onSave;
    bool loadOnlyIni = false;
    int settingsSaves = 0;
    WININFO placement = { 1, 2, 300, 400, false, 100, 96 };
    // The allocation of Notepad3.cpp that fails, counted from 1; 0 for none.
    int failAllocAt = 0;
    // The recent files list, and how often it was read.
    std::vector<std::wstring> recentFiles;
    int recentReads = 0;
    // The program and current directories; a lookup fails without one.
    std::optional<std::wstring> appDirectory = L"C:\\Program Files\\Notepad3";
    std::optional<std::wstring> currentDirectory = L"C:\\Work";
    // FormatMessageW's text for any error, or its failure without one.
    std::optional<std::wstring> systemMessage = L"System message";
    // CreateProcessW's command lines; the first failProcesses fail with ERROR_ACCESS_DENIED.
    std::vector<std::wstring> processes;
    int failProcesses = 0;
    // The top-level windows EnumWindows walks, and how often it was called.
    std::vector<HWND> windows;
    int windowEnumerations = 0;
    // PathCreateFromUrlW fails, or fills its whole buffer without a terminator.
    bool failUrlConversion = false;
    bool unterminatedUrlConversion = false;
    // The data of every WM_COPYDATA message, which is not sent.
    std::vector<std::vector<BYTE>> copyData;
    int diagnostics = 0;
    // MessageBoxW's texts.
    std::vector<std::wstring> messageBoxes;
    // InfoBoxLng's texts, formatted from AppStrings.rc, and InfoBoxLastError's reports.
    std::vector<std::wstring> messages;
    struct Error { std::wstring context; DWORD error; };
    std::vector<Error> errors;
};

extern AppFakes app;

// A new directory in the temporary folder, removed with its files: a GUID names it, because a crashed run leaves its
// directory and process IDs are reused.
class TemporaryDirectory {
public:
    explicit TemporaryDirectory(std::wstring const& prefix);
    ~TemporaryDirectory();
    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

    std::filesystem::path const path;
};
