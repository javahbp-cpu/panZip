#pragma once
struct Entry;
namespace decodeIO {
// IPC 只传卷号、条目序号和有限的打开选项。父进程不从共享内存读取路径来打开文件。
enum class Op:DWORD { Input,Info,Output,Space,List,Tar,Member,Exit,Catalog,SourceSeek,LocalOutput,Disk,Sample,SmallFiles };
inline bool smallFiles=false;
constexpr DWORD batchFiles=128;
struct Call {
 HANDLE request=nullptr,reply=nullptr;
 BYTE rows[64u<<10]{};
 atomic<Op> op{Op::Info};
 atomic<DWORD> index=0,access=0,flags=0;
 struct Result{
  HANDLE file=INVALID_HANDLE_VALUE;
  DWORD error=ERROR_SUCCESS;
  U size=0;
  fs::file_time_type modified{};
  DISK_PERFORMANCE disk{};
  DWORD sector=0;
  bool monitored=false,fast=false;
 } result;
};
inline Call* channel=nullptr;
inline const Entry* entries=nullptr;
inline vector<P> inputs;
constexpr auto badRequest=L"无法访问当前解码任务的文件。";
inline Call::Result ask(Op op,DWORD index=0,DWORD access=0,DWORD flags=0,const vector<BYTE>* data=nullptr){
 static mutex pending;
 lock_guard lock(pending);
 auto& c=*channel;
 if(data){
  check(op==Op::SmallFiles&&data->size()==flags&&flags<=sizeof(c.rows),badRequest);
  if(flags)memcpy(c.rows,data->data(),flags);
 }
 c.index=index;c.access=access;c.flags=flags;c.op=op;
 check(SetEvent(c.request)&&WaitForSingleObject(c.reply,INFINITE)==WAIT_OBJECT_0,badRequest);
 auto result=c.result;
 if(result.error&&op!=Op::Output)throw S(badRequest)+L" ("+to_wstring(result.error)+L")";
 return result;
}
inline DWORD volume(const P& path){
 auto pos=find(inputs.begin(),inputs.end(),path);
 check(pos!=inputs.end(),badRequest);
 return DWORD(pos-inputs.begin());
}
inline pair<U,fs::file_time_type> info(const P& path){
 if(!channel)return {fs::file_size(path),fs::last_write_time(path)};
 auto meta=ask(Op::Info,volume(path));
 return {meta.size,meta.modified};
}
inline HANDLE input(const P& path,DWORD flags=FILE_ATTRIBUTE_NORMAL){
 if(channel)return ask(Op::Input,volume(path),0,flags).file;
 return CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,flags,nullptr);
}
inline U available(const P& dir){return channel?ask(Op::Space).size:fs::space(dir).available;}
inline void directories(const P& dir){if(!channel)fs::create_directories(dir);}
inline DWORD indexOf(const Entry* entry);
// 小文件与目录扫描分属不同任务。复用 64 KiB 通道，只传连续条目的内容，路径由父进程计算。
struct SmallBatch{
 vector<BYTE> data;
 DWORD first=0,count=0;
 void flush(){
  if(!count)return;
  ask(Op::SmallFiles,first,count,DWORD(data.size()),&data);
  data.clear();count=0;
 }
 void add(DWORD index,const BYTE* bytes,size_t n){
  check(n<=sizeof(Call::rows),badRequest);
  if(count&&(index!=first+count||count==batchFiles||n>sizeof(Call::rows)-data.size()))flush();
  if(!count)first=index;
  if(n)data.insert(data.end(),bytes,bytes+n);
  ++count;
 }
};
inline HANDLE output(const Entry* entry,const P& path,DWORD access,DWORD flags,bool resume=false){
 if(!channel)return CreateFileW(path.c_str(),access,0,nullptr,resume?OPEN_EXISTING:CREATE_NEW,flags,nullptr);
 auto result=ask(Op::Output,entry?indexOf(entry):0,access,flags);
 SetLastError(result.error);return result.file;
}

// 每次由父进程重新打开一个独立的只读句柄，并行读取不会互相移动文件指针。
class Buffer:public streambuf {
 Handle file;
 vector<char> bytes;
protected:
 streamsize xsgetn(char* dest,streamsize size)override{
  streamsize read=0;
  if(gptr()&&gptr()<egptr()){
   auto n=min<streamsize>(egptr()-gptr(),size);
   memcpy(dest,gptr(),n);gbump(int(n));read=n;
  }
  while(read<size){
   DWORD n=DWORD(min<streamsize>(size-read,1<<28)),got=0;
   check(ReadFile(file,dest+read,n,&got,nullptr),badRequest);
   read+=got;if(got<n)break;
  }
  return read;
 }
 int_type underflow()override{
  if(gptr()&&gptr()<egptr())return traits_type::to_int_type(*gptr());
  if(bytes.empty())bytes.resize(64<<10);
  DWORD n=0;check(ReadFile(file,bytes.data(),DWORD(bytes.size()),&n,nullptr),badRequest);
  setg(bytes.data(),bytes.data(),bytes.data()+n);
  return n?traits_type::to_int_type(*gptr()):traits_type::eof();
 }
 pos_type seekoff(off_type offset,ios::seekdir dir,ios::openmode)override{
  LARGE_INTEGER at{},pos{};at.QuadPart=offset;
  if(dir==ios::cur&&gptr())at.QuadPart-=egptr()-gptr();
  if(!SetFilePointerEx(file,at,&pos,dir==ios::beg?FILE_BEGIN:dir==ios::end?FILE_END:FILE_CURRENT))
   return pos_type(-1);
  setg(nullptr,nullptr,nullptr);return pos_type(pos.QuadPart);
 }
 pos_type seekpos(pos_type pos,ios::openmode mode)override{return seekoff(off_type(pos),ios::beg,mode);}
public:
 void open(const P& path){
  file.close();setg(nullptr,nullptr,nullptr);file.h=input(path);
  check(file.h!=INVALID_HANDLE_VALUE,badRequest);
 }
};
class Stream:public istream {
 filebuf local;
 Buffer remote;
public:
 Stream():istream(nullptr){}
 explicit Stream(const P& path):Stream(){open(path);}
 void open(const P& path){
  if(channel){remote.open(path);rdbuf(&remote);}
  else{
   if(local.is_open())local.close();
   rdbuf(local.open(path,ios::in|ios::binary));
  }
 }
};
} // namespace decodeIO

// 只接收本次批准的兼容解码流。子进程没有创建进程、传递命令行或选择输入路径的接口。
namespace decodeIO {
inline Reply receive(Op op,DWORD index=0,const function<void(const unsigned char*,DWORD)>& sink={}){
 Handle pipe(ask(op,index).file);
 vector<unsigned char> data(256u<<10);
 Reply reply{};
 for(;;){
  checkpoint();DWORD got=0;
  if(!ReadFile(pipe,data.data(),DWORD(data.size()),&got,nullptr)){
   check(GetLastError()==ERROR_BROKEN_PIPE,badRequest);break;
  }
  if(!got)break;
  if(sink)sink(data.data(),got);
  else{
   check(got<=(96u<<20)-reply.data.size(),L"目录超过容量限制。");
   reply.data.append(reinterpret_cast<const char*>(data.data()),got);
  }
 }
 pipe.close();
 for(;;){
  checkpoint();
  auto code=ask(Op::Exit).size;
  if(code<=MAXDWORD){reply.code=DWORD(code);return reply;}
  Sleep(5);
 }
}
} // namespace decodeIO
