#pragma once
#include "language.hpp"
#include <map>
#include <vector>
#include <string>
#include <string_view>

namespace i18n {
inline constexpr LPCWSTR names[]={L"",L"简体中文",L"繁體中文",L"English",L"日本語",L"한국어",
                                  L"Deutsch",L"Français",L"Español",L"Português (Brasil)",L"Русский"};
static_assert(std::size(names)==DWORD(Language::Russian)+1);
// 各语言共用原文索引。译文整块保存，切换语言后 Win32 仍可使用先前的文字指针。
using Index=std::map<std::wstring,size_t,std::less<>>;
inline Index keys;
struct Catalog{
 std::wstring text;
 std::vector<size_t> offsets;
};
inline Catalog catalogs[std::size(names)];
inline LPCWSTR lookup(std::wstring_view key){
 auto lang=current();
 if(lang==Language::Simplified)return nullptr;
 const auto& table=catalogs[DWORD(lang)];
 auto it=keys.find(key);
 if(it==keys.end()||it->second>=table.offsets.size())return nullptr;
 return table.text.c_str()+table.offsets[it->second];
}
inline void splitCatalog(std::wstring_view data,auto add){
 constexpr auto bad=L"Invalid panZip language resource";
 if(data.empty())throw std::wstring(bad);
 for(size_t pos=0;pos<data.size();){
  auto end=data.find(L'\0',pos);
  if(end==data.npos||end==pos||!add(pos,data.substr(pos,end-pos)))throw std::wstring(bad);
  pos=end+1;
 }
}
inline Index readIndex(std::wstring_view data){
 Index index;
 splitCatalog(data,[&](size_t,std::wstring_view key){return index.emplace(key,index.size()).second;});
 return index;
}
inline Catalog readCatalog(std::wstring data,size_t count){
 Catalog table;
 table.offsets.reserve(count);
 splitCatalog(data,[&](size_t pos,std::wstring_view){
  table.offsets.push_back(pos);
  return table.offsets.size()<=count;
 });
 if(table.offsets.size()!=count)throw std::wstring(L"Missing panZip language resource");
 table.text=std::move(data);
 return table;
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
