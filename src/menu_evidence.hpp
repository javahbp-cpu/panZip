#pragma once
#include <winevt.h>
#include <sstream>

namespace menuCheck::evidence {
// 所有证据均按本机时间显示，只保留类别、时间和错误码，不把路径和原始日志带进报告。
U seconds(FILETIME t){return (U(t.dwHighDateTime)<<32|t.dwLowDateTime)/10000000;}
U now(){FILETIME t;GetSystemTimeAsFileTime(&t);return seconds(t);}
S clockText(U when){
 FILETIME t{DWORD(when*10000000),DWORD((when*10000000)>>32)};
 SYSTEMTIME utc{},local{};wchar_t buf[40]{};
 if(!FileTimeToSystemTime(&t,&utc)||!SystemTimeToTzSpecificLocalTime(nullptr,&utc,&local))return L"时间未知";
 swprintf(buf,40,L"%02u-%02u %02u:%02u:%02u",local.wMonth,local.wDay,local.wHour,local.wMinute,local.wSecond);
 return buf;
}
struct Window{
 U start,end;
 bool contains(U t)const{return t&&start<=t&&t<=end;}
};
S trim(const S& s){
 auto first=s.find_first_not_of(L" \t\r\n\ufeff");
 return first==S::npos?S{}:s.substr(first,s.find_last_not_of(L" \t\r\n")-first+1);
}
struct Targets{
 S app,dll,device;
 explicit Targets(const P& dir){
  app=lower((dir/L"panZip.exe").lexically_normal().wstring());
  dll=lower((dir/L"panZipShell.dll").lexically_normal().wstring());
  wchar_t name[1024]{};
  if(app.size()>2&&app[1]==L':'&&QueryDosDeviceW(app.substr(0,2).c_str(),name,1024))device=lower(name);
 }
 S match(S raw)const{
  auto s=lower(trim(raw));
  if(s.starts_with(L"file:_"))s.erase(0,6);
  if(s.size()>1&&s.front()==L'"'&&s.back()==L'"')s=s.substr(1,s.size()-2);
  replace(s.begin(),s.end(),L'/',L'\\');
  if(s.starts_with(L"\\??\\")||s.starts_with(L"\\\\?\\"))s.erase(0,4);
  if(!device.empty()&&s.starts_with(device+L"\\"))s=app.substr(0,2)+s.substr(device.size());
  if(s==app)return L"菜单程序";
  if(s==dll)return L"菜单 DLL";
  for(auto& key:{integration::verb,integration::handler,integration::singleKeys[0],integration::singleKeys[1]}){
   auto k=lower(key);
   for(auto prefix:{L"hkcu\\",L"hkey_current_user\\"})
    if(s==prefix+k||s.starts_with(prefix+k+L"\\"))return L"菜单注册项";
  }
  return {};
 }
};
struct Result{
 S confirmed,suspect,notes;
 unsigned hits=0;
 void hit(U t,const S& source,const S& target){
  if(++hits<=6)confirmed+=L"已确认    "+clockText(t)+L"  "+source+L"  "+target+L"\r\n";
 }
 S text()const{
  return confirmed+(hits>6?L"其余匹配记录 "+to_wstring(hits-6)+L" 条\r\n":L"")+suspect+notes;
 }
};
// 仅选取实际执行的阻止事件。审计、仅检测、允许和操作失败不作为拦截依据。
struct Log{
 LPCWSTR name,provider,channel,filter;
};
constexpr Log logs[]={
 {L"AppLocker",L"Microsoft-Windows-AppLocker",L"Microsoft-Windows-AppLocker/EXE and DLL",L"EventID=8004"},
 {L"应用控制",L"Microsoft-Windows-CodeIntegrity",L"Microsoft-Windows-CodeIntegrity/Operational",L"EventID=3077"},
 {L"Defender",L"Microsoft-Windows-Windows Defender",L"Microsoft-Windows-Windows Defender/Operational",L"EventID=1117 or EventID=1121 or EventID=1123"}
};
struct Fields{
 vector<EVT_VARIANT> values;
 DWORD count=0;
 bool render(EVT_HANDLE context,EVT_HANDLE item){
  DWORD bytes=0;
  EvtRender(context,item,EvtRenderEventValues,0,nullptr,&bytes,&count);
  if(!bytes||bytes>256*1024||GetLastError()!=ERROR_INSUFFICIENT_BUFFER)return false;
  values.resize((bytes+sizeof(EVT_VARIANT)-1)/sizeof(EVT_VARIANT));
  return EvtRender(context,item,EvtRenderEventValues,bytes,values.data(),&bytes,&count)&&count<=values.size();
 }
 S str(unsigned i)const{
  if(i>=count)return {};
  auto& v=values[i];
  if(v.Type==EvtVarTypeString&&v.StringVal)return v.StringVal;
  if(v.Type==EvtVarTypeUInt32||v.Type==EvtVarTypeHexInt32)return to_wstring(v.UInt32Val);
  return {};
 }
};
template<class Field>void classify(Result& r,const Targets& targets,const S& provider,unsigned id,U t,Field field){
 S target,action;
 if(provider==logs[0].provider&&id==8004){
  target=targets.match(field(17));if(target.empty())target=targets.match(field(10));
  action=L"AppLocker 8004 阻止执行";
 }else if(provider==logs[1].provider&&id==3077){
  target=targets.match(field(1));action=L"应用控制 3077 拒绝加载";
 }else if(provider==logs[2].provider){
  if(id==1117){
   auto error=lower(trim(field(32))),a=lower(trim(field(30)));
   if(error!=L"0"&&error!=L"0x00000000"&&error!=L"0x0")return;
   if(a==L"隔离"||a==L"已隔离"||a==L"quarantine")action=L"Defender 1117 隔离";
   else if(a==L"删除"||a==L"移除"||a==L"remove")action=L"Defender 1117 删除";
   else if(a==L"阻止"||a==L"block")action=L"Defender 1117 阻止";
   else return;
   target=targets.match(field(21));
  }else if(id==1121||id==1123){
   target=targets.match(field(6));
   if(target.empty()&&id==1121)target=targets.match(field(13));
   action=id==1121?L"Defender 1121 阻止相关操作":L"Defender 1123 阻止受保护目录写入";
  }
 }
 if(!target.empty())r.hit(t,action,target);
}
using Event=unique_ptr<void,decltype(&EvtClose)>;
void scan(Result& r,const Targets& targets,Window period,const Log& log){
 auto current=now();
 S query=L"*[System[Provider[@Name='"+S(log.provider)+L"'] and ("+log.filter+L") and TimeCreated[timediff(@SystemTime) <= "+
         to_wstring((current-min(current,period.start)+2)*1000)+L"]]]";
 Event system(EvtCreateRenderContext(0,nullptr,EvtRenderContextSystem),EvtClose);
 Event data(EvtCreateRenderContext(0,nullptr,EvtRenderContextUser),EvtClose);
 Event stream(EvtQuery(nullptr,log.channel,query.c_str(),EvtQueryChannelPath|EvtQueryReverseDirection),EvtClose);
 auto fail=[&](DWORD e){r.notes+=S(log.name)+L"    未能完整读取，Windows 错误 "+to_wstring(e)+L"\r\n";};
 if(!stream||!system||!data){fail(GetLastError());return;}
 Fields sys,fields;unsigned before=r.hits;
 const auto started=GetTickCount64();
 for(int i=0;i<128;i++){
  if(GetTickCount64()-started>=400){fail(ERROR_TIMEOUT);return;}
  DWORD got=0;EVT_HANDLE raw=nullptr;
  if(!EvtNext(stream.get(),1,&raw,300,0,&got)){
   DWORD e=GetLastError();
   if(e!=ERROR_NO_MORE_ITEMS){fail(e);return;}
   if(before==r.hits)r.notes+=S(log.name)+L"    未找到匹配的阻止记录\r\n";
   return;
  }
  Event item(raw,EvtClose);
  if(!sys.render(system.get(),item.get())||sys.count<=EvtSystemTimeCreated||
     sys.values[EvtSystemTimeCreated].Type!=EvtVarTypeFileTime||sys.values[EvtSystemEventID].Type!=EvtVarTypeUInt16){
   fail(ERROR_INVALID_DATA);return;
  }
  U t=sys.values[EvtSystemTimeCreated].FileTimeVal/10000000;
  if(!period.contains(t))continue;
  if(!fields.render(data.get(),item.get())){fail(ERROR_INVALID_DATA);return;}
  classify(r,targets,sys.str(EvtSystemProviderName),sys.values[EvtSystemEventID].UInt16Val,t,
           [&](unsigned j){return fields.str(j);});
 }
 r.notes+=S(log.name)+L"    仅检查最近 128 条候选事件\r\n";
}
// 火绒手动导出的文本。只信任同一条记录的明确字段，摘要中出现关键词不等于阻止。
U parseLocal(S text){
 if(text.size()<17||text.size()>26)return 0;
 auto fraction=text.find(L'.');
 if(fraction!=S::npos&&fraction+1<text.size()&&text.find_first_not_of(L"0123456789",fraction+1)==S::npos)text.resize(fraction);
 replace(text.begin(),text.end(),L'/',L'-');
 replace(text.begin(),text.end(),L'T',L' ');
 unsigned y,m,d,h,a,s;wchar_t extra;
 if(swscanf(text.c_str(),L"%4u-%2u-%2u %2u:%2u:%2u%c",&y,&m,&d,&h,&a,&s,&extra)!=6||
    y<2000||y>2100||h>23||a>59||s>59)return 0;
 SYSTEMTIME local{WORD(y),WORD(m),0,WORD(d),WORD(h),WORD(a),WORD(s),0},utc{};FILETIME ft{};
 return TzSpecificLocalTimeToSystemTime(nullptr,&local,&utc)&&SystemTimeToFileTime(&utc,&ft)?seconds(ft):0;
}
int fieldId(const S& key){
 if(key==L"时间"||key==L"日期时间"||key==L"发生时间"||key==L"操作时间"||key==L"日志时间")return 0;
 if(key==L"目标"||key==L"目标文件"||key==L"目标路径"||key==L"目标对象"||key==L"目标文件路径"||key==L"操作对象"||key==L"文件路径"||key==L"对象路径"||key==L"注册表项"||key==L"对象")return 1;
 if(key==L"操作结果"||key==L"防御结果"||key==L"结果"||key==L"处理结果")return 2;
 if(key==L"操作进程"||key==L"进程路径"||key==L"进程")return 3;
 if(key==L"概要"||key==L"详情"||key==L"事件描述")return 4;
 return -1;
}
using Row=array<S,5>;
struct Import{
 Result result;
 unsigned records=0,related=0,unresolved=0,skipped=0;
 void read(const Row& row,const Targets& targets,Window range){
  if(row[2].empty()||(row[1].empty()&&row[4].empty()))return;
  ++records;
  auto target=targets.match(row[1]);auto name=lower(row[1]);
  bool hint=name==L"panzipshell.dll"||name==L"panzip.exe"||lower(row[4]).find(L"panzipshell.dll")!=S::npos;
  if(target.empty()&&!hint)return;
  U t=parseLocal(row[0]);
  if(!range.contains(t)){++skipped;return;}
  ++related;
  auto& a=row[2];
  if(a==L"放行"||a==L"允许"||a==L"已允许"||a==L"仅记录"||a==L"已放行"||a==L"忽略")return;
  if(a!=L"已拦截"&&a!=L"拦截"&&a!=L"已阻止"&&a!=L"阻止"&&a!=L"已隔离"&&a!=L"隔离"&&a!=L"已拒绝"&&a!=L"已删除"){
   ++unresolved;return;
  }
  if(!target.empty())result.hit(t,L"火绒导入记录显示"+a,target);
  else if((name==L"panzipshell.dll"||name==L"panzip.exe")&&lower(row[3]).ends_with(L"\\explorer.exe"))
   result.suspect=L"高度疑似    火绒记录涉及同名组件和资源管理器，但缺少完整目标路径。\r\n";
  else ++unresolved;
 }
};
vector<S> splitRow(const S& line,wchar_t separator){
 vector<S> cols;S cell;bool quoted=false;
 for(size_t i=0;i<line.size();i++){
  auto c=line[i];
  if(c==L'"'){
   if(quoted&&i+1<line.size()&&line[i+1]==L'"'){cell+=c;++i;}
   else quoted=!quoted;
  }else if(!quoted&&c==separator){
   if(cols.size()>=96)return {};
   cols.push_back(trim(cell));cell.clear();
  }else cell+=c;
 }
 if(quoted)return {};
 cols.push_back(trim(cell));return cols;
}
Result analyze(const S& text,const Targets& targets,Window period){
 Import parsed;Row row{};wistringstream in(text);S line;vector<int> ids;wchar_t separator=0;
 auto flush=[&]{parsed.read(row,targets,period);row={};};
 while(getline(in,line)){
  if(line.size()>32768){row={};continue;}
  if(!line.empty()&&line.back()==L'\r')line.pop_back();
  if(line.empty()){flush();continue;}
  if(!separator){
   for(auto sep:{L'\t',L',',L';',L'|'})if(line.find(sep)!=S::npos){
    vector<int> header;unsigned found=0;
    for(auto& key:splitRow(line,sep)){
     int id=fieldId(key);header.push_back(id);
     if(id>=0)found|=1u<<id;
    }
    if((found&5)==5&&(found&18)){ids=std::move(header);separator=sep;break;}
   }
   if(separator)continue;
   auto at=line.find_first_of(L":：");
   if(at==S::npos)continue;
   auto id=fieldId(trim(line.substr(0,at)));if(id<0)continue;
   if(id==0)flush();
   if(id!=0&&row[0].empty())continue;
   if(!row[id].empty()){row={};continue;}
   row[id]=trim(line.substr(at+1));
  }else{
   auto cols=splitRow(line,separator);
   if(cols.size()!=ids.size())continue;
   for(size_t i=0;i<ids.size();i++)if(ids[i]>=0){
    if(!row[ids[i]].empty()&&row[ids[i]]!=cols[i]){row={};break;}
    row[ids[i]]=cols[i];
   }
   flush();
  }
 }
 flush();
 auto& r=parsed.result;
 if(!parsed.records)r.notes=L"火绒    未识别格式，请导出包含时间、目标路径和处理结果的 CSV 或文本。\r\n";
 else{
  r.notes=L"火绒    已读 "+to_wstring(parsed.records)+L" 条，时间范围内相关 "+to_wstring(parsed.related)+L" 条，明确命中 "+to_wstring(r.hits)+L" 条。\r\n";
  if(parsed.skipped)r.notes+=L"时间不匹配或无法识别的相关记录 "+to_wstring(parsed.skipped)+L" 条。\r\n";
  if(parsed.unresolved)r.notes+=L"缺少完整路径或处理结果不明确 "+to_wstring(parsed.unresolved)+L" 条，不据此认定。\r\n";
 }
 return r;
}
S logText(const string& data){
 check(!data.empty()&&data.size()<=8*1024*1024,L"请选择非空、8 MiB 以内的日志。");
 S text;
 if(data.starts_with("\xff\xfe")||data.starts_with("\xfe\xff")){
  check(data.size()%2==0,L"日志编码不完整。");
  bool le=BYTE(data[0])==255;
  for(size_t i=2;i<data.size();i+=2)text+=wchar_t(BYTE(data[i+!le])|(WORD(BYTE(data[i+le]))<<8));
 }else{
  UINT cp=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data.data(),int(data.size()),nullptr,0)?CP_UTF8:936;
  text=decode(data,cp);
 }
 check(text.find(L'\0')==S::npos&&!text.empty(),L"请选择文本格式的安全日志。");
 return text;
}
S openLog(HWND owner){
 wchar_t path[32768]{};OPENFILENAMEW of{sizeof(of)};of.hwndOwner=owner;of.lpstrFile=path;of.nMaxFile=32768;
 of.lpstrTitle=tr(L"选择火绒安全日志（导出本页日志）");
 S filter;
 auto add=[&](LPCWSTR label,LPCWSTR pattern){filter+=label;filter+=L'\0';filter+=pattern;filter+=L'\0';};
 add(tr(L"安全日志"),L"*.csv;*.txt;*.tsv;*.log");
 add(tr(L"所有文件"),L"*.*");of.lpstrFilter=filter.c_str();
 of.Flags=OFN_EXPLORER|OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
 if(!GetOpenFileNameW(&of))return {};
 ifstream f(P(path),ios::binary|ios::ate);
 auto n=f.tellg();check(f&&n>0&&n<=8*1024*1024,L"请选择可读、非空、8 MiB 以内的文本日志。");
 string data(size_t(n),0);f.seekg(0);check(bool(f.read(data.data(),n)),L"无法读取日志。");
 return logText(data);
}
}
