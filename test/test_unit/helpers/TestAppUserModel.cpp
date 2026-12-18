#include "HelpersFakes.h"
#include <catch_amalgamated.hpp>

namespace {
HWND const window = reinterpret_cast<HWND>(1);
}

TEST_CASE("SetWindowAppUserModelID sets the relaunch command, display name and ID", "[helpers][appusermodel]")
{
    ResetFakes();
    CHECK(SetWindowAppUserModelID(window, L"NP3.Test", L"Notepad3") == S_OK);
    CHECK(propertyStore.setCalls == 3);
    CHECK(propertyStore.releases == 1);
    CHECK(propertyStore.command == L"\"C:\\Program Files\\Notepad3.exe\"");
    CHECK(propertyStore.displayName == L"Notepad3");
    CHECK(propertyStore.appID == L"NP3.Test");
    CHECK(reportedErrors == 0);
}

TEST_CASE("SetWindowAppUserModelID skips a missing window, an empty and the default ID", "[helpers][appusermodel]")
{
    ResetFakes();
    CHECK(SetWindowAppUserModelID(nullptr, L"NP3.Test", L"Notepad3") == S_OK);
    CHECK(SetWindowAppUserModelID(window, L"", L"Notepad3") == S_OK);
    CHECK(SetWindowAppUserModelID(window, L"(DEFAULT)", L"Notepad3") == S_OK);
    CHECK(propertyStore.setCalls == 0);
    CHECK(propertyStore.releases == 0);
}

TEST_CASE("SetWindowAppUserModelID returns the ID's and the store's failure", "[helpers][appusermodel]")
{
    ResetFakes();
    propertyStore.idResult = E_ACCESSDENIED;
    CHECK(SetWindowAppUserModelID(window, L"NP3.Test", L"Notepad3") == E_ACCESSDENIED);
    CHECK(propertyStore.setCalls == 3);
    CHECK(propertyStore.releases == 1);

    propertyStore.storeResult = E_FAIL;
    CHECK(SetWindowAppUserModelID(window, L"NP3.Test", L"Notepad3") == E_FAIL);
    CHECK(propertyStore.setCalls == 3);
    CHECK(propertyStore.releases == 1);
}

TEST_CASE("SetWindowAppUserModelID reports a missing executable after releasing the store", "[helpers][appusermodel]")
{
    ResetFakes();
    missingExecutable = true;
    CHECK(SetWindowAppUserModelID(window, L"NP3.Test", L"Notepad3") == S_OK);
    CHECK(propertyStore.setCalls == 2);
    CHECK(propertyStore.command.empty());
    CHECK(propertyStore.displayName == L"Notepad3");
    CHECK(propertyStore.appID == L"NP3.Test");
    CHECK(propertyStore.releases == 1);
    CHECK(reportedErrors == 1);
    CHECK(reportedError == ERROR_PATH_NOT_FOUND);
    CHECK(std::wstring(reportedContext) == L"AppUserModelID");
    CHECK(propertyStore.reportedAfterRelease);
}

TEST_CASE("SetWindowAppUserModelID reports a relaunch command out of memory", "[helpers][appusermodel]")
{
    ResetFakes();
    auto const [commandResult, idResult] = GENERATE(
        std::pair{ E_OUTOFMEMORY, E_ACCESSDENIED },
        std::pair{ HRESULT_FROM_WIN32(ERROR_NOT_ENOUGH_MEMORY), S_OK });
    propertyStore.commandResult = commandResult;
    propertyStore.idResult = idResult;
    CHECK(SetWindowAppUserModelID(window, L"NP3.Test", L"Notepad3") == idResult);
    CHECK(propertyStore.setCalls == 3);
    CHECK(propertyStore.releases == 1);
    CHECK(reportedErrors == 1);
    CHECK(reportedError == ERROR_OUTOFMEMORY);
}
