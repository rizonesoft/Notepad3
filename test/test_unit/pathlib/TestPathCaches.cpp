#include "PathLibFakes.h"
#include "PathLib.h"
#include <catch_amalgamated.hpp>
#include <shlobj.h>
#include <string>

TEST_CASE("The module, application and current directories are read once until the caches are released", "[pathlib][caches]")
{
    std::wstring cached = L"retained";
    TestSetCacheMode(3);
    CHECK_FALSE(Path_GetAppDirectoryText(cached));
    CHECK(cached == L"retained");
    CHECK(TestModuleCalls() == 1);
    CHECK_FALSE(Path_GetAppDirectoryText(cached));
    CHECK(cached == L"retained");
    CHECK(TestModuleCalls() == 2);
    TestSetCacheMode(1);
    CHECK(Path_GetModuleFilePathText(cached));
    CHECK(cached == L"D:\\first\\Notepad3.exe");
    CHECK(Path_GetAppDirectoryText(cached));
    CHECK(cached == L"D:\\first");
    CHECK(Path_GetCurrentDirectoryText(cached));
    CHECK(cached == L"D:\\first\\working");
    CHECK(TestModuleCalls() == 1);
    CHECK(TestCurrentCalls() == 1);
    TestSetCacheMode(2);
    CHECK(Path_GetModuleFilePathText(cached));
    CHECK(cached == L"D:\\first\\Notepad3.exe");
    CHECK(Path_GetAppDirectoryText(cached));
    CHECK(cached == L"D:\\first");
    CHECK(Path_GetCurrentDirectoryText(cached));
    CHECK(cached == L"D:\\first\\working");
    CHECK(TestModuleCalls() == 0);
    CHECK(TestCurrentCalls() == 0);
    Path_ReleaseCaches();
    CHECK(Path_GetAppDirectoryText(cached));
    CHECK(cached == L"E:\\second");
    CHECK(Path_GetModuleFilePathText(cached));
    CHECK(cached == L"E:\\second\\Notepad3.exe");
    CHECK(Path_GetCurrentDirectoryText(cached));
    CHECK(cached == L"E:\\second\\working");
    CHECK(TestModuleCalls() == 1);
    CHECK(TestCurrentCalls() == 1);
    Path_ReleaseCaches();
    TestSetCacheMode(5);
    CHECK(Path_GetAppDirectoryText(cached));
    CHECK(cached == L"D:\\");
    CHECK(TestModuleCalls() == 1);
    Path_ReleaseCaches();
    TestSetCacheMode(6);
    CHECK(Path_GetAppDirectoryText(cached));
    CHECK(cached == L"\\\\server\\share");
    CHECK(TestModuleCalls() == 1);
    Path_ReleaseCaches();
    // a long module path is canonicalized but stays unprefixed
    TestSetCacheMode(7);
    std::wstring const longAppDirectory = L"D:\\" + std::wstring(250, L'b');
    CHECK(Path_GetModuleFilePathText(cached));
    CHECK(cached == longAppDirectory + L"\\Notepad3.exe");
    CHECK(Path_GetAppDirectoryText(cached));
    CHECK(cached == longAppDirectory);
}

TEST_CASE("A failed module read keeps the output; a released cache does not change a copy", "[pathlib][caches]")
{
    std::wstring output = L"retained";

    SECTION("Module path")
    {
        TestSetCacheMode(3);
        CHECK_FALSE(Path_GetModuleFilePathText(output));
        CHECK(output == L"retained");
        CHECK(TestModuleCalls() == 1);
        TestSetCacheMode(4);
        CHECK_FALSE(Path_GetModuleFilePathText(output));
        CHECK(output == L"retained");
        CHECK(TestModuleCalls() == 1);
        TestSetCacheMode(1);
        CHECK(Path_GetModuleFilePathText(output));
        CHECK(output == L"D:\\first\\Notepad3.exe");
        std::wstring const snapshot(output);
        TestSetCacheMode(2);
        Path_ReleaseCaches();
        CHECK(Path_GetModuleFilePathText(output));
        CHECK(output == L"E:\\second\\Notepad3.exe");
        CHECK(snapshot == L"D:\\first\\Notepad3.exe");
        CHECK(TestModuleCalls() == 1);
    }

    SECTION("Application directory")
    {
        TestSetCacheMode(3);
        CHECK_FALSE(Path_GetAppDirectoryText(output));
        CHECK(output == L"retained");
        CHECK(TestModuleCalls() == 1);
        TestSetCacheMode(1);
        std::wstring module;
        CHECK(Path_GetModuleFilePathText(module));
        CHECK(Path_GetAppDirectoryText(output));
        CHECK(output == L"D:\\first");
        CHECK(TestModuleCalls() == 1);
        std::wstring const snapshot(output);
        TestSetCacheMode(2);
        Path_ReleaseCaches();
        CHECK(Path_GetAppDirectoryText(output));
        CHECK(output == L"E:\\second");
        CHECK(snapshot == L"D:\\first");
        CHECK(TestModuleCalls() == 1);
        CHECK(Path_GetModuleFilePathText(module));
        CHECK(module == L"E:\\second\\Notepad3.exe");
        CHECK(TestModuleCalls() == 1);
    }

    SECTION("Current directory")
    {
        TestSetCacheMode(3);
        CHECK_FALSE(Path_GetCurrentDirectoryText(output));
        CHECK(GetLastError() == ERROR_ACCESS_DENIED);
        CHECK(output == L"retained");
        CHECK(TestCurrentCalls() == 1);
        TestSetCacheMode(4);
        CHECK_FALSE(Path_GetCurrentDirectoryText(output));
        CHECK(GetLastError() == ERROR_INSUFFICIENT_BUFFER);
        CHECK(output == L"retained");
        CHECK(TestCurrentCalls() == 1);
        TestSetCacheMode(1);
        CHECK(Path_GetCurrentDirectoryText(output));
        CHECK(output == L"D:\\first\\working");
        CHECK(TestCurrentCalls() == 1);
        std::wstring const snapshot(output);
        TestSetCacheMode(2);
        Path_ReleaseCaches();
        CHECK(Path_GetCurrentDirectoryText(output));
        CHECK(output == L"E:\\second\\working");
        CHECK(snapshot == L"D:\\first\\working");
        CHECK(TestCurrentCalls() == 1);
        CHECK(Path_GetCurrentDirectoryText(output));
        CHECK(output == L"E:\\second\\working");
        CHECK(TestCurrentCalls() == 1);
    }
}

TEST_CASE("Known folders stand for %CSIDL% placeholders in application-relative paths", "[pathlib][caches]")
{
    TestSetPersistenceMode(1);
    std::wstring folder = L"unchanged";
    CHECK(Path_GetKnownFolderText(FOLDERID_Documents, folder) == ERROR_SUCCESS);
    CHECK(folder == L"D:\\users\\documents");
    folder = L"unchanged";
    TestSetPersistenceMode(2);
    CHECK(Path_GetKnownFolderText(FOLDERID_Documents, folder) == ERROR_GEN_FAILURE);
    CHECK(folder == L"unchanged");
    TestSetPersistenceMode(3);
    CHECK(Path_GetKnownFolderText(FOLDERID_Documents, folder) == ERROR_OUTOFMEMORY);
    CHECK(folder == L"unchanged");
    TestSetPersistenceMode(1);

    std::wstring path = L"docs\\item.txt";
    CHECK(Path_AbsoluteFromAppText(path, false) == ERROR_SUCCESS);
    CHECK(path == L"D:\\app\\docs\\item.txt");
    CHECK(Path_RelativeToAppText(path, true, false, false) == ERROR_SUCCESS);
    CHECK(path == L"docs\\item.txt");
    CHECK(Path_AbsoluteFromAppText(path, false) == ERROR_SUCCESS);
    CHECK(path == L"D:\\app\\docs\\item.txt");
    path = L"D:\\users\\documents\\item.txt";
    CHECK(Path_RelativeToAppText(path, true, false, true) == ERROR_SUCCESS);
    CHECK(path == L"%CSIDL:MYDOCUMENTS%\\item.txt");
    CHECK(Path_AbsoluteFromAppText(path, false) == ERROR_SUCCESS);
    CHECK(path == L"D:\\users\\documents\\item.txt");
    path = L"D:\\users\\documents-old\\item.txt";
    CHECK(Path_RelativeToAppText(path, true, false, true) == ERROR_SUCCESS);
    CHECK(path == L"..\\users\\documents-old\\item.txt");
    CHECK(Path_AbsoluteFromAppText(path, false) == ERROR_SUCCESS);
    CHECK(path == L"D:\\users\\documents-old\\item.txt");
    path = L"%CSIDL:DESKTOP%\\one\\%CSIDL:DESKTOP%";
    CHECK(Path_ExpandEnvStringsText(path));
    CHECK(path == L"D:\\users\\desktop\\one\\D:\\users\\desktop");
    path = L"D:\\prefix\\%CSIDL:DESKTOP%";
    CHECK(Path_AbsoluteFromAppText(path, false) == ERROR_SUCCESS);
    CHECK(path == L"D:\\prefix\\%CSIDL:DESKTOP%");

    SECTION("An unavailable folder falls back to the application or the current directory")
    {
        TestSetPersistenceMode(2);
        path = L"%CSIDL:DESKTOP%\\item.txt";
        CHECK(Path_AbsoluteFromAppText(path, false) == ERROR_SUCCESS);
        CHECK(path == L"D:\\app\\item.txt");
        WCHAR cwd[MAX_PATH];
        DWORD const cwdLength = GetCurrentDirectoryW(ARRAYSIZE(cwd), cwd);
        REQUIRE(cwdLength > 0);
        REQUIRE(cwdLength < ARRAYSIZE(cwd));
        path = L"%CSIDL:MYDOCUMENTS%";
        CHECK(Path_AbsoluteFromAppText(path, false) == ERROR_SUCCESS);
        CHECK(path == cwd);
    }

    SECTION("A folder out of memory fails and keeps the path")
    {
        TestSetPersistenceMode(3);
        path = L"%CSIDL:DESKTOP%\\item.txt";
        CHECK_FALSE(Path_ExpandEnvStringsText(path));
        CHECK(path == L"%CSIDL:DESKTOP%\\item.txt");
        CHECK(Path_AbsoluteFromAppText(path, true) == ERROR_OUTOFMEMORY);
        CHECK(path == L"%CSIDL:DESKTOP%\\item.txt");
        path = L"D:\\users\\documents\\item.txt";
        CHECK(Path_RelativeToAppText(path, true, true, true) == ERROR_OUTOFMEMORY);
        CHECK(path == L"D:\\users\\documents\\item.txt");
    }

    SECTION("A failed environment expansion keeps the path")
    {
        path = L"\"%CSIDL:DESKTOP%\\item.txt\"";
        TestSetExpandMode(1);
        CHECK_FALSE(Path_ExpandEnvStringsText(path));
        CHECK(path == L"\"%CSIDL:DESKTOP%\\item.txt\"");
        std::wstring expanded = L"%SystemRoot%\\item.txt";
        TestSetExpandMode(2);
        CHECK(Path_ExpandEnvironment(expanded) == ERROR_ACCESS_DENIED);
        CHECK(TestExpandReads() == 1);
        CHECK(expanded == L"%SystemRoot%\\item.txt");
        TestSetExpandMode(4);
        CHECK(Path_ExpandEnvironment(expanded) == ERROR_INSUFFICIENT_BUFFER);
        CHECK(TestExpandReads() == 3);
        CHECK(expanded == L"%SystemRoot%\\item.txt");
        TestSetExpandMode(3);
        CHECK(Path_ExpandEnvironment(expanded) == ERROR_SUCCESS);
        CHECK(TestExpandReads() == 2);
        CHECK(expanded.find(L'%') == std::wstring::npos);
        CHECK(expanded.ends_with(L"\\item.txt"));
    }
}
