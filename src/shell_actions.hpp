#pragma once
#include <string>
#include <filesystem>
#include <algorithm>

namespace menu {
inline constexpr GUID clsid={0x2A103E05,0xFC47,0x4BF1,{0x84,0x07,0xA8,0xFB,0x47,0xD0,0x8B,0xC9}};
enum Action {Root,Open,Here,Folder,Smart,Pack,Zip,Seven,Secure,Count};
struct Item{const wchar_t* title;const wchar_t* arg;};
inline constexpr Item items[]={
 {L"panZip",L""},{L"打开压缩包",L"/view"},{L"解压到当前文件夹",L"/here"},
 {L"解压到同名文件夹",L"/folder"},{L"智能解压",L"/unpack"},
 {L"添加到压缩包…",L"/pack"},{L"压缩为 ZIP",L"/zip"},{L"压缩为 7Z",L"/7z"},{L"加密压缩…",L"/secure"}
};
static_assert(std::size(items)==Count);
inline bool archive(const std::filesystem::path& path){
 constexpr std::wstring_view formats=L"|.zip|.rar|.7z|.gz|.tar|.xz|.bz2|.tgz|.iso|.jar|.001|.cab|.wim|.apk|.zipx|.zst|.msi|.txz|.deb|.rpm|.tbz|.tbz2|.arj|.lzh|.lha|.dmg|.cpio|.vhd|.vhdx|.vmdk|.img|.udf|.chm|.z|.xar|.zstd|.tlz|.lzma|.br|.asar|.lz4|.uu|.uue|.xxe|.xpi|";
 auto ext=path.extension().wstring();
 if(ext.empty()||ext.size()>6)return false;
 CharLowerBuffW(ext.data(),DWORD(ext.size()));
 return formats.find(L"|"+ext+L"|")!=std::wstring_view::npos;
}
inline Action parse(const std::wstring& arg){
 for(int i=1;i<Count;i++)if(arg==items[i].arg)return Action(i);
 return Root;
}
}
