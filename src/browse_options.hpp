#pragma once
namespace browseOptions {
enum {Record=710,Clear,RecentBase=720,Restore=740,HideBase=750};
constexpr int maximum=10;
constexpr auto hiddenKey=L"HiddenTools",recordKey=L"RememberArchives";
constexpr int optionalTools[]={NEWZIP,ARCHIVE_MENU,VIEW,TEST,SCAN};
DWORD hidden=0;
vector<P> recent;
DWORD read(LPCWSTR name){
 DWORD value=0,len=sizeof(value);
 return RegGetValueW(HKEY_CURRENT_USER,menu::settings,name,RRF_RT_REG_DWORD,nullptr,&value,&len)==ERROR_SUCCESS?value:0;
}
void write(LPCWSTR name,DWORD value){
 check(RegSetKeyValueW(HKEY_CURRENT_USER,menu::settings,name,REG_DWORD,&value,sizeof(value))==ERROR_SUCCESS,tr(L"无法保存设置。"));
}
bool shown(int id){
 for(int i=0;i<int(size(optionalTools));++i)if(optionalTools[i]==id)return !(hidden&(1u<<i));
 return true;
}
P file(){return localData::storage()/L"Recent.dat";}
vector<P> recentPaths(){
 vector<P> paths;
 if(!read(recordKey))return paths;
 auto bytes=localData::load(file());localData::Reader r{bytes};
 while(!r.input.empty()){
  auto path=P(r.text());localData::valid(path.is_absolute()&&paths.size()<maximum);
  paths.push_back(std::move(path));
 }
 return paths;
}
void remember(const P& path){
 if(!path.is_absolute()||!read(recordKey))return;
 auto paths=recentPaths();
 erase_if(paths,[&](auto& p){return CompareStringOrdinal(p.c_str(),-1,path.c_str(),-1,TRUE)==CSTR_EQUAL;});
 paths.insert(paths.begin(),path);if(paths.size()>maximum)paths.resize(maximum);
 localData::Writer out;
 for(auto& p:paths)out.text(p.native());
 localData::save(file(),out.data);
}
void clear(){
 error_code ec;fs::remove(file(),ec);recent.clear();
 check(!ec,tr(L"无法清除最近记录，请检查文件是否正被占用。"));
}
void fillRecent(HMENU menu){
 bool enabled=read(recordKey);recent.clear();
 try{recent=recentPaths();}catch(...){AppendMenuW(menu,MF_GRAYED,0,tr(L"记录不可读，请清除后重试"));}
 for(size_t i=0;i<recent.size();++i){
  S path=nameSafety::visible(recent[i].native()),label;
  if(path.size()>76)path=path.substr(0,16)+L"…"+path.substr(path.size()-56);
  for(auto c:path){label+=c;if(c==L'&')label+=c;}
  AppendMenuW(menu,MF_STRING,RecentBase+i,label.c_str());
 }
 if(!recent.empty())AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
 AppendMenuW(menu,MF_STRING|(enabled?MF_CHECKED:0),Record,tr(L"记住最近打开的压缩包"));
 AppendMenuW(menu,MF_STRING,Clear,tr(L"清空记录"));
}
void fillToolbar(HMENU menu){
 for(int i=0;i<int(size(optionalTools));++i){
  int id=optionalTools[i];auto label=field(GetDlgItem(win,id));
  AppendMenuW(menu,MF_STRING|(shown(id)?MF_CHECKED:0),HideBase+i,label.c_str());
 }
 AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
 AppendMenuW(menu,MF_STRING,Restore,tr(L"恢复默认工具栏"));
}
}
