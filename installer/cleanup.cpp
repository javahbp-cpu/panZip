#include <windows.h>
#include <shlobj.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

#define PANZIP_TEXT_IMPL(value) #value
#define PANZIP_TEXT(value) PANZIP_TEXT_IMPL(value)

namespace fs = std::filesystem;
using namespace std::string_literals;

std::wstring get(const std::wstring& key, const wchar_t* value = nullptr) {
    std::wstring buffer(32768, L'\0');
    DWORD size = static_cast<DWORD>(buffer.size() * sizeof(wchar_t));
    if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), value, RRF_RT_REG_SZ,
                     nullptr, buffer.data(), &size) != ERROR_SUCCESS) {
        return {};
    }
    buffer.resize(size / sizeof(wchar_t) - 1);
    return buffer;
}

bool equal(std::wstring_view a, std::wstring_view b) {
    return !a.empty() && !b.empty() &&
           CompareStringOrdinal(a.data(), static_cast<int>(a.size()), b.data(),
                                static_cast<int>(b.size()), TRUE) == CSTR_EQUAL;
}

bool regular(const fs::path& path) {
    DWORD flags = GetFileAttributesW(path.c_str());
    return flags != INVALID_FILE_ATTRIBUTES &&
           !(flags & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY));
}

bool realDirectory(const fs::path& path) {
    DWORD flags = GetFileAttributesW(path.c_str());
    return flags != INVALID_FILE_ATTRIBUTES && (flags & FILE_ATTRIBUTE_DIRECTORY) &&
           !(flags & FILE_ATTRIBUTE_REPARSE_POINT);
}

bool sameProgram(const fs::path& first, const fs::path& second) {
    if (!regular(first) || !regular(second)) {
        return false;
    }
    std::ifstream left(first, std::ios::binary), right(second, std::ios::binary);
    std::array<char, 16384> a, b;
    do {
        left.read(a.data(), a.size());
        right.read(b.data(), b.size());
        auto size = left.gcount();
        if (size != right.gcount() || std::char_traits<char>::compare(a.data(), b.data(), size)) {
            return false;
        }
    } while (left && right);
    return left.eof() && right.eof() && !left.bad() && !right.bad();
}

void removeAssociations(const fs::path& app) {
    auto classes = L"Software\\Classes\\"s;
    auto capabilities = L"Software\\panZip\\Capabilities"s;
    if (!equal(get(capabilities, L"Executable"), app.native())) {
        return;
    }
    auto command = L"\"" + app.native() + L"\" /view \"%1\"";
    for (auto ext : {L".zip", L".rar", L".7z"}) {
        auto id = L"panZip.Archive"s + ext;
        auto key = classes + id;
        if (equal(get(key + L"\\shell\\open\\command"), command)) {
            RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str());
            RegDeleteKeyValueW(HKEY_CURRENT_USER, (classes + ext + L"\\OpenWithProgids").c_str(), id.c_str());
        }
    }
    if (equal(get(L"Software\\RegisteredApplications", L"panZip"), capabilities)) {
        RegDeleteKeyValueW(HKEY_CURRENT_USER, L"Software\\RegisteredApplications", L"panZip");
    }
    RegDeleteTreeW(HKEY_CURRENT_USER, capabilities.c_str());
}

void removeMenu(const fs::path& app) {
    PWSTR local = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local))) {
        return;
    }
    fs::path base(local);
    CoTaskMemFree(local);
    auto data = base / L"panZip";
    auto shell = data / L"Shell";
    auto folder = shell / PANZIP_TEXT(PANZIP_VERSION);
    auto copy = folder / L"panZip.exe";
    auto dll = folder / L"panZipShell.dll";
    if (!realDirectory(data) || !realDirectory(shell) || !realDirectory(folder) ||
        !regular(dll) || !sameProgram(app, copy)) {
        return;
    }

    auto classes = L"Software\\Classes\\"s;
    auto id = L"{2A103E05-FC47-4BF1-8407-A8FB47D08BC9}"s;
    auto verb = classes + L"AllFilesystemObjects\\shell\\FengZip";
    auto server = classes + L"CLSID\\" + id;
    if (get(verb, L"ExplorerCommandHandler") != id ||
        !equal(get(server + L"\\InprocServer32"), dll.native())) {
        return;
    }
    for (auto kind : {L"*", L"Directory"}) {
        auto key = classes + kind + L"\\shell\\panZip.Single";
        auto icon = L"\"" + copy.native() + L"\",0";
        if (get(key, L"Owner") == L"panZip.Single." + id && equal(get(key, L"Icon"), icon)) {
            RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str());
        }
    }
    RegDeleteTreeW(HKEY_CURRENT_USER, verb.c_str());
    RegDeleteTreeW(HKEY_CURRENT_USER, server.c_str());
    DeleteFileW(dll.c_str());
    DeleteFileW(copy.c_str());
    RemoveDirectoryW(folder.c_str());
    RemoveDirectoryW(shell.c_str());
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 3) {
        return 1;
    }
    fs::path app(argv[1]);
    removeAssociations(app);
    if (std::wstring_view(argv[2]) == L"1") {
        removeMenu(app);
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}
