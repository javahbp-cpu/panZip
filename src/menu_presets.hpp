#pragma once
namespace menu {
// 仅存结构化参数，外壳不拼接用户填写的文字或路径。
inline constexpr wchar_t presetKey[]=L"ExplorerPresets1",presetPrefix[]=L"/preset:";
inline constexpr BYTE limit=8;
inline constexpr const wchar_t* suffixes[]={L".zip",L".7z",L".tar.gz",L".tar.xz",L".tar.bz2"};
inline constexpr Action operations[]={Pack,Separate,Smart,Folder,Here};
inline constexpr WORD encodings[]={0,936,65001,932,54936};
// 保持 ExplorerPresets1 的二进制布局和旧 MiB 值，用高位区分十进制 MB。
inline constexpr DWORD decimalMB=0x80000000;
inline constexpr bool validVolume(DWORD value){
 return (value&~decimalMB)<=999999&&value!=decimalMB;
}
enum Location:BYTE {Beside,Desktop,Chosen};
struct Preset{
 wchar_t title[25]{},folder[520]{};
 WORD cp=0;
 DWORD volume=0;
 BYTE position=Count-2,action=Pack,location=Beside,format=0,level=3,date=0,verify=0;
 bool extract()const{return action>=Here&&action<=Smart;}
 bool split()const{return format<2;}
 bool valid()const{
  if(!*title||title[std::size(title)-1]||folder[std::size(folder)-1]||location>Chosen)return false;
  for(auto c:std::wstring_view(title))if(c<32||c==L'&'||(c>=0x202a&&c<=0x202e))return false;
  if((location==Chosen)!=bool(*folder))return false;
  if(extract())return std::find(std::begin(encodings),std::end(encodings),cp)!=std::end(encodings)&&
   !format&&level==3&&!volume&&!date&&!verify;
  return (action==Pack||action==Separate)&&!cp&&format<std::size(suffixes)&&
   (level==0||level==1||level==3||level==5||level==7||level==9)&&
   (split()||(!volume&&level))&&validVolume(volume)&&date<=1&&verify<=1;
 }
};
inline std::wstring argument(const GUID& revision,BYTE index){
 wchar_t text[40]{};
 StringFromGUID2(revision,text,std::size(text));
 return std::wstring(presetPrefix)+text+std::to_wstring(index);
}
struct Presets{
 GUID revision{};
 DWORD count=0;
 Preset data[limit]{};
 bool valid()const{
  if(count>limit)return false;
  unsigned seen=0;
  for(DWORD i=0;i<count;i++){
   auto& item=data[i];unsigned pos=item.position&~hidden;
   if(!item.valid()||pos>=Count-1+count||(seen&(1u<<pos)))return false;
   seen|=1u<<pos;
  }
  return true;
 }
 // 只在执行时核对这次枚举使用的版本，避免旧菜单误执行刚换过的同名操作。
 const Preset* lookup(const std::wstring& arg)const{
  for(BYTE i=0;i<count;i++)
   if(!(data[i].position&hidden)&&arg==argument(revision,i))return &data[i];
  return nullptr;
 }
};
inline bool readPresets(Presets& out){
 DWORD bytes=sizeof(out);
 auto rc=RegGetValueW(HKEY_CURRENT_USER,settings,presetKey,RRF_RT_REG_BINARY,nullptr,&out,&bytes);
 if(rc==ERROR_SUCCESS&&bytes==sizeof(out)&&out.valid())return true;
 out={};return rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND;
}
inline bool writePresets(Presets& out){
 if(!out.valid())return false;
 if(!out.count){
  auto rc=RegDeleteKeyValueW(HKEY_CURRENT_USER,settings,presetKey);
  return rc==ERROR_SUCCESS||rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND;
 }
 return SUCCEEDED(CoCreateGuid(&out.revision))&&
  RegSetKeyValueW(HKEY_CURRENT_USER,settings,presetKey,REG_BINARY,&out,sizeof(out))==ERROR_SUCCESS;
}
// 保留原版固定命令的注册表格式。快捷操作记录其在完整列表中的插入位置。
struct Layout{
 BYTE entries[Count-1+limit]{};
 BYTE size=0;
 Layout(const Order& fixed,const Presets& custom):size(BYTE(fixed.size()+custom.count)){
  for(BYTE i=0;i<custom.count;i++){
   auto pos=custom.data[i].position;
   entries[pos&~hidden]=BYTE(Count+i)|(pos&hidden);
  }
  auto it=fixed.begin();
  for(BYTE i=0;i<size;i++)if(!entries[i])entries[i]=*it++;
 }
};
} // namespace menu
