#include "PathLibFakes.h"
#include "PathLib.h"
#include <catch_amalgamated.hpp>
#include <shlobj.h>
#include <filesystem>
#include <string>
#include <string_view>

namespace {

std::wstring TempDirectory()
{
    WCHAR temp[MAX_PATH];
    DWORD const length = GetTempPathW(ARRAYSIZE(temp), temp);
    REQUIRE(length > 0);
    REQUIRE(length < ARRAYSIZE(temp));
    return temp;
}

// A base directory that does not exist.
std::wstring Base()
{
    return TempDirectory() + L"np3-pathlib-" + std::to_wstring(GetCurrentProcessId());
}

size_t LongPathName(std::wstring& path)
{
    return Path_GetLongPathNameText(path) == ERROR_SUCCESS ? path.length() : 0;
}

}

TEST_CASE("The attribute wrappers query the path as given, prefixed when it is long", "[pathlib][files]")
{
    TestSetBasicAttributeMode(1);
    CHECK(Path_GetFileAttributesPath(L"C:\\folder\\file.txt") == FILE_ATTRIBUTE_HIDDEN);
    CHECK(std::wstring_view(TestAttributePath()) == L"C:\\folder\\file.txt");
    TestSetBasicAttributeMode(2);
    CHECK(Path_GetFileAttributesPath(L"C:\\folder\\file.txt") == INVALID_FILE_ATTRIBUTES);
    TestSetBasicAttributeMode(0);

    // a short path, drive paths of 259, 260 and 300 characters, a long UNC path, and long prefixed paths
    WCHAR attributeInputs[7][320] = {
        L"C:\\folder\\file.txt", L"C:\\", L"C:\\", L"C:\\", L"\\\\server\\share\\",
        L"\\\\?\\C:\\", L"\\\\.\\device\\"
    };
    for (int input = 1; input < 7; ++input) {
        size_t const start = wcslen(attributeInputs[input]);
        size_t const length = input == 1 ? 259 : input == 2 ? 260 : 300;
        for (size_t i = start; i < length; ++i) attributeInputs[input][i] = L'a';
        attributeInputs[input][length] = L'\0';
    }
    for (int input = 0; input < 7; ++input) {
        CAPTURE(input);
        TestSetAttributeMode(1);
        WIN32_FILE_ATTRIBUTE_DATA rawData = {};
        CHECK(Path_GetFileAttributesExPath(attributeInputs[input], GetFileExInfoStandard, &rawData));
        std::wstring const queried = TestAttributePath();
        std::wstring_view const given = attributeInputs[input];
        CHECK(rawData.nFileSizeLow == 17);
        if (input <= 1 || input >= 5) {
            CHECK(queried == given);
        } else if (input <= 3) {
            CHECK((queried == given || queried == L"\\\\?\\" + std::wstring(given)));
        } else {
            CHECK((queried == given || queried == L"\\\\?\\UNC\\" + std::wstring(given.substr(2))));
        }
        TestSetAttributeMode(2);
        CHECK_FALSE(Path_GetFileAttributesExPath(attributeInputs[input], GetFileExInfoStandard, &rawData));
    }
}

TEST_CASE("Path_QueryAttributesPath reports a missing path as attributes and an invalid name as an error", "[pathlib][files]")
{
    std::wstring const temp = TempDirectory();
    WIN32_FILE_ATTRIBUTE_DATA queryData = {};
    CHECK(Path_QueryAttributesPath(temp.c_str(), &queryData) == ERROR_SUCCESS);
    CHECK(IsExistingDirectory(queryData.dwFileAttributes));
    std::wstring missing = temp + L"np3-missing-7f3a\\file.txt";
    CHECK(Path_QueryAttributesPath(missing.c_str(), &queryData) == ERROR_SUCCESS);
    CHECK(queryData.dwFileAttributes == INVALID_FILE_ATTRIBUTES);
    missing.resize(missing.size() - wcslen(L"\\file.txt"));
    CHECK(Path_QueryAttributesPath(missing.c_str(), &queryData) == ERROR_SUCCESS);
    CHECK(queryData.dwFileAttributes == INVALID_FILE_ATTRIBUTES);
    CHECK(Path_QueryAttributesPath(L"C:\\invalid<name", &queryData) == ERROR_INVALID_NAME);
}

TEST_CASE("Without the long-path opt-in a long path gets the \\\\?\\ prefix", "[pathlib][files]")
{
    std::wstring const tail = std::wstring(MAX_PATH, L'x');
    WCHAR cwd[MAX_PATH];
    DWORD const cwdLength = GetCurrentDirectoryW(ARRAYSIZE(cwd), cwd);
    REQUIRE(cwdLength > 0);
    REQUIRE(cwdLength < ARRAYSIZE(cwd));
    std::wstring const cwdSlash = std::wstring(cwd) + (cwd[cwdLength - 1] == L'\\' ? L"" : L"\\");
    struct Case { int optIn; bool failResolve; std::wstring input; std::wstring result; } const cases[] = {
        { 2, false, L"C:\\dir\\" + tail, L"\\\\?\\C:\\dir\\" + tail },
        { 2, false, L"\\\\server\\share\\" + tail, L"\\\\?\\UNC\\server\\share\\" + tail },
        { 2, false, L"rel\\" + tail, L"\\\\?\\" + cwdSlash + L"rel\\" + tail },
        { 2, false, L"\\\\?\\C:\\dir\\" + tail, L"\\\\?\\C:\\dir\\" + tail },
        { 2, false, L"C:\\dir\\short", L"C:\\dir\\short" },
        { 2, true, L"C:\\dir\\" + tail, L"C:\\dir\\" + tail },
        { 1, false, L"C:\\dir\\" + tail, L"C:\\dir\\" + tail },
    };
    for (Case const& c : cases) {
        CAPTURE(c.input.substr(0, 20), c.optIn, c.failResolve);
        TestSetOptInMode(c.optIn);
        TestFailFullPath(c.failResolve);
        std::wstring path = c.input;
        CHECK(Path_CanonicalizeText(path, nullptr) == ERROR_SUCCESS);
        CHECK(path == c.result);
    }
    // The wrappers resolve what canonicalization has not: '/', '.' and '..'.
    TestSetOptInMode(2);
    TestFailFullPath(false);
    TestSetBasicAttributeMode(1);
    std::wstring const raw = L"C:/dir/./sub/../" + tail;
    CHECK(Path_GetFileAttributesPath(raw.c_str()) == FILE_ATTRIBUTE_HIDDEN);
    CHECK(std::wstring_view(TestAttributePath()) == L"\\\\?\\C:\\dir\\" + tail);
}

TEST_CASE("Path_GetLongPathNameText reads the long name or keeps the path", "[pathlib][files]")
{
    std::wstring shortPath = L"C:\\fixture\\name";
    TestSetLongPathMode(1);
    CHECK(LongPathName(shortPath) == wcslen(L"C:\\fixture folder\\long-file-name.txt"));
    CHECK(TestLongPathCalls() == 2);
    CHECK(shortPath == L"C:\\fixture folder\\long-file-name.txt");
    TestSetLongPathMode(8);
    CHECK(LongPathName(shortPath) == wcslen(L"\\\\server\\share\\very-long-name.txt"));
    CHECK(shortPath == L"\\\\server\\share\\very-long-name.txt");
    TestSetLongPathMode(9);
    CHECK(LongPathName(shortPath) == 2);
    CHECK(shortPath == L"A:");

    shortPath = L"C:\\fixture\\name";
    TestSetLongPathMode(2);
    int const beforeQuery = TestDiagnosticCount();
    CHECK(LongPathName(shortPath) == 0);
    CHECK(TestLongPathCalls() == 1);
    CHECK(shortPath == L"C:\\fixture\\name");
    CHECK(TestDiagnosticCount() == beforeQuery);
    for (int const mode : { 3, 4, 7 }) {
        CAPTURE(mode);
        shortPath = L"C:\\fixture\\name";
        TestSetLongPathMode(mode);
        int const before = TestDiagnosticCount();
        CHECK(LongPathName(shortPath) == 0);
        CHECK(TestDiagnosticCount() == before + 1);
        CHECK(TestLongPathCalls() == (mode == 4 ? 3 : 2)); // a result that outgrows the buffer is read once more
        CHECK(shortPath == L"C:\\fixture\\name");
    }
    std::wstring const prefixInput = L"C:\\" + std::wstring(297, L'a');
    shortPath = prefixInput;
    TestSetLongPathMode(2);
    CHECK(LongPathName(shortPath) == 0);
    CHECK((shortPath == prefixInput || shortPath == L"\\\\?\\" + prefixInput));
}

TEST_CASE("Path_NormalizeText searches a bare file name, and a failed search logs and keeps it", "[pathlib][files]")
{
    std::wstring const base = Base();
    for (int mode = 1; mode <= 3; mode += 2) {
        CAPTURE(mode);
        TestSetSearchMode(mode);
        std::wstring path = L"needle.txt";
        Path_NormalizeText(path, base.c_str(), false, true, false);
        CHECK(TestSearchCalls() == 1);
        CHECK(path == (mode == 1 ? L"C:\\resolved\\needle.txt" : L"needle.txt"));
    }
    TestSetSearchMode(2);
    std::wstring path = L"needle.txt";
    int const beforeSearch = TestDiagnosticCount();
    Path_NormalizeText(path, base.c_str(), false, true, false);
    CHECK(TestDiagnosticCount() == beforeSearch + 1);
    CHECK(TestSearchCalls() == 1);
    CHECK(path == L"needle.txt");
}

TEST_CASE("Path_IsDirectoryWritablePath probes a directory and leaves no file", "[pathlib][files]")
{
    std::wstring const temp = TempDirectory();
    WCHAR probePattern[MAX_PATH];
    swprintf_s(probePattern, ARRAYSIZE(probePattern), L"%sNP3%08lX*.tmp", temp.c_str(), GetCurrentProcessId());
    auto const probeLeft = [&probePattern]() {
        WIN32_FIND_DATAW data;
        HANDLE const find = FindFirstFileW(probePattern, &data);
        if (find == INVALID_HANDLE_VALUE) return false;
        FindClose(find);
        return true;
    };
    CHECK(Path_IsDirectoryWritablePath(temp.c_str()));
    CHECK_FALSE(probeLeft());
    CHECK_FALSE(Path_IsDirectoryWritablePath(L""));
    std::wstring const missingDir = temp + L"np3-missing-" + std::to_wstring(GetCurrentProcessId());
    CHECK_FALSE(Path_IsDirectoryWritablePath(missingDir.c_str()));
    std::wstring const longRoot = temp + L"np3-long-" + std::to_wstring(GetCurrentProcessId());
    std::wstring longDir = longRoot;
    while (longDir.size() < 300) longDir += L"\\long-component-name";
    CHECK(Path_CreateDirectoryExPath(longDir.c_str()) == S_OK);
    CHECK(Path_IsDirectoryWritablePath(longDir.c_str()));
    for (std::wstring dir = longDir; dir.size() > longRoot.size(); dir.resize(dir.find_last_of(L'\\'))) {
        CHECK(RemoveDirectoryW((L"\\\\?\\" + dir).c_str()));
    }
    CHECK(RemoveDirectoryW(longRoot.c_str()));
}

TEST_CASE("Path_CreateDirectoryExPath creates a folder with its parents and tells an existing folder from a file", "[pathlib][files]")
{
    std::wstring const base = Base() + L"-create";
    std::wstring const nested = base + L"\\new\\nested";
    std::wstring const file = base + L"\\file";
    HRESULT const exists = HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);
    HRESULT const fileExists = HRESULT_FROM_WIN32(ERROR_FILE_EXISTS);

    CHECK(Path_CreateDirectoryExPath(nested.c_str()) == S_OK);
    CHECK(std::filesystem::is_directory(nested));
    CHECK(Path_CreateDirectoryExPath(nested.c_str()) == exists);
    CHECK(Path_CreateDirectoryExPath((base + L"\\trailing\\").c_str()) == S_OK);
    CHECK(Path_CreateDirectoryExPath((base + L"\\trailing\\").c_str()) == exists);
    HANDLE const handle = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(handle != INVALID_HANDLE_VALUE);
    CloseHandle(handle);
    CHECK(Path_CreateDirectoryExPath(file.c_str()) == fileExists);
    CHECK(Path_CreateDirectoryExPath((file + L"\\below").c_str()) == fileExists);
    CHECK(FAILED(Path_CreateDirectoryExPath((base + L"\\a?b").c_str())));

    // Without the long-path opt-in.
    TestSetOptInMode(2);
    std::wstring longDir = base;
    while (longDir.size() < 300) { longDir += L"\\long-component-name"; }
    CHECK(Path_CreateDirectoryExPath(longDir.c_str()) == S_OK);
    CHECK(std::filesystem::is_directory(L"\\\\?\\" + longDir));
    std::filesystem::remove_all(L"\\\\?\\" + base);
}

TEST_CASE("Path_CreateDirectoryExPath refuses a path that is not fully qualified", "[pathlib][files]")
{
    LPCWSTR const path = GENERATE(L"", L"relative\\path", L"\\root-relative\\path", L"C:drive-relative\\path");
    CAPTURE(std::wstring(path));
    CHECK(Path_CreateDirectoryExPath(path) == HRESULT_FROM_WIN32(ERROR_BAD_PATHNAME));
}

TEST_CASE("The file wrappers keep the call's error after freeing the long path's copy", "[pathlib][files]")
{
    TestSetOptInMode(2);
    std::wstring const base = Base() + L"-wrappers";
    std::wstring longDir = base;
    while (longDir.size() < 300) { longDir += L"\\long-component-name"; }
    std::wstring const missing = longDir + L"\\missing\\file.txt";
    std::wstring const file = longDir + L"\\file.txt";

    HANDLE handle = Path_CreateFilePath(missing.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(handle == INVALID_HANDLE_VALUE);
    CHECK(GetLastError() == ERROR_PATH_NOT_FOUND);

    REQUIRE(Path_CreateDirectoryExPath(longDir.c_str()) == S_OK);
    handle = Path_CreateFilePath(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(handle != INVALID_HANDLE_VALUE);
    CHECK(GetLastError() == ERROR_SUCCESS);
    CloseHandle(handle);
    handle = Path_CreateFilePath(file.c_str(), GENERIC_READ, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(handle != INVALID_HANDLE_VALUE);
    CHECK(GetLastError() == ERROR_ALREADY_EXISTS);
    CloseHandle(handle);

    std::wstring const source = Base() + L"-source.txt";
    handle = CreateFileW(source.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(handle != INVALID_HANDLE_VALUE);
    CloseHandle(handle);
    CHECK_FALSE(Path_MoveFileExPath(source.c_str(), missing.c_str(), 0));
    CHECK(GetLastError() == ERROR_PATH_NOT_FOUND);
    CHECK(DeleteFileW(source.c_str()));
    std::filesystem::remove_all(L"\\\\?\\" + base);
}

TEST_CASE("Path_ReplaceFilePath moves the replacement over the file", "[pathlib][files]")
{
    std::wstring const replaced = TempDirectory() + L"np3-replaced-" + std::to_wstring(GetCurrentProcessId()) + L".txt";
    std::wstring const replacement = replaced + L".new";
    auto const writeText = [](const std::wstring& file, const char* content) {
        HANDLE const handle = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0;
        BOOL const ok = WriteFile(handle, content, static_cast<DWORD>(strlen(content)), &written, nullptr);
        CloseHandle(handle);
        return ok && written == strlen(content);
    };
    auto const readText = [](const std::wstring& file) {
        char buffer[16] = {};
        DWORD read = 0;
        HANDLE const handle = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (handle == INVALID_HANDLE_VALUE) return std::string();
        BOOL const ok = ReadFile(handle, buffer, sizeof(buffer) - 1, &read, nullptr);
        CloseHandle(handle);
        return ok ? std::string(buffer, read) : std::string();
    };
    REQUIRE(writeText(replaced, "old"));
    REQUIRE(writeText(replacement, "new"));
    CHECK(Path_ReplaceFilePath(replaced.c_str(), replacement.c_str()));
    CHECK(readText(replaced) == "new");
    CHECK(GetFileAttributesW(replacement.c_str()) == INVALID_FILE_ATTRIBUTES);
    SetLastError(ERROR_SUCCESS);
    CHECK_FALSE(Path_ReplaceFilePath(replaced.c_str(), replacement.c_str()));
    CHECK(GetLastError() != ERROR_SUCCESS);
    CHECK(readText(replaced) == "new");
    CHECK(DeleteFileW(replaced.c_str()));
}

TEST_CASE("A file is opened, resolved to its final path, copied, linked and deleted", "[pathlib][files]")
{
    std::wstring const temp = TempDirectory();
    std::wstring const base = Base();
    WCHAR tempFile[MAX_PATH];
    REQUIRE(GetTempFileNameW(temp.c_str(), L"np3", 0, tempFile) != 0);

    WCHAR shortExpected[MAX_PATH];
    DWORD const shortLength = GetShortPathNameW(tempFile, shortExpected, ARRAYSIZE(shortExpected));
    REQUIRE(shortLength > 0);
    REQUIRE(shortLength < ARRAYSIZE(shortExpected));
    WCHAR longExpected[MAX_PATH];
    DWORD const longLength = GetLongPathNameW(shortExpected, longExpected, ARRAYSIZE(longExpected));
    REQUIRE(longLength > 0);
    REQUIRE(longLength < ARRAYSIZE(longExpected));
    LPWSTR const colon = wcschr(longExpected, L':');
    if (longLength > 2 && colon && colon > longExpected) CharUpperBuffW(colon - 1, 1);
    std::wstring path = shortExpected;
    CHECK(LongPathName(path) == longLength);
    CHECK(path == longExpected);

    for (DWORD const disposition : { static_cast<DWORD>(OPEN_ALWAYS), static_cast<DWORD>(CREATE_ALWAYS) }) {
        CAPTURE(disposition);
        HANDLE const file = Path_CreateFilePath(tempFile, GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                               disposition, FILE_ATTRIBUTE_NORMAL, nullptr);
        DWORD const error = GetLastError();
        CHECK(file != INVALID_HANDLE_VALUE);
        CHECK(error == ERROR_ALREADY_EXISTS);
        if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    }

    path = tempFile;
    Path_NormalizeText(path, base.c_str(), false, false, true);
    CHECK_FALSE(path.empty());
    std::wstring const normalized = path;
    TestSetFinalMode(1);
    Path_NormalizeText(path, base.c_str(), true, false, true);
    CHECK(TestFinalCalls() == 1);
    CHECK(path == L"C:\\resolved\\final.txt");
    for (int mode = 6; mode <= 7; ++mode) {
        CAPTURE(mode);
        path = tempFile;
        TestSetFinalMode(mode);
        Path_NormalizeText(path, base.c_str(), true, false, true);
        CHECK(TestFinalCalls() == 1);
        CHECK(path == L"\\\\server\\share\\file.txt");
    }
    // an unavailable final path logs and keeps the normalized path
    for (int mode = 2; mode <= 3; ++mode) {
        CAPTURE(mode);
        path = tempFile;
        TestSetFinalMode(mode);
        int const before = TestDiagnosticCount();
        Path_NormalizeText(path, base.c_str(), true, false, true);
        CHECK(TestDiagnosticCount() == before + 1);
        CHECK(TestFinalCalls() == 1);
        CHECK(path == normalized);
    }
    path = tempFile;
    TestSetFinalMode(0);
    Path_NormalizeText(path, base.c_str(), true, false, true);
    CHECK(TestFinalCalls() == 1);
    CHECK(GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES);
    path = tempFile;
    TestSetFinalMode(1);
    Path_NormalizeText(path, base.c_str(), true, false, false);
    CHECK(TestFinalCalls() == 0);
    CHECK(path == normalized);
    HANDLE const held = CreateFileW(tempFile, GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    CHECK(held != INVALID_HANDLE_VALUE);
    path = tempFile;
    TestSetFinalMode(1);
    Path_NormalizeText(path, base.c_str(), true, false, true);
    CHECK(TestFinalCalls() == 1);
    CHECK(path == L"C:\\resolved\\final.txt");
    if (held != INVALID_HANDLE_VALUE) CloseHandle(held);
    path = normalized.substr(0, normalized.find_last_of(L'\\'));
    TestSetFinalMode(1);
    Path_NormalizeText(path, base.c_str(), true, false, true);
    CHECK(TestFinalCalls() == 1);
    CHECK(path == L"C:\\resolved\\final.txt");
    TestSetFinalMode(0);

    std::wstring const copyFile = std::wstring(tempFile) + L".copy";
    CHECK(Path_CopyFilePath(tempFile, copyFile.c_str(), true));
    SetLastError(ERROR_SUCCESS);
    CHECK_FALSE(Path_CopyFilePath(tempFile, copyFile.c_str(), true));
    CHECK(GetLastError() == ERROR_FILE_EXISTS);
    CHECK(Path_CopyFilePath(tempFile, copyFile.c_str(), false));
    // same file: a hard link is, a copy or a missing path is not
    std::wstring const linkFile = std::wstring(tempFile) + L".link";
    CHECK(CreateHardLinkW(linkFile.c_str(), tempFile, nullptr));
    CHECK(Path_IsSameFileText(linkFile.c_str(), tempFile));
    CHECK(Path_StrgComparePathText(linkFile.c_str(), tempFile, nullptr, true, false) == 0);
    CHECK_FALSE(Path_IsSameFileText(copyFile.c_str(), tempFile));
    CHECK(Path_StrgComparePathText(copyFile.c_str(), tempFile, nullptr, true, false) != 0);
    CHECK_FALSE(Path_IsSameFileText((std::wstring(tempFile) + L".missing").c_str(), tempFile));
    CHECK_FALSE(Path_IsSameFileText(L"", L""));
    CHECK(Path_DeleteFilePath(linkFile.c_str()));
    CHECK(Path_DeleteFilePath(copyFile.c_str()));
    CHECK(Path_DeleteFilePath(tempFile));
    CHECK_FALSE(Path_DeleteFilePath(tempFile));
}

TEST_CASE("Path_GetKnownFolderText reads the folder without an alias", "[pathlib][files]")
{
    PWSTR profile = nullptr;
    REQUIRE(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Profile, KF_FLAG_NO_ALIAS, nullptr, &profile)));
    REQUIRE(profile);
    std::wstring folder;
    CHECK(Path_GetKnownFolderText(FOLDERID_Profile, folder) == ERROR_SUCCESS);
    CHECK(folder == profile);
    CoTaskMemFree(profile);
}
