#pragma once
#include <windows.h>
#include <atomic>

namespace i18n {
// 数值同时用于用户偏好和安装程序，新增语言时只往后追加。
enum class Language : DWORD { Auto, Simplified, Traditional, English, Japanese, Korean,
                              German, French, Spanish, Portuguese, Russian };
constexpr auto settings=L"Software\\FengZip";
constexpr bool valid(DWORD id){return id<=DWORD(Language::Russian);}
inline Language preference(){
 DWORD id=0,size=sizeof(id);
 if(RegGetValueW(HKEY_CURRENT_USER,settings,L"Language",RRF_RT_REG_DWORD,nullptr,&id,&size)!=ERROR_SUCCESS||
    size!=sizeof(id)||!valid(id))return Language::Auto;
 return Language(id);
}
inline Language systemLanguage(LANGID id){
 switch(PRIMARYLANGID(id)){
 case LANG_CHINESE:
  switch(SUBLANGID(id)){
  case SUBLANG_CHINESE_TRADITIONAL:case SUBLANG_CHINESE_HONGKONG:case SUBLANG_CHINESE_MACAU:case 0x1f:
   return Language::Traditional;
  default:return Language::Simplified;
  }
 case LANG_JAPANESE:return Language::Japanese;
 case LANG_KOREAN:return Language::Korean;
 case LANG_GERMAN:return Language::German;
 case LANG_FRENCH:return Language::French;
 case LANG_SPANISH:return Language::Spanish;
 case LANG_PORTUGUESE:return Language::Portuguese;
 case LANG_RUSSIAN:return Language::Russian;
 default:return Language::English;
 }
}
inline Language resolve(Language language){
 return language==Language::Auto?systemLanguage(GetUserDefaultUILanguage()):language;
}
inline std::atomic<Language> active{Language::Simplified};
inline Language current(){return active.load();}
inline bool save(Language language){
 return valid(DWORD(language))&&RegSetKeyValueW(HKEY_CURRENT_USER,settings,L"Language",REG_DWORD,&language,sizeof(language))==ERROR_SUCCESS;
}
}
