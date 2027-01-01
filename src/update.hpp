#pragma once
#include <bcrypt.h>
#include <winhttp.h>
#include <array>
#include <cmath>
#include <condition_variable>
#include <list>
#include <yyjson.h>
#include "update_key.hpp"
#include "choice.hpp"

namespace updates {
constexpr char version[]="3.10.0";
constexpr size_t limit=64u<<20;
constexpr wchar_t settings[]=L"Software\\FengZip";
constexpr wchar_t releases[]=L"https://github.com/javahbp-cpu/panZip/releases/download/";
constexpr wchar_t localizedUrl[]=L"https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip.v3.update";
constexpr wchar_t manifestUrl[]=L"https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip.v2.update";
constexpr wchar_t legacyManifestUrl[]=L"https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip.update";
constexpr wchar_t giteeLatest[]=L"https://gitee.com/hu_bao_pan/panZip/releases/latest";
constexpr wchar_t giteeApi[]=L"https://gitee.com/api/v5/repos/hu_bao_pan/panZip/releases/latest";
constexpr wchar_t giteeReleases[]=L"https://gitee.com/hu_bao_pan/panZip/releases/download/";
constexpr size_t metadataLimit=64u<<10;
bool giteeUrl(const S& url){return url==giteeLatest||url==giteeApi||url.starts_with(giteeReleases);}
constexpr size_t manifestLimit=1024,localizedLimit=16u<<10;
struct MissingManifest{};
using Version=array<unsigned,3>;
bool enabled(){
 DWORD v=1,n=sizeof(v);
 auto rc=RegGetValueW(HKEY_CURRENT_USER,settings,L"AutoUpdate",RRF_RT_REG_DWORD,nullptr,&v,&n);
 return rc==ERROR_FILE_NOT_FOUND||(rc==ERROR_SUCCESS&&v==1);
}
void enable(bool on){
 DWORD value=on;
 check(RegSetKeyValueW(HKEY_CURRENT_USER,settings,L"AutoUpdate",REG_DWORD,&value,sizeof(value))==ERROR_SUCCESS,tr(L"无法保存自动更新设置。"));
}
unsigned number(string_view s){
 unsigned n=0;auto end=s.data()+s.size();auto r=from_chars(s.data(),end,n);
 check(r.ec==errc{}&&r.ptr==end&&(s.size()==1||s.front()!='0'),tr(L"更新清单的数字无效。"));return n;
}
Version parse(string_view text){
 Version v{};
 for(int i=0;i<3;i++){
  auto pos=text.find('.');
  check((pos==string_view::npos)==(i==2),tr(L"更新版本号无效。"));
  v[i]=number(text.substr(0,pos));check(v[i]<=65535,tr(L"更新版本号过大。"));
  if(i!=2)text.remove_prefix(pos+1);
 }
 return v;
}
string bytes(string_view hex,size_t length){
 check(hex.size()==length*2,tr(L"更新清单字段长度不正确。"));
 string out(length,0);
 for(size_t i=0;i<length;i++){
  unsigned b=0;auto p=hex.data()+2*i;auto r=from_chars(p,p+2,b,16);
  check(r.ec==errc{}&&r.ptr==p+2,tr(L"更新清单编码无效。"));out[i]=char(b);
 }
 return out;
}
struct Algorithm{
 BCRYPT_ALG_HANDLE h=nullptr;
 Algorithm(LPCWSTR name){check(BCryptOpenAlgorithmProvider(&h,name,nullptr,0)==0,tr(L"系统加密组件不可用。"));}
 ~Algorithm(){BCryptCloseAlgorithmProvider(h,0);}
};
string digest(string_view data){
 Algorithm alg(BCRYPT_SHA256_ALGORITHM);
 DWORD size=0,n=0;
 check(BCryptGetProperty(alg.h,BCRYPT_OBJECT_LENGTH,(PUCHAR)&size,sizeof(size),&n,0)==0,tr(L"无法初始化校验。"));
 vector<UCHAR> object(size);
 BCRYPT_HASH_HANDLE hash=nullptr;
 check(BCryptCreateHash(alg.h,&hash,object.data(),size,nullptr,0,0)==0,tr(L"无法创建校验。"));
 string result(32,0);
 bool ok=BCryptHashData(hash,(PUCHAR)data.data(),ULONG(data.size()),0)==0&&
         BCryptFinishHash(hash,(PUCHAR)result.data(),32,0)==0;
 BCryptDestroyHash(hash);check(ok,tr(L"无法完成 SHA-256 校验。"));return result;
}
// 摘要只显示短文本，拒绝异常编码、控制字符和改变文字方向的格式标记。
vector<S> readNotes(string_view raw,bool translation=false){
 constexpr auto error=L"更新内容格式无效。";
 check(!raw.empty()&&raw.size()<=(translation?1536:512),error);
 vector<S> notes;
 for(;;){
  auto end=raw.find('\n');
  auto part=raw.substr(0,end);
  auto line=decode(string(part));
  check(notes.size()<3&&!line.empty()&&line.size()<=(translation?128:36)&&utf8(line)==part&&
        line.front()!=L' '&&line.back()!=L' ',error);
  for(auto c:line)
   check(c>=32&&c!=L'|'&&!(c>=127&&c<=159)&&!(c>=0x200b&&c<=0x200f)&&
         !(c>=0x2028&&c<=0x202e)&&!(c>=0x2066&&c<=0x2069)&&c!=0xfeff,error);
  notes.push_back(std::move(line));
  if(end==string_view::npos)return notes;
  raw.remove_prefix(end+1);
 }
}
S bulletList(const vector<S>& notes,bool translated=false){
 S result;
 for(auto& note:notes){
  if(!result.empty())result+=L"\n";
  result+=S(L"•  ")+(translated?note.c_str():tr(note.c_str()));
 }
 return result;
}
struct Release{
 string tag,sha;unsigned size=0;vector<S> notes;bool gitee=false;
 // v3 按语言编号依次保存繁中到俄语，弹窗出现时再选择，允许检查期间切换语言。
 vector<vector<S>> translations;
};
// v1 供旧版读取。v2 把更新内容和目标程序放进同一份签名，不能单独替换说明。
Release verify(string_view text,bool localized=false){
 check(text.size()<=(localized?localizedLimit:manifestLimit),tr(L"更新清单过大。"));
 auto next=[&](){
  auto pos=text.find('|');check(pos!=string_view::npos,tr(L"更新清单格式无效。"));
  auto part=text.substr(0,pos);text.remove_prefix(pos+1);return part;
 };
 auto payload=text;
 auto scheme=next();bool hasNotes=scheme==(localized?"panZip-Windows-x64-v3":"panZip-Windows-x64-v2");
 check(hasNotes||(!localized&&scheme=="FengZip-Windows-x64-v1"&&payload.size()<512),tr(L"更新平台不匹配。"));
 string tag(next());parse(tag);
 auto size=number(next());check(size>0&&size<=limit,tr(L"更新文件大小无效。"));
 auto sha=bytes(next(),32);
 auto notes=hasNotes?next():string_view{};
 array<string_view,9> translations{};
 static_assert(translations.size()+1==DWORD(i18n::Language::Russian));
 if(localized)for(auto& lines:translations)lines=next();
 auto sig=bytes(text,64),pub=bytes(updateKey,72);
 auto hash=digest(payload.substr(0,payload.size()-text.size()-1));
 Algorithm alg(BCRYPT_ECDSA_P256_ALGORITHM);BCRYPT_KEY_HANDLE key=nullptr;
 check(BCryptImportKeyPair(alg.h,nullptr,BCRYPT_ECCPUBLIC_BLOB,&key,(PUCHAR)pub.data(),ULONG(pub.size()),0)==0,tr(L"更新公钥无效。"));
 bool ok=BCryptVerifySignature(key,nullptr,(PUCHAR)hash.data(),32,(PUCHAR)sig.data(),64,0)==0;
 BCryptDestroyKey(key);check(ok,tr(L"更新签名验证失败，已保留当前版本。"));
 Release result{tag,sha,size,hasNotes?readNotes(notes):vector<S>{}};
 if(localized)for(auto lines:translations){
  auto& translated=result.translations.emplace_back(readNotes(lines,true));
  check(translated.size()==result.notes.size(),tr(L"更新内容格式无效。"));
 }
 return result;
}
using Http=unique_ptr<void,decltype(&WinHttpCloseHandle)>;
struct Url{S host,path;};
Url split(const S& url,bool gitee=false){
 URL_COMPONENTS c{sizeof(c)};c.dwHostNameLength=c.dwUrlPathLength=c.dwExtraInfoLength=DWORD(-1);
 check(url.size()<16384&&WinHttpCrackUrl(url.c_str(),0,0,&c)&&c.nScheme==INTERNET_SCHEME_HTTPS&&c.nPort==443,tr(L"更新链接不安全。"));
 S host(c.lpszHostName,c.dwHostNameLength),path(c.lpszUrlPath,c.dwUrlPathLength);
 // 跳转也限定在当前下载源，切换源时从固定的版本地址重新请求。
 check(gitee?(host==L"gitee.com"||host==L"foruda.gitee.com"):
       (host==L"github.com"||host==L"release-assets.githubusercontent.com"||host==L"objects.githubusercontent.com"),tr(L"更新下载站点不受信任。"));
 if(c.dwExtraInfoLength)path.append(c.lpszExtraInfo,c.dwExtraInfoLength);
 return {host,path};
}
// 换源只替换固定前缀，版本号、文件大小和摘要仍取自用户确认的签名清单。
S alternate(const S& url){
 bool mirror=url.starts_with(giteeReleases);
 wstring_view base=mirror?giteeReleases:releases;
 check(url.starts_with(base)&&url.ends_with(L"/panZip.exe"),tr(L"更新文件地址无效。"));
 return S(mirror?releases:giteeReleases)+url.substr(base.size());
}
constexpr unsigned retryingDownload=UINT_MAX; // 超出更新包大小上限，仅用于进度提示。
struct RequestFailure{DWORD code;const wchar_t* step;};
inline void transferred(BOOL ok,const wchar_t* step){
 if(!ok)throw RequestFailure{GetLastError(),step};
}
template<class Send> string requestWithRetry(const S& url,stop_token stop,Send send,
                                             size_t expected=0,atomic<unsigned>* received=nullptr,atomic_bool* alternateUsed=nullptr){
 const bool manifest=url==localizedUrl||url==manifestUrl||url==legacyManifestUrl;
 const bool package=received&&expected&&expected<=limit&&(url.starts_with(releases)||url.starts_with(giteeReleases))&&url.ends_with(L"/panZip.exe");
 for(int attempt=0;;++attempt){
  check(!stop.stop_requested(),tr(L"更新已取消或超时。"));
  try{
   auto data=send(attempt!=0);
   check(!stop.stop_requested(),tr(L"更新已取消或超时。"));
   if(!package||attempt||data.size()>=expected)return data;
  }
  catch(const RequestFailure& e){
   check(!stop.stop_requested(),tr(L"更新已取消或超时。"));
   bool transient=e.code==ERROR_WINHTTP_TIMEOUT||e.code==ERROR_WINHTTP_CANNOT_CONNECT||
    e.code==ERROR_WINHTTP_CONNECTION_ERROR||e.code==ERROR_WINHTTP_NAME_NOT_RESOLVED||e.code==ERROR_WINHTTP_RESEND_REQUEST||
    e.code==ERROR_WINHTTP_INVALID_SERVER_RESPONSE;
   if(attempt||(!manifest&&!package)||!transient)
    throw S(tr(L"更新请求失败（"))+e.step+L"，WinHTTP "+to_wstring(e.code)+tr(L"）。请稍后重试。");
  }
  // 低速并行下载和断线重试共用一次换源机会。
  if(package&&alternateUsed&&alternateUsed->exchange(true))throw S(tr(L"更新下载中断。"));
  if(package)received->store(retryingDownload);
  for(int i=0;i<6&&!stop.stop_requested();++i)Sleep(50);
 }
}
// 一轮检查和确认后的下载共用连接。每次跳转仍独立校验 URL 并创建请求。
struct DownloadSession{
 Http session{nullptr,WinHttpCloseHandle};
 map<S,Http> servers;
 bool retried=false;
 atomic_bool* alternateUsed=nullptr;
 static constexpr auto error=L"无法连接更新服务，请检查网络和系统 TLS 支持。";
 string download(S url,size_t cap,stop_token stop,atomic<unsigned>* received=nullptr);
 private:
 string request(S url,size_t cap,stop_token stop,atomic<unsigned>* received,ULONGLONG started);
};
string DownloadSession::download(S url,size_t cap,stop_token stop,atomic<unsigned>* received){
 auto started=GetTickCount64();
 return requestWithRetry(url,stop,[&](bool retry){
  retried=retry;
  if(retry){servers.clear();session.reset();}
  return request(retry&&received?alternate(url):url,cap,stop,received,started);
 },cap,received,alternateUsed);
}
string DownloadSession::request(S url,size_t cap,stop_token stop,atomic<unsigned>* received,ULONGLONG started){
 check(!stop.stop_requested(),tr(L"更新已取消或超时。"));
 if(!session){
  // WinHTTP 的默认代理可能是直连。优先采用当前用户已启用的手动代理及例外列表。
  WINHTTP_CURRENT_USER_IE_PROXY_CONFIG cfg{};
  bool manual=WinHttpGetIEProxyConfigForCurrentUser(&cfg)&&cfg.lpszProxy&&*cfg.lpszProxy;
  Http opened(WinHttpOpen(L"panZip/3.10.0",manual?WINHTTP_ACCESS_TYPE_NAMED_PROXY:WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                           manual?cfg.lpszProxy:nullptr,manual?cfg.lpszProxyBypass:nullptr,0),WinHttpCloseHandle);
  GlobalFree(cfg.lpszProxy);GlobalFree(cfg.lpszProxyBypass);GlobalFree(cfg.lpszAutoConfigUrl);
  check(opened&&WinHttpSetTimeouts(opened.get(),3500,4000,5000,5000),error);
  DWORD tls=WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
  check(WinHttpSetOption(opened.get(),WINHTTP_OPTION_SECURE_PROTOCOLS,&tls,sizeof(tls)),error);
  session=std::move(opened);
 }
 const bool mirror=giteeUrl(url),releasePage=url==giteeLatest;
 const bool requestNotes=url==localizedUrl||url==manifestUrl||(mirror&&url.ends_with(L"/panZip.v3.update"));
 auto active=[&]{check(!stop.stop_requested()&&GetTickCount64()-started<120000,tr(L"更新已取消或超时。"));};
 for(int redirect=0;redirect<5;redirect++){
  active();auto u=split(url,mirror);
  auto& server=servers.try_emplace(u.host,nullptr,WinHttpCloseHandle).first->second;
  if(!server)server.reset(WinHttpConnect(session.get(),u.host.c_str(),443,0));
  transferred(bool(server),tr(L"连接服务器"));
  const wchar_t* json[]={L"application/json",nullptr};
  Http req(WinHttpOpenRequest(server.get(),L"GET",u.path.c_str(),nullptr,nullptr,releasePage?json:nullptr,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH),WinHttpCloseHandle);
  DWORD disable=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
  check(req&&WinHttpSetOption(req.get(),WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof(disable)),error);
  transferred(WinHttpSendRequest(req.get(),nullptr,0,nullptr,0,0,0),tr(L"发送请求"));active();
  transferred(WinHttpReceiveResponse(req.get(),nullptr),tr(L"接收响应"));active();
  DWORD code=0,n=sizeof(code);
  check(WinHttpQueryHeaders(req.get(),WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&code,&n,nullptr),error);
  if(code==301||code==302||code==303||code==307||code==308){
   vector<wchar_t> location(16384);n=DWORD(location.size()*sizeof(wchar_t));
   check(WinHttpQueryHeaders(req.get(),WINHTTP_QUERY_LOCATION,nullptr,location.data(),&n,nullptr),error);
   url.assign(location.data(),n/sizeof(wchar_t));continue;
  }
  if(requestNotes&&code==404)throw MissingManifest{};
  if(received&&(code==403||code==404||code==408||code==429||code>=500))
   throw RequestFailure{ERROR_WINHTTP_INVALID_SERVER_RESPONSE,tr(L"下载更新")};
  check(code==200,tr(L"更新服务暂时不可用，请稍后重试。"));
  string data;char buf[65536];
  if(received&&cap<=limit)data.reserve(cap);
  for(;;){
   active();DWORD got=0;transferred(WinHttpReadData(req.get(),buf,sizeof(buf),&got),tr(L"接收数据"));
   if(!got){active();return data;}
   check(data.size()+got<=cap,tr(L"更新文件超过预期大小。"));data.append(buf,got);
   if(received)received->store(unsigned(data.size()));
  }
 }
 throw S(tr(L"更新链接跳转过多。"));
}
inline string download(S url,size_t cap,stop_token stop,atomic<unsigned>* received=nullptr){
 return DownloadSession{}.download(std::move(url),cap,stop,received);
}
Version fileVersion(const P& file){
 DWORD dummy=0,n=GetFileVersionInfoSizeW(file.c_str(),&dummy);
 check(n&&n<1024*1024,tr(L"无法读取版本。"));
 vector<char> buf(n);void* value=nullptr;UINT size=0;
 check(GetFileVersionInfoW(file.c_str(),0,n,buf.data())&&
       ((VerQueryValueW(buf.data(),L"\\StringFileInfo\\040904b0\\ProductName",&value,&size)&&
         size==7&&wstring_view((wchar_t*)value,6)==L"panZip")||
        (VerQueryValueW(buf.data(),L"\\StringFileInfo\\080404b0\\ProductName",&value,&size)&&
         size==8&&wstring_view((wchar_t*)value,7)==L"FengZip"))&&
       VerQueryValueW(buf.data(),L"\\",&value,&size)&&size>=sizeof(VS_FIXEDFILEINFO),tr(L"程序版本信息不匹配。"));
 auto info=(VS_FIXEDFILEINFO*)value;
 return {HIWORD(info->dwFileVersionMS),LOWORD(info->dwFileVersionMS),HIWORD(info->dwFileVersionLS)};
}
struct Package{
 Release release;
 string data;
 void validate()const{
  if(data.size()<release.size)
   throw S(tr(L"更新下载不完整（已收到 "))+to_wstring(data.size())+L" / "+to_wstring(release.size)+tr(L" 字节）。已保留当前版本，请稍后重试。");
  check(data.size()==release.size,tr(L"更新文件超过预期大小，已保留当前版本。"));
  check(digest(data)==release.sha,tr(L"更新文件 SHA-256 校验失败，已保留当前版本。"));
 }
};
template<class Get> Release latest(Version installed,Get get,string* channel=nullptr){
 // 仅缺少附件（404）时兼容旧清单。超时、验签失败或内容异常都不能降级。
 Release rel;
 try{
  rel=verify(get(localizedUrl,localizedLimit),true);
 }catch(const MissingManifest&){
  try{
   rel=verify(get(manifestUrl,manifestLimit));
   check(!rel.notes.empty(),tr(L"更新清单缺少版本说明。"));
  }catch(const MissingManifest&){rel=verify(get(legacyManifestUrl,512));}
 }
 if(channel)*channel=rel.tag;
 return parse(rel.tag)>installed?rel:Release{};
}
// 公开发行页与 API 的 JSON 层次不同。只取正式版标签，绝不采用响应里的附件链接。
inline string giteeTag(string json,bool page){
 unique_ptr<yyjson_doc,decltype(&yyjson_doc_free)> doc(yyjson_read(json.data(),json.size(),0),yyjson_doc_free);
 auto root=yyjson_doc_get_root(doc.get());
 auto release=yyjson_obj_get(root,"release");
 auto tag=page?yyjson_obj_get(yyjson_obj_get(release,"tag"),"name"):yyjson_obj_get(root,"tag_name");
 auto preview=page?yyjson_obj_get(yyjson_obj_get(release,"release"),"is_prerelease"):yyjson_obj_get(root,"prerelease");
 check(yyjson_is_str(tag)&&yyjson_get_len(tag)<=18&&yyjson_is_false(preview),tr(L"Gitee 发行版信息无效。"));
 string name(yyjson_get_str(tag),yyjson_get_len(tag));
 check(name.starts_with('v'),tr(L"Gitee 版本号无效。"));parse(string_view(name).substr(1));
 return name;
}
template<class Get> Release giteeRelease(Get get,stop_token stop={}){
 string name;
 // 只有公开页不可用时才占用匿名 API 配额。清单下载、验签失败不换路径重试。
 try{name=giteeTag(get(giteeLatest,metadataLimit),true);}
 catch(const S&){
  if(stop.stop_requested())throw;
  name=giteeTag(get(giteeApi,metadataLimit),false);
 }
 auto base=S(giteeReleases)+decode(name);
 Release rel;
 try{rel=verify(get(base+L"/panZip.v3.update",localizedLimit),true);}
 catch(const MissingManifest&){rel=verify(get(base+L"/panZip.v2.update",manifestLimit));}
 check(!rel.notes.empty()&&name=="v"+rel.tag,tr(L"Gitee 更新清单与发行版不一致。"));
 rel.gitee=true;return rel;
}
struct Probe{Release release;S error;ULONGLONG finished=0;};
Release chooseSource(const Probe& github,const Probe& gitee){
 auto& a=github.release;auto& b=gitee.release;
 if(a.tag.empty()){
  if(b.tag.empty())throw S(L"GitHub：")+github.error+L"　Gitee："+gitee.error;
  return b;
 }
 if(b.tag.empty())return a;
 if(a.tag!=b.tag)return parse(a.tag)>parse(b.tag)?a:b;
 check(a.sha==b.sha&&a.size==b.size,tr(L"两个下载源的同版文件不一致，已停止更新。"));
 if(a.translations.empty()!=b.translations.empty())return a.translations.empty()?b:a;
 return a.notes.empty()||gitee.finished<=github.finished?b:a;
}
template<class Get> Package fetch(const Release& rel,Get get){
 Package pkg{rel,get(S(rel.gitee?giteeReleases:releases)+L"v"+decode(rel.tag)+L"/panZip.exe",rel.size)};
 pkg.validate();return pkg;
}
S hex(string_view data){
 static constexpr wchar_t digits[]=L"0123456789ABCDEF";
 S result;for(unsigned char c:data){result+=digits[c>>4];result+=digits[c&15];}return result;
}
string fileDigest(HANDLE file){
 LARGE_INTEGER n{};
 check(GetFileSizeEx(file,&n)&&n.QuadPart>0&&U(n.QuadPart)<=limit,tr(L"更新文件大小异常。"));
 string data(size_t(n.QuadPart),0);DWORD got=0;
 check(ReadFile(file,data.data(),DWORD(data.size()),&got,nullptr)&&got==data.size(),tr(L"读取更新文件失败。"));
 return digest(data);
}
P pending(const P& dir,const string& sha){return dir/(L".fengzip-"+hex(sha)+L".exe");}
// 只在短暂占用持续存在时打扰用户。重试仍需核对两个文件，不能覆盖被换过的程序。
bool retryUpdate(const P& target,DWORD error){
 S msg=tr(L"无法替换以下文件：\n")+target.wstring()+tr(L"\n\n请关闭其他 panZip 窗口，确认目录可写后点“重试”。\n点“取消”保留当前版本。");
 msg+=tr(L"\n\nWindows 错误 ")+to_wstring(error);
 return MessageBoxW(nullptr,msg.c_str(),tr(L"panZip 更新未完成"),MB_RETRYCANCEL|MB_ICONWARNING|MB_SETFOREGROUND)==IDRETRY;
}
int replaceUpdate(const P& source,const P& target,const S& expected,P& updated,
                  const function<bool(const P&,DWORD)>& retry=retryUpdate){
 for(;;){
  Handle self(CreateFileW(source.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
  if(self.h==INVALID_HANDLE_VALUE||pending(target.parent_path(),fileDigest(self))!=source)return 6;
  auto next=fileVersion(source);
  self.close();
  DWORD error=0;
  for(int i=0;i<12;i++){
   if(i)Sleep(250);
   Handle old(CreateFileW(target.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
   if(old.h==INVALID_HANDLE_VALUE)error=GetLastError();
   else{
    if(hex(fileDigest(old))!=expected)return 8;
    if(fileVersion(target)>=next)return 7;
    // 只有原本包含 Explorer 组件的桌面程序才联动更新菜单。
    auto module=LoadLibraryExW(target.c_str(),nullptr,LOAD_LIBRARY_AS_DATAFILE|LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    bool desktop=module&&FindResourceW(module,MAKEINTRESOURCEW(210),RT_RCDATA);
    if(module)FreeLibrary(module);
    old.close();
    if(MoveFileExW(source.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
     if(desktop)updated=target;
     return 0;
    }
    error=GetLastError();
   }
   if(error!=ERROR_SHARING_VIOLATION&&error!=ERROR_ACCESS_DENIED&&error!=ERROR_LOCK_VIOLATION)break;
  }
  if(!retry(target,error))return 9;
 }
}
// 通过继承的进程句柄确定目标，事件确保父进程退出前已取得路径，不接受自定义下载地址或目标路径。
int apply(const vector<S>& args,P& updated){
 if(args.size()!=4||args[2].size()!=64)return 2;
 Handle parent(reinterpret_cast<HANDLE>(uintptr_t(number(utf8(args[1])))));
 DWORD flags=0;
 if(!GetHandleInformation(parent,&flags)||!(flags&HANDLE_FLAG_INHERIT)||!GetProcessId(parent))return 2;
 wchar_t path[32768];DWORD len=32768;
 if(!QueryFullProcessImageNameW(parent,0,path,&len))return 3;
 P target=path;
 if(target.parent_path()!=home||target==executable||lower(target.extension().wstring())!=L".exe")return 4;
 Handle ready(reinterpret_cast<HANDLE>(uintptr_t(number(utf8(args[3])))));
 if(!SetEvent(ready))return 5;
 try{
  check(WaitForSingleObject(parent,15000)==WAIT_OBJECT_0,tr(L"原程序未正常退出。"));
  parent.close();ready.close();
  int code=replaceUpdate(executable,target,args[2],updated);
  if(code==6||code==8)throw S(code==6?tr(L"新版文件校验失败。"):tr(L"原程序已经改变，未覆盖该文件。"));
  return code;
 }catch(...){
  auto msg=failure()+tr(L"\n\n请重新打开以下程序，选择“工具 → 检查更新”。\n")+target.wstring();
  MessageBoxW(nullptr,msg.c_str(),tr(L"panZip 更新未完成"),MB_OK|MB_ICONWARNING);
  return 1;
 }
}
// 在同一卷中准备新版，启动前锁定文件并从磁盘再次核对。原 EXE 始终保留到原子替换。
void install(const Package& pkg){
 pkg.validate();
 auto path=pending(home,pkg.release.sha);
 Handle output(CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
 if(output.h!=INVALID_HANDLE_VALUE){
  DWORD n=0;
  bool ok=WriteFile(output,pkg.data.data(),pkg.release.size,&n,nullptr)&&n==pkg.release.size&&FlushFileBuffers(output);
  output.close();
  if(!ok){DeleteFileW(path.c_str());throw S(tr(L"写入更新失败，请检查可用空间。"));}
 }else check(GetLastError()==ERROR_FILE_EXISTS,tr(L"当前目录不可写，无法自动更新。"));
 Handle locked(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
 check(locked.h!=INVALID_HANDLE_VALUE&&fileDigest(locked)==pkg.release.sha&&fileVersion(path)==parse(pkg.release.tag),tr(L"新版文件验证失败。"));
 Handle old(CreateFileW(executable.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
 check(old.h!=INVALID_HANDLE_VALUE&&fileVersion(executable)<parse(pkg.release.tag),tr(L"当前程序已变化，取消更新。"));
 Handle parent;
 check(DuplicateHandle(GetCurrentProcess(),GetCurrentProcess(),GetCurrentProcess(),&parent.h,SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,TRUE,0),tr(L"无法准备更新。"));
 SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
 Handle ready(CreateEventW(&sa,TRUE,FALSE,nullptr));check(ready.h,tr(L"无法创建更新事件。"));
 HANDLE inherited[]={parent.h,ready.h};
 S command=quote(path.wstring())+L" --apply-update "+to_wstring(uintptr_t(parent.h))+L" "+hex(fileDigest(old))+L" "+to_wstring(uintptr_t(ready.h));
 STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);PROCESS_INFORMATION pi{};
 SIZE_T size=0;InitializeProcThreadAttributeList(nullptr,1,0,&size);
 vector<unsigned char> storage(size);si.lpAttributeList=(LPPROC_THREAD_ATTRIBUTE_LIST)storage.data();
 check(InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size),tr(L"无法初始化更新进程。"));
 bool started=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,inherited,sizeof(inherited),nullptr,nullptr)&&
  CreateProcessW(path.c_str(),command.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,nullptr,home.c_str(),&si.StartupInfo,&pi);
 DeleteProcThreadAttributeList(si.lpAttributeList);
 check(started,tr(L"系统未允许启动更新程序。"));Handle child(pi.hProcess),threadHandle(pi.hThread);
 HANDLE waiting[]={ready.h,child.h};
 check(WaitForMultipleObjects(2,waiting,FALSE,5000)==WAIT_OBJECT_0,tr(L"更新程序未能就绪。"));
}
constexpr UINT resultMessage=WM_APP+43;
constexpr UINT timer=42,retryTimer=43,progressTimer=44;
constexpr wchar_t skippedKey[]=L"SkippedUpdate";
bool skipped(const string& tag){
 wchar_t value[32]{};DWORD size=sizeof(value);
 return RegGetValueW(HKEY_CURRENT_USER,settings,skippedKey,RRF_RT_REG_SZ,nullptr,value,&size)==ERROR_SUCCESS&&decode(tag)==value;
}
bool skip(const string& tag){
 auto value=decode(tag);
 return RegSetKeyValueW(HKEY_CURRENT_USER,settings,skippedKey,REG_SZ,value.c_str(),DWORD((value.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
}
S updateDetails(const Release& rel){
 S info=tr(L"当前版本 ")+decode(version)+tr(L"     下载大小 ")+sizeText(rel.size);
 auto language=DWORD(i18n::current());
 if(language>=2&&language-2<rel.translations.size())info+=L"\n\n"+bulletList(rel.translations[language-2],true);
 else if(!rel.notes.empty())info+=L"\n\n"+bulletList(rel.notes);
 return info;
}
int askUpdate(HWND window,const Release& rel){
 S title=tr(L"发现新版本 panZip ")+decode(rel.tag),info=updateDetails(rel);
 return chooseAction(window,tr(L"panZip 更新"),title.c_str(),info.c_str(),{{IDYES,tr(L"下载更新")},{IDNO,tr(L"暂不更新")}},IDNO,
                     tr(L"下载完成后，关闭所有 panZip 窗口即可安装。\n选择“暂不更新”后，此版本不再提醒。"));
}
// 仅在成功替换桌面程序后记录，按路径和版本区分不同的便携副本。
constexpr wchar_t installedKey[]=L"InstalledUpdate";
S installId(const P& path){
 return decode(version)+L" "+hex(digest(utf8(lower(path.wstring()))));
}
void rememberInstall(const P& path)noexcept{
 try{
  auto id=installId(path);
  RegSetKeyValueW(HKEY_CURRENT_USER,settings,installedKey,REG_SZ,id.c_str(),DWORD((id.size()+1)*sizeof(wchar_t)));
 }catch(...){/* 提示记录失败不影响已完成的替换。 */}
}
bool takeInstallNotice(const P& path)noexcept{
 try{
  wchar_t id[128]{};DWORD n=sizeof(id);
  if(RegGetValueW(HKEY_CURRENT_USER,settings,installedKey,RRF_RT_REG_SZ,nullptr,id,&n)!=ERROR_SUCCESS||
     installId(path)!=id)return false;
  return RegDeleteKeyValueW(HKEY_CURRENT_USER,settings,installedKey)==ERROR_SUCCESS;
 }catch(...){return false;}
}
struct DownloadProgress{
 atomic<unsigned> received=0;
 unsigned last=0,seen=0;
 ULONGLONG tick=0,advanced=0;
 double speed=0;
 void reset(ULONGLONG now){
  received=last=seen=0;speed=0;tick=advanced=now;
 }
 S describe(unsigned total,ULONGLONG now,int& percent){
  auto value=received.load();
  if(value==retryingDownload||value<seen){
   last=seen=0;speed=0;tick=advanced=now;
   if(value==retryingDownload){percent=0;return tr(L"更新下载中断，正在重新连接…");}
  }
  auto bytes=min(total,value);
  percent=total?int(U(bytes)*100/total):0;
  if(total&&bytes==total)return tr(L"下载完成，正在校验更新…");
  if(!bytes)return tr(L"正在连接更新服务器…");
  if(bytes>seen){
   // 用首批数据作为起点，排除连接和跳转耗时。停顿恢复后同样重新采样。
   if(!seen||now-advanced>=3000){
    speed=0;tick=now;last=bytes;
   }else if(now-tick>=500){
    double rate=(bytes-last)*1000./(now-tick);
    speed=speed?speed*.65+rate*.35:rate;
    tick=now;last=bytes;
   }
   seen=bytes;advanced=now;
  }else if(now-advanced>=3000)speed=0;
  S text=tr(L"下载更新  ")+to_wstring(percent)+L"%    "+sizeText(bytes)+L" / "+sizeText(total);
  if(!speed)return text+(now-advanced>=3000?tr(L"    等待网络…"):tr(L"    正在估算…"));
  text+=L"    "+sizeText(max<U>(1,U(speed)))+L"/s";
  auto seconds=U(ceil((total-bytes)/speed));
  if(seconds>120)return text+tr(L"    约剩 ")+to_wstring((seconds+59)/60)+tr(L" 分钟");
  return text+tr(L"    约剩 ")+to_wstring(seconds)+tr(L" 秒");
 }
};
// 连续两个采样周期都慢且还要等很久，才花额外流量试另一个站点。
struct SlowTransfer{
 ULONGLONG tick;
 unsigned last=0,slow=0;
 bool sample(ULONGLONG now,unsigned bytes,unsigned total){
  if(bytes>=total-total/10||bytes<last)return false;
  auto elapsed=now-tick;
  if(elapsed<2000)return false;
  auto rate=U(bytes-last)*1000/elapsed;
  tick=now;last=bytes;
  slow=rate<128*1024&&total-bytes>rate*15?slow+1:0;
  return slow>=2;
 }
};
using Transport=function<string(DownloadSession&,S,size_t,stop_token,atomic<unsigned>*)>;
struct SourceRequests{
 // 每路请求只持有本轮的状态。慢请求退出前不能触碰下一轮的连接、窗口或进度条。
 struct Lane{
  Probe probe;
  unique_ptr<DownloadSession> session;
  atomic<unsigned> bytes=0;
  string data;
 };
 struct Round{
  mutex guard;
  condition_variable changed;
  Lane lanes[2];
  atomic_bool alternateUsed=false;
 };
 struct Task{atomic_bool done=false;jthread thread;};
 list<Task> pending;
 Transport get=[](DownloadSession& session,S url,size_t cap,stop_token stop,atomic<unsigned>* bytes){
  return session.download(std::move(url),cap,stop,bytes);
 };
 unique_ptr<DownloadSession> network;
 Release checkSources(Version installed,stop_token stop,string& channel){
  auto round=make_shared<Round>();
  auto& a=round->lanes[0].probe;
  auto& b=round->lanes[1].probe;
  startLane(round,0,{});
  startLane(round,1,{});
  stop_callback cancel(stop,[&]{lock_guard guard(round->guard);round->changed.notify_one();});
  unique_lock lock(round->guard);
  auto both=[&]{return stop.stop_requested()||(a.finished&&b.finished);};
  round->changed.wait(lock,[&]{return both()||!a.release.tag.empty()||!b.release.tag.empty();});
  // 有新版立即返回。首站没更新时只给另一站很短的同步余量。
  if(!both()&&parse(a.finished?a.release.tag:b.release.tag)<=installed)
   round->changed.wait_for(lock,chrono::milliseconds(500),both);
  check(!stop.stop_requested(),tr(L"更新已取消或超时。"));
  auto rel=chooseSource(a,b);
  network=std::move(round->lanes[rel.gitee].session);
  channel=rel.tag;
  return parse(rel.tag)>installed?rel:Release{};
 }
 Package downloadApproved(const Release& offer,stop_token stop,atomic<unsigned>& progress){
  auto round=make_shared<Round>();
  auto& first=round->lanes[0];
  auto& second=round->lanes[1];
  first.session=std::move(network);
  startLane(round,0,offer);
  SlowTransfer speed{GetTickCount64()};
  bool racing=false;
  unique_lock lock(round->guard);
  for(;;){
   check(!stop.stop_requested(),tr(L"更新已取消或超时。"));
   for(auto& lane:round->lanes){
    if(lane.probe.finished&&!lane.data.empty()){
     progress=offer.size;
     return {offer,std::move(lane.data)};
    }
   }
   if(first.probe.finished&&(!racing||second.probe.finished))throw first.probe.error;
   auto bytes=first.probe.finished?0:first.bytes.load();
   if(!racing&&speed.sample(GetTickCount64(),bytes,offer.size)&&!round->alternateUsed.exchange(true)){
    auto alternateOffer=offer;alternateOffer.gitee=!offer.gitee;
    startLane(round,1,alternateOffer);
    racing=true;
   }
   progress=racing&&!second.probe.finished?max(bytes,second.bytes.load()):bytes;
   round->changed.wait_for(lock,chrono::milliseconds(150));
  }
 }
 void startLane(shared_ptr<Round> round,int index,Release offer){
  auto& task=pending.emplace_back();
  task.thread=jthread([round,index,offer=std::move(offer),read=get,&task](stop_token stop){
   auto& lane=round->lanes[index];
   Probe result;
   try{
    if(!lane.session)lane.session=make_unique<DownloadSession>();
    auto getFile=[&](S url,size_t cap){
     return read(*lane.session,std::move(url),cap,stop,offer.tag.empty()?nullptr:&lane.bytes);
    };
    if(offer.tag.empty())result.release=index?giteeRelease(getFile,stop):latest(Version{},getFile);
    else{
     lane.session->alternateUsed=&round->alternateUsed;
     lane.data=fetch(offer,getFile).data;
    }
   }catch(...){result.error=failure();}
   {
    lock_guard lock(round->guard);
    result.finished=max<ULONGLONG>(1,GetTickCount64());
    lane.probe=std::move(result);
   }
   round->changed.notify_one();
   task.done=true;
  });
 }
 void stopRequests(){
  for(auto& task:pending)task.thread.request_stop();
  pending.remove_if([](const Task& task){return task.done.load();});
 }
};
struct Checker:SourceRequests{
 Package pkg;
 Release offer{};
 string dismissed,channel;
 Version local{};
 S error;
 bool manual=false,discard=false,ready=false,asking=false,approved=false;
 DownloadProgress progress;
 bool downloading()const{return approved&&!discard&&worker.joinable();}
 jthread worker;
 // 只在用户确认后才将已验签的版本交给下载线程，不再次读取可能已变化的 latest。
 void run(HWND window,Version installed){
  error.clear();
  worker=jthread([this,window,installed](stop_token stop){
   try{
    if(approved)pkg=downloadApproved(offer,stop,progress.received);
    else{local=installed;offer=checkSources(installed,stop,channel);}
   }catch(...){error=failure();}
   stopRequests();
   if(window)PostMessageW(window,resultMessage,0,0);
  });
 }
 void start(HWND window,bool user,Version installed=parse(version)){
  if(ready||asking)return;
  if(worker.joinable()){manual|=user;return;}
  if(!user&&!enabled())return;
  manual=user;discard=approved=false;pkg={};offer={};channel.clear();network.reset();
  run(window,installed);
 }
 void cancel(){
  discard=true;ready=false;
  if(worker.joinable())worker.request_stop();else pkg={};
 }
 S finish(HWND window,int (*ask)(HWND,const Release&)=askUpdate){
  if(!worker.joinable())return {};
  worker.join();
  // 线程退出后才交接句柄。仅同意本次更新才会交还下载线程，其他出口立即释放。
  auto session=std::move(network);
  if(discard||(!manual&&!enabled())){pkg={};return {};}
  if(!error.empty())return manual||approved?error:S{};
  if(approved){
   ready=!pkg.data.empty();
   return ready?tr(L"已验证 panZip ")+decode(pkg.release.tag)+tr(L"，关闭所有 panZip 窗口后自动更新"):S{};
  }
  if(offer.tag.empty()){
   if(!manual)return {};
   auto installed=to_wstring(local[0])+L"."+to_wstring(local[1])+L"."+to_wstring(local[2]);
   return tr(L"已安装 ")+installed+tr(L"    自动更新通道 ")+decode(channel)+tr(L"    此通道暂无更新");
  }
  Handle lock(CreateMutexW(nullptr,FALSE,L"Local\\panZip.UpdatePrompt.2A103E05"));
  if(!lock.h||GetLastError()==ERROR_ALREADY_EXISTS)return manual?tr(L"请在另一个窗口确认更新"):S{};
  if(!manual&&(dismissed==offer.tag||skipped(offer.tag)))return {};
  asking=true;
  int answer;
  try{answer=ask(window,offer);}catch(...){asking=false;throw;}
  asking=false;
  if(answer!=IDYES)dismissed=offer.tag;
  if(answer==IDNO)return skip(offer.tag)?tr(L"已跳过此版本，可随时手动检查更新"):tr(L"未更新，无法保存跳过设置");
  if(answer!=IDYES||discard||(!manual&&!enabled()))return tr(L"已取消更新");
  approved=true;dismissed.clear();progress.reset(GetTickCount64());
  network=std::move(session);
  run(window,{});
  return tr(L"正在下载 panZip ")+decode(offer.tag)+L"…";
 }
 void close(){
  if(worker.joinable()){worker.request_stop();worker.join();}
  pending.clear();network.reset();
  if(approved&&ready&&!discard&&(manual||enabled()))install(pkg);
 }
};
inline Checker checker;
} // namespace updates
