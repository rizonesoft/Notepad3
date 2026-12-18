#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define SI_SUPPORT_IOSTREAMS
#include <windows.h>
#include "Config\SimpleIni.h"
#include <catch_amalgamated.hpp>

#include <climits>
#include <sstream>

namespace {

int failNthArrayAllocation;

class RejectingConverter : public SI_ConvertW<wchar_t> {
public:
    using SI_ConvertW<wchar_t>::SI_ConvertW;
    bool ConvertToStore(const wchar_t*, char*, size_t) const { return false; }
};

// Comments, inline value comments, malformed and overflowing numbers; wide is then set to LLONG_MIN.
void LoadSample(CSimpleIniW& ini)
{
    std::string const input = "; file comment\r\n\r\n; section comment\r\n[s]\r\n; key comment\r\n"
        "number=42 ;" + std::string(200, 'a') +
        "\r\nhex=0x2a#note\r\nwide=4294967296 ;note\r\nfloat=1.5 #note\r\n"
        "bad=42x\r\nflag=2\r\noverflow=9999999999999999999999999\r\n"
        "[t]\r\nkey=value\r\n";
    REQUIRE(ini.LoadData(input.data(), input.size()) == SI_Error::SI_OK);
    REQUIRE(ini.SetLongLongValue(L"s", L"wide", LLONG_MIN) == SI_Error::SI_UPDATED);
}

LONGLONG FileSize(HANDLE handle)
{
    LARGE_INTEGER size{};
    REQUIRE(GetFileSizeEx(handle, &size));
    return size.QuadPart;
}

}

void* operator new[](size_t size, const std::nothrow_t&) noexcept
{
    if (failNthArrayAllocation && --failNthArrayAllocation == 0) {
        return nullptr;
    }
    try {
        return ::operator new[](size);
    } catch (const std::bad_alloc&) {
        return nullptr;
    }
}

TEST_CASE("Numeric values ignore inline comments and reject malformed or overflowing numbers", "[simpleini]")
{
    CSimpleIniW ini(true, false, true);
    LoadSample(ini);
    CHECK(ini.GetLongValue(L"s", L"number", -1) == 42);
    CHECK(ini.GetLongValue(L"s", L"hex", -1) == 42);
    CHECK(ini.GetLongValue(L"s", L"bad", -1) == -1);
    CHECK(ini.GetDoubleValue(L"s", L"float", -1) == 1.5);
    CHECK(ini.GetBoolValue(L"s", L"flag", false));
    CHECK(ini.GetLongLongValue(L"s", L"wide", 0) == LLONG_MIN);
    CHECK(ini.GetLongValue(L"s", L"overflow", -1) == -1);
    CHECK(ini.GetLongLongValue(L"s", L"overflow", -1) == -1);
    ini.SetValue(L"s", L"nondigit", L"# only a comment");
    CHECK(ini.GetLongLongValue(L"s", L"nondigit", -1) == -1);
    CHECK(ini.GetDoubleValue(L"s", L"nondigit", -1) == -1);
}

TEST_CASE("64-bit values read past the long range", "[simpleini]")
{
    CSimpleIniW ini;
    REQUIRE(ini.LoadData("[s]\r\nwide=4294967296 ;note\r\n") == SI_Error::SI_OK);
    CHECK(ini.GetLongLongValue(L"s", L"wide", -1) == 4294967296LL);
}

TEST_CASE("Save keeps the comments and adds no blank line before a section", "[simpleini]")
{
    CSimpleIniW ini(true, false, true);
    LoadSample(ini);
    std::string saved;
    REQUIRE(ini.Save(saved, true) == SI_Error::SI_OK);
    CHECK(saved.starts_with("\xEF\xBB\xBF; file comment\r\n\r\n; section comment\r\n[s]\r\n; key comment\r\n"));
    CHECK(saved.ends_with("\r\n[t]\r\nkey = value\r\n"));
    CHECK(saved.find("\r\n\r\n[t]") == std::string::npos);
}

TEST_CASE("UTF-16 input with a BOM loads from memory and streams without changing the input", "[simpleini]")
{
    bool const bigEndian = GENERATE(false, true);
    std::string encoded = bigEndian ? "\xFE\xFF" : "\xFF\xFE";
    for (wchar_t const ch : std::wstring(L"[s]\nname=caf\u00e9 \U0001F600\n")) {
        encoded.push_back(static_cast<char>(bigEndian ? ch >> 8 : ch));
        encoded.push_back(static_cast<char>(bigEndian ? ch : ch >> 8));
    }
    std::string const original = encoded;
    CSimpleIniW decoded;
    CHECK(decoded.LoadData(encoded.data(), encoded.size()) == SI_Error::SI_OK);
    CHECK(std::wstring(decoded.GetValue(L"s", L"name", L"")) == L"caf\u00e9 \U0001F600");
    CHECK(encoded == original);
    CHECK(decoded.LoadData("\xff\xfeX", 3) == SI_Error::SI_FAIL);

    std::istringstream stream(original);
    CSimpleIniW streamed;
    CHECK(streamed.LoadData(stream) == SI_Error::SI_OK);
    CHECK(std::wstring(streamed.GetValue(L"s", L"name", L"")) == L"caf\u00e9 \U0001F600");
}

TEST_CASE("SaveFile writes through a locked handle and truncates only after a successful conversion", "[simpleini]")
{
    CSimpleIniW ini(true, false, true);
    LoadSample(ini);
    std::string saved;
    REQUIRE(ini.Save(saved, true) == SI_Error::SI_OK);

    // Next to the executable, out of the working tree; a run that aborted may have left it.
    WCHAR exe[MAX_PATH] = L"";
    REQUIRE(GetModuleFileNameW(nullptr, exe, MAX_PATH) < MAX_PATH);
    std::wstring const path = std::wstring(exe, wcsrchr(exe, L'\\') + 1) + L"simpleini-settings.ini";
    LPCWSTR const file = path.c_str();
    DeleteFileW(file);
    HANDLE handle = CreateFileW(file, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY, nullptr);
    REQUIRE(handle != INVALID_HANDLE_VALUE);
    OVERLAPPED lock{};
    REQUIRE(LockFileEx(handle, LOCKFILE_EXCLUSIVE_LOCK, 0, MAXDWORD, MAXDWORD, &lock));
    LARGE_INTEGER size{};
    size.QuadPart = 4096;
    REQUIRE(SetFilePointerEx(handle, size, nullptr, FILE_BEGIN));
    REQUIRE(SetEndOfFile(handle));

    CHECK(ini.SaveFile(handle, true) == SI_Error::SI_OK);
    CHECK(FileSize(handle) == static_cast<LONGLONG>(saved.size()));
    CSimpleIniTempl<wchar_t, SI_NoCase<wchar_t>, RejectingConverter> cannotSave(true);
    REQUIRE(cannotSave.SetValue(L"s", L"k", L"v") == SI_Error::SI_INSERTED);
    CHECK(cannotSave.SaveFile(handle, true) == SI_Error::SI_FAIL);
    CHECK(FileSize(handle) == static_cast<LONGLONG>(saved.size()));
    REQUIRE(SetFilePointerEx(handle, {}, nullptr, FILE_BEGIN));
    CSimpleIniW loaded;
    CHECK(loaded.LoadFile(handle) == SI_Error::SI_OK);
    CHECK(loaded.GetLongLongValue(L"s", L"wide", 0) == LLONG_MIN);
    CHECK(UnlockFileEx(handle, 0, MAXDWORD, MAXDWORD, &lock));
    CHECK(CloseHandle(handle));

    handle = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(handle != INVALID_HANDLE_VALUE);
    CHECK(ini.SaveFile(handle) == SI_Error::SI_FILE);
    CHECK(CloseHandle(handle));
    CHECK(DeleteFileW(file));
}

TEST_CASE("Data with an embedded NUL does not load", "[simpleini]")
{
    char const withNul[] = "[s]\nx=1\0y=2";
    CSimpleIniW ini;
    CHECK(ini.LoadData(withNul, sizeof(withNul) - 1) == SI_Error::SI_FAIL);
}

TEST_CASE("A multiline value containing its end tag round-trips", "[simpleini]")
{
    CSimpleIniW multiline(true, false, true);
    wchar_t const* const text = L"one\nEND_OF_TEXT\ntwo";
    REQUIRE(multiline.SetValue(L"s", L"m", text) == SI_Error::SI_INSERTED);
    std::string serialized;
    REQUIRE(multiline.Save(serialized) == SI_Error::SI_OK);
    CSimpleIniW parsed(true, false, true);
    CHECK(parsed.LoadData(serialized.data(), serialized.size()) == SI_Error::SI_OK);
    CHECK(std::wstring(parsed.GetValue(L"s", L"m", L"")) == text);
}

TEST_CASE("An allocation failure in an incremental load keeps the updates made before it", "[simpleini]")
{
    CSimpleIniW incremental(true);
    REQUIRE(incremental.LoadData("[s]\nx=old\ny=old") == SI_Error::SI_OK);
    // Parser buffer, then one value copy per update.
    failNthArrayAllocation = 3;
    SI_Error const loaded = incremental.LoadData("[s]\nx=new\ny=new");
    int const remaining = failNthArrayAllocation;
    failNthArrayAllocation = 0;
    CHECK(loaded == SI_Error::SI_NOMEM);
    CHECK(remaining == 0);
    CHECK(std::wstring(incremental.GetValue(L"s", L"x")) == L"new");
    CHECK(std::wstring(incremental.GetValue(L"s", L"y")) == L"old");
}
