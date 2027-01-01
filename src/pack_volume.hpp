#pragma once
namespace packing {
constexpr wchar_t noVolumes[]=L"不分卷";
constexpr wchar_t volumeError[]=L"请填写正整数和单位，例如 25 MB、1 GB 或 100 MiB。纯数字按 MiB 计算，留空不分卷。";
inline DWORD parseVolume(S text){
 if(text.empty()||text==noVolumes||text==tr(noVolumes))return 0;
 size_t i=0;
 while(i<text.size()&&text[i]==L' ')++i;
 auto start=i;
 DWORD amount=0;
 while(i<text.size()&&text[i]>=L'0'&&text[i]<=L'9'){
  if(i-start>=6)return MAXDWORD;
  amount=amount*10+(text[i++]-L'0');
 }
 if(!amount)return MAXDWORD;
 while(i<text.size()&&text[i]==L' ')++i;
 while(text.size()>i&&text.back()==L' ')text.pop_back();
 auto unit=lower(text.substr(i));
 if(unit==L"gb")amount*=1000;
 else if(unit==L"gib")amount*=1024;
 else if(!unit.empty()&&unit!=L"mb"&&unit!=L"mib")return MAXDWORD;
 if(unit==L"gb"||unit==L"mb")amount|=menu::decimalMB;
 return menu::validVolume(amount)?amount:MAXDWORD;
}
inline S volumeLabel(DWORD value){
 if(!value)return tr(noVolumes);
 bool decimal=(value&menu::decimalMB)!=0;
 auto amount=value&~menu::decimalMB;
 auto scale=decimal?1000u:1024u;
 if(amount%scale==0)return to_wstring(amount/scale)+(decimal?L" GB":L" GiB");
 return to_wstring(amount)+(decimal?L" MB":L" MiB");
}
inline void volumeChoices(HWND combo,DWORD value=0){
 for(auto label:{tr(L"不分卷"),L"25 MB",L"100 MB",L"500 MB",L"1 GB",L"2 GB",L"4 GB"})
  SendMessageW(combo,CB_ADDSTRING,0,(LPARAM)label);
 SendMessageW(combo,CB_LIMITTEXT,24,0);
 if(value)SetWindowTextW(combo,volumeLabel(value).c_str());
 else SendMessageW(combo,CB_SETCUEBANNER,0,(LPARAM)tr(noVolumes));
}
constexpr UINT estimateReady=WM_APP+96;
struct VolumeEstimate{
 vector<U> sizes;
 U total=0;
 atomic_bool ready=false;
 // 只读元数据，不跟随链接。遇到无法访问的条目时不显示残缺的估算。
 bool measure(const vector<P>& paths,stop_token stop){
  auto left=fengzip::zipEntries;
  auto add=[&](const P& path,bool* folder=nullptr){
   WIN32_FILE_ATTRIBUTE_DATA info{};
   if(stop.stop_requested()||!left||!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&info)||
      (info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))return false;
   --left;
   bool directory=(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0;
   if(folder)*folder=directory;
   if(!directory){
    U bytes=(U(info.nFileSizeHigh)<<32)|info.nFileSizeLow;
    if(bytes>UINT64_MAX-total)return false;
    total+=bytes;
   }
   return true;
  };
  for(auto& source:paths){
   auto path=extendedPath(source);auto before=total;
   bool folder=false;
   if(!add(path,&folder))return false;
   if(folder)for(auto& item:fs::recursive_directory_iterator(path))
    if(!add(item.path()))return false;
   sizes.push_back(total-before);
  }
  return true;
 }
 U count(U capacity,bool separate)const{
  auto parts=[&](U n){return n?1+(n-1)/capacity:1;};
  if(!separate)return parts(total);
  U result=0;for(auto n:sizes)result+=parts(n);
  return result;
 }
};
} // namespace packing
