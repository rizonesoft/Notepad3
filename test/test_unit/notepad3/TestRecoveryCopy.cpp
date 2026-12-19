#include "AppFakes.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "Scintilla.h"
#include <catch_amalgamated.hpp>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace {

// FatalTerminateHandler's request for a recovery copy, into a prepared directory, of a document Scintilla holds.
class RecoveryFixture {
public:
    RecoveryFixture() : directory(L"np3-recovery-")
    {
        StringCchCopyW(s_recoveryDirectory, ARRAYSIZE(s_recoveryDirectory), directory.path.c_str());
        scintilla.Install([this](UINT message, WPARAM wParam, LPARAM) -> LRESULT {
            switch (message) {
            case SCI_GETTEXTLENGTH: return static_cast<LRESULT>(text.size());
            case SCI_GETCHARACTERPOINTER:
                if (pointerSetsFailure) { status = SC_STATUS_BADALLOC; }
                return pointerFails ? 0 : reinterpret_cast<LRESULT>(text.c_str());
            case SCI_GETSTATUS: return status;
            case SCI_SETSTATUS: status = static_cast<int>(wParam); return 0;
            default: return 0;
            }
        });
    }
    ~RecoveryFixture() { s_recoveryDirectory[0] = L'\0'; }
    RecoveryFixture(const RecoveryFixture&) = delete;
    RecoveryFixture& operator=(const RecoveryFixture&) = delete;

    DWORD Write()
    {
        path[0] = L'\0';
        return static_cast<DWORD>(MainWndProc(nullptr, WM_FATALRECOVERY, FATAL_RECOVERY_WRITE, reinterpret_cast<LPARAM>(path)));
    }

    size_t Files() const
    {
        return static_cast<size_t>(std::distance(std::filesystem::directory_iterator(directory.path), std::filesystem::directory_iterator{}));
    }

    static std::string Read(std::filesystem::path const& file)
    {
        std::ifstream stream(file, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>{});
    }

    TemporaryDirectory const directory;
    std::string text;
    int status = SC_STATUS_OK;
    bool pointerFails = false;
    bool pointerSetsFailure = false;
    WCHAR path[FATAL_RECOVERY_PATH_CCH] = {};
};

}

TEST_CASE("The recovery copy of an untitled document holds its bytes under a per-process name", "[notepad3][recovery]")
{
    RecoveryFixture fixture;
    fixture.text = "line 1\r\n\xc3\xa4 end";
    fixture.status = SC_STATUS_FAILURE; // an earlier sticky failure does not block the copy
    REQUIRE(fixture.Write() == ERROR_SUCCESS);
    std::wstring const prefix = (fixture.directory.path / (L"Untitled.recovered-" + std::to_wstring(GetCurrentProcessId()) + L"-")).wstring();
    std::wstring const written = fixture.path;
    CHECK(written.starts_with(prefix));
    CHECK(written.ends_with(L".txt"));
    CHECK(RecoveryFixture::Read(written) == fixture.text);
}

TEST_CASE("The recovery copy is named after the document's file, cut to 64 characters", "[notepad3][recovery]")
{
    RecoveryFixture fixture;
    Paths.CurrentFile = L"C:\\docs\\" + std::wstring(100, L'a') + L".cpp";
    REQUIRE(fixture.Write() == ERROR_SUCCESS);
    std::wstring const written = fixture.path;
    CHECK(written.starts_with((fixture.directory.path / (std::wstring(64, L'a') + L".recovered-")).wstring()));
    CHECK(RecoveryFixture::Read(written).empty());
}

TEST_CASE("No recovery copy is written without the document's text or a directory", "[notepad3][recovery]")
{
    RecoveryFixture fixture;
    fixture.text = "text";
    DWORD expected = ERROR_NOT_ENOUGH_MEMORY;

    SECTION("The character pointer fails")
    {
        fixture.pointerFails = true;
    }
    SECTION("Reading the pointer sets a failure")
    {
        fixture.pointerSetsFailure = true;
    }
    SECTION("The directory is gone")
    {
        StringCchCopyW(s_recoveryDirectory, ARRAYSIZE(s_recoveryDirectory), (fixture.directory.path / L"missing").c_str());
        expected = ERROR_PATH_NOT_FOUND;
    }
    SECTION("No directory was prepared")
    {
        s_recoveryDirectory[0] = L'\0';
        expected = ERROR_PATH_NOT_FOUND;
    }
    CHECK(fixture.Write() == expected);
    CHECK(fixture.Files() == 0);
}
