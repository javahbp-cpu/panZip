#include <windows.h>
#include <shlobj.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;
using namespace std::string_literals;
constexpr wchar_t shellId[] = L"{2A103E05-FC47-4BF1-8407-A8FB47D08BC9}";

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
            auto drop = get(key + L"\\shellex\\DropHandler");
            if (drop.empty() || equal(drop, shellId)) {
                RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str());
            } else {
                // 第三方后来接管了拖放，只移除本程序的图标和打开命令。
                RegDeleteTreeW(HKEY_CURRENT_USER, (key + L"\\shell\\open").c_str());
                if (equal(get(key + L"\\DefaultIcon"), L"\"" + app.native() + L"\",0")) {
                    RegDeleteTreeW(HKEY_CURRENT_USER, (key + L"\\DefaultIcon").c_str());
                }
                RegDeleteKeyValueW(HKEY_CURRENT_USER, key.c_str(), nullptr);
            }
            RegDeleteKeyValueW(HKEY_CURRENT_USER, (classes + ext + L"\\OpenWithProgids").c_str(), id.c_str());
        }
    }
    if (equal(get(L"Software\\RegisteredApplications", L"panZip"), capabilities)) {
        RegDeleteKeyValueW(HKEY_CURRENT_USER, L"Software\\RegisteredApplications", L"panZip");
    }
    RegDeleteTreeW(HKEY_CURRENT_USER, capabilities.c_str());
}

// 应用内更新只替换主程序，卸载助手可能仍来自较早的安装包。
// 只接受主程序资源中的数字版本，不能沿注册表给出的任意路径删除文件。
std::wstring installedVersion(const fs::path& app) {
    if (!regular(app)) return {};
    DWORD ignored = 0;
    auto bytes = GetFileVersionInfoSizeW(app.c_str(), &ignored);
    if (!bytes || bytes > 1024 * 1024) return {};
    std::vector<char> data(bytes);
    void* value = nullptr;
    UINT size = 0;
    if (!GetFileVersionInfoW(app.c_str(), 0, bytes, data.data()) ||
        !VerQueryValueW(data.data(), L"\\", &value, &size) ||
        !value || size < sizeof(VS_FIXEDFILEINFO)) {
        return {};
    }
    auto info = static_cast<const VS_FIXEDFILEINFO*>(value);
    if (info->dwSignature != VS_FFI_SIGNATURE) return {};
    return std::to_wstring(HIWORD(info->dwFileVersionMS)) + L"." +
           std::to_wstring(LOWORD(info->dwFileVersionMS)) + L"." +
           std::to_wstring(HIWORD(info->dwFileVersionLS));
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
    auto version = installedVersion(app);
    if (version.empty()) return;
    auto folder = shell / version;
    auto copy = folder / L"panZip.exe";
    auto dll = folder / L"panZipShell.dll";
    if (!realDirectory(data) || !realDirectory(shell) || !realDirectory(folder) ||
        !regular(dll) || !sameProgram(app, copy)) {
        return;
    }

    auto classes = L"Software\\Classes\\"s;
    auto id = std::wstring(shellId);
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
    // 便携版可能仍保有文件关联。卸载菜单组件时只解除指向此组件的拖放。
    auto drop = classes + L"panZip.Archive.zip\\shellex\\DropHandler";
    if (equal(get(drop), id)) {
        RegDeleteKeyValueW(HKEY_CURRENT_USER, drop.c_str(), nullptr);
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
    return 0;
}
