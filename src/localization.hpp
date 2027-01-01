#pragma once
#include "language.hpp"
#include <map>
#include <string>
#include <string_view>

namespace i18n {
inline constexpr LPCWSTR names[]={L"",L"简体中文",L"繁體中文",L"English",L"日本語",L"한국어",
                                  L"Deutsch",L"Français",L"Español",L"Português (Brasil)",L"Русский"};
static_assert(std::size(names)==DWORD(Language::Russian)+1);
using Catalog=std::map<std::wstring,std::wstring,std::less<>>;
// 已交给 Win32 的文字指针可能跨消息使用。只加载选过的语言，表加载后只读，直到进程退出。
inline Catalog catalogs[std::size(names)];
inline LPCWSTR lookup(std::wstring_view key){
 auto lang=current();
 if(lang==Language::Simplified)return nullptr;
 auto& table=catalogs[DWORD(lang)];
 auto it=table.find(key);
 return it==table.end()?nullptr:it->second.c_str();
}
inline void prepare(Language lang,std::wstring_view data){
 auto& table=catalogs[DWORD(lang)];
 if(!table.empty())return;
 Catalog next;
 while(!data.empty()){
  auto key=data.find(L'\0'),value=data.find(L'\0',key+1);
  if(!key||key==data.npos||value==data.npos||value<=key+1||
     !next.emplace(data.substr(0,key),data.substr(key+1,value-key-1)).second)
   throw std::wstring(L"Invalid panZip language resource");
  data.remove_prefix(value+1);
 }
 if(next.empty())throw std::wstring(L"Missing panZip language resource");
 table.swap(next);
}
// 对话框第一次初始化时只处理资源自带的标题、标签和按钮，绝不读取用户输入和文件列表。
inline void localizeDialog(HWND w){
 if(current()==Language::Simplified)return;
 auto set=[](HWND c){
  wchar_t s[256];int n=GetWindowTextW(c,s,int(std::size(s)));
  if(n>0&&n<int(std::size(s))-1)if(auto text=lookup({s,size_t(n)}))SetWindowTextW(c,text);
 };
 set(w);
 for(HWND c=GetWindow(w,GW_CHILD);c;c=GetWindow(c,GW_HWNDNEXT)){
  wchar_t cls[32]{};
  GetClassNameW(c,cls,int(std::size(cls)));
  if(!_wcsicmp(cls,L"Static")||!_wcsicmp(cls,L"Button"))set(c);
 }
}
}
inline LPCWSTR tr(LPCWSTR source){
 if(auto text=i18n::lookup(source))return text;
 return source;
}
