#include "AppFakes.h"
#include "Edit.h"
#include "Encoding.h"
#include "FileJob.h"
#include "Scintilla.h"
#include "crypto/crypto.h"
#include <catch_amalgamated.hpp>
#include <fstream>
#include <string>

INT_PTR CALLBACK GetKeysDlgProc(HWND hDlg, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept;

// The real EditLoadFile; the macros of AppFaults.h redirect only Notepad3.cpp's calls.
TEST_CASE("A load reads the file and its state, and a failed one leaves the document", "[notepad3][loadfile]")
{
    TemporaryDirectory const directory(L"np3-load-");
    auto const path = directory.path / L"document.txt";
    std::string text;
    bool dirty = false;
    bool editedDuringRead = false;
    int changes = 0;
    scintilla.Install([&](UINT message, WPARAM wParam, LPARAM lParam) -> LRESULT {
        switch (message) {
        case SCI_GETMODIFY: Globals.documentRevision += editedDuringRead; return dirty;
        case SCI_MARKERNEXT: return -1;
        case SCI_REPLACETARGET: text.assign(reinterpret_cast<const char*>(lParam), wParam); ++changes; return 0;
        default: return 0;
        }
    });
    EditFileIOStatus status = INIT_FILEIO_STATUS;
    // No lexer is loaded here: the question about the unknown extension is answered with Yes.
    Paths.IniFile = (directory.path / L"Notepad3.ini").wstring();
    std::ofstream(Paths.IniFile) << "[Suppressed Messages]\nMsgFileUnknownExt=6\n";

    SECTION("A text file")
    {
        std::ofstream(path, std::ios::binary) << "first\nsecond\n";
        REQUIRE(EditLoadFile(nullptr, path.c_str(), &status, FLF_None, true));
        CHECK(text == "first\nsecond\n");
        CHECK(status.iEOLMode == SC_EOL_LF);
        CHECK(status.hasFileSnapshot);
        CHECK(status.fileSnapshot.nFileSizeLow == 13);
    }
    SECTION("A missing file")
    {
        CHECK_FALSE(EditLoadFile(nullptr, path.c_str(), &status, FLF_None, true));
        CHECK(Globals.dwLastError == ERROR_FILE_NOT_FOUND);
        CHECK_FALSE(status.bLoadCanceled);
        CHECK(changes == 0);
    }
    SECTION("A canceled read")
    {
        auto const read = std::make_shared<FileRead>();
        read->error = ERROR_OPERATION_ABORTED;
        CHECK_FALSE(EditLoadFile(nullptr, path.c_str(), &status, FLF_Reload, false, read));
        CHECK(status.bLoadCanceled);
        CHECK(changes == 0);
    }
    SECTION("An edit of an already modified document during the read")
    {
        std::ofstream(path, std::ios::binary) << "text";
        dirty = true;
        editedDuringRead = true;
        CHECK_FALSE(EditLoadFile(nullptr, path.c_str(), &status, FLF_None, true));
        CHECK(status.bLoadCanceled);
        CHECK(changes == 0);
    }
    SECTION("The encryption belongs to the document that stays")
    {
        HWND const dialog = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);
        REQUIRE(dialog);
        GetKeysDlgProc(dialog, WM_COMMAND, IDOK, 0); // encrypts with an empty passphrase
        DestroyWindow(dialog);
        REQUIRE(IsEncryptionRequired());
        FileLoadFlags const flags = GENERATE(FLF_None, FLF_Reload);
        bool const loads = GENERATE(false, true);
        std::string const unknownFormat = std::string("\4\3\2\1\x9\0\0\0", 8) + std::string(100, 'x');
        std::ofstream(path, std::ios::binary) << (loads ? "text" : unknownFormat);
        CHECK(EditLoadFile(nullptr, path.c_str(), &status, flags, true) == loads);
        CHECK(IsEncryptionRequired() == !loads);
        ResetEncryption();
    }
    Paths.IniFile.clear();
}

TEST_CASE("Data that is not an encrypted image stays as it is", "[notepad3][encryption]")
{
    std::string const bytes = GENERATE(std::string("text"), std::string(100, 'x'));
    HeapMemPtr<char[]> data(static_cast<char*>(AllocMem(bytes.size() + 2, HEAP_ZERO_MEMORY)));
    REQUIRE(data);
    std::copy(bytes.begin(), bytes.end(), data.get());
    size_t size = bytes.size();
    CHECK(DecryptBuffer(nullptr, data, &size) == DECRYPT_NO_ENCRYPTION);
    CHECK(std::string(data.get(), size) == bytes);
}
