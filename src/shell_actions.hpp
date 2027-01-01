#pragma once
#include <string>
#include <filesystem>
#include <algorithm>
#include <array>

namespace menu {
inline constexpr GUID clsid={0x2A103E05,0xFC47,0x4BF1,{0x84,0x07,0xA8,0xFB,0x47,0xD0,0x8B,0xC9}};
enum Action : unsigned char {Root,Open,Here,Folder,Smart,Pack,Zip,Seven,Secure,TarGz,Separate,Customize,Count,Shortcut,DropZip};
inline constexpr wchar_t classId[]=L"{2A103E05-FC47-4BF1-8407-A8FB47D08BC9}";
inline constexpr wchar_t zipClass[]=L"panZip.Archive.zip";
inline constexpr wchar_t zipDropKey[]=L"Software\\Classes\\panZip.Archive.zip\\shellex\\DropHandler";
inline constexpr wchar_t zipDropArg[]=L"/dropzip";
inline bool zipDropEnabled(){
 wchar_t value[std::size(classId)]{};DWORD bytes=sizeof(value);
 return RegGetValueW(HKEY_CURRENT_USER,zipDropKey,nullptr,RRF_RT_REG_SZ,nullptr,value,&bytes)==ERROR_SUCCESS&&
        bytes==sizeof(value)&&!_wcsicmp(value,classId);
}
struct Item{const wchar_t* title;const wchar_t* arg;};
inline constexpr Item items[]={
 {L"panZip",L""},{L"打开压缩包",L"/view"},{L"解压到当前文件夹",L"/here"},
 {L"解压到同名文件夹",L"/folder"},{L"智能解压",L"/unpack"},
 {L"添加到压缩包…",L"/pack"},{L"压缩为 ZIP",L"/zip"},{L"压缩为 7Z",L"/7z"},{L"加密压缩…",L"/secure"},
 {L"压缩为 TAR.GZ",L"/targz"},{L"分别压缩…",L"/separate"},{L"自定义菜单…",L"/customize"}
};
static_assert(std::size(items)==Count);
// 固定命令编号，最高位表示隐藏。顺序和可见性一次写入当前用户配置。
using Order=std::array<BYTE,Count-1>;
inline constexpr BYTE hidden=0x80;
inline constexpr wchar_t settings[]=L"Software\\FengZip";
inline constexpr wchar_t orderKey[]=L"ExplorerOrder1";
inline Order defaults(){return {Open,Here,Folder,Smart,Pack,Zip,Seven,TarGz,Separate,Secure,Customize};}
inline Action actionOf(BYTE item){return Action(item&~hidden);}
inline bool valid(const Order& order){
 unsigned seen=0;bool visible=false;
 for(auto value:order){
  auto id=actionOf(value);
  if(id<=Root||id>=Count||(seen&(1u<<id)))return false;
  seen|=1u<<id;
  if(!(value&hidden))visible=true;
 }
 return visible;
}
inline Order readOrder(){
 Order order{};DWORD size=sizeof(order);
 if(RegGetValueW(HKEY_CURRENT_USER,settings,orderKey,RRF_RT_REG_BINARY,nullptr,order.data(),&size)!=ERROR_SUCCESS||
    size!=sizeof(order)||!valid(order))return defaults();
 return order;
}
inline bool writeOrder(const Order& order){
 return valid(order)&&RegSetKeyValueW(HKEY_CURRENT_USER,settings,orderKey,REG_BINARY,order.data(),sizeof(order))==ERROR_SUCCESS;
}
} // namespace menu
#include "menu_presets.hpp"
namespace menu {
// 只识别明确的分卷后缀，避免把报表.202 等普通文件当成压缩包。
struct Part{
 std::wstring prefix,tail;
 unsigned width=0,number=0;
 std::wstring name(unsigned n)const{
  auto digits=std::to_wstring(n);
  return prefix+std::wstring(width>digits.size()?width-digits.size():0,L'0')+digits+tail;
 }
};
inline Part part(const std::filesystem::path& path){
 auto original=path.filename().wstring(),name=original;
 CharLowerBuffW(name.data(),DWORD(name.size()));
 bool rar=name.ends_with(L".rar");
 auto pos=rar?name.rfind(L".part"):name.rfind(L'.');
 if(pos==std::wstring::npos)return {};
 if(!rar&&!(std::wstring_view(name).substr(0,pos).ends_with(L".zip")||
            std::wstring_view(name).substr(0,pos).ends_with(L".7z")))return {};
 auto start=pos+(rar?5:1),end=name.size()-(rar?4:0);
 if(start>=end||end-start>7||(!rar&&end-start<3))return {};
 unsigned n=0;
 for(auto i=start;i<end;i++){
  if(name[i]<L'0'||name[i]>L'9')return {};
  n=n*10+unsigned(name[i]-L'0');
 }
 if(!n)return {};
 unsigned width=name[start]==L'0'?unsigned(end-start):(rar?1u:3u);
 return {original.substr(0,start),original.substr(end),width,n};
}
inline bool legacyRarPart(const std::filesystem::path& path){
 auto ext=path.extension().wstring();
 if(ext.size()!=4)return false;
 CharLowerBuffW(ext.data(),4);
 return ext[1]==L'r'&&ext[2]>=L'0'&&ext[2]<=L'9'&&ext[3]>=L'0'&&ext[3]<=L'9';
}
inline bool archive(const std::filesystem::path& path){
 constexpr std::wstring_view formats=L"|.zip|.rar|.7z|.gz|.tar|.xz|.bz2|.tgz|.iso|.jar|.001|.cab|.wim|.apk|.zipx|.zst|.msi|.txz|.deb|.rpm|.tbz|.tbz2|.arj|.lzh|.lha|.dmg|.cpio|.vhd|.vhdx|.vmdk|.img|.udf|.chm|.z|.xar|.zstd|.tlz|.lzma|.br|.asar|.lz4|.uu|.uue|.xxe|.xpi|";
 auto ext=path.extension().wstring();
 if(legacyRarPart(path))return true;
 if(ext.size()>=4&&ext[1]>=L'0'&&ext[1]<=L'9'&&part(path).number)return true;
 if(ext.empty()||ext.size()>6)return false;
 CharLowerBuffW(ext.data(),DWORD(ext.size()));
 return formats.find(L"|"+ext+L"|")!=std::wstring_view::npos;
}
inline Action parse(const std::wstring& arg){
 if(arg==zipDropArg)return DropZip;
 if(arg.starts_with(presetPrefix))return Shortcut;
 for(int i=1;i<Count;i++)if(arg==items[i].arg)return Action(i);
 return Root;
}
}
