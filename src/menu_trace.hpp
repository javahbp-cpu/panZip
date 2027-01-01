#pragma once
#include <windows.h>
#include <cwchar>

namespace menuTrace {
// 仅诊断窗口为对应 Explorer 进程创建通道，不记录选中文件、命令行或窗口标题。
enum Signal:LONG{
 Created=1,Title=2,Enabled=4,Hidden=8,Enumerated=16,Available=32,
 Invoked=64,Started=128,Failed=256,StateFailed=512,Returned=1024,Extract=2048,Properties=4096
};
struct Data{LONG flags,error;};
inline void channel(wchar_t (&name)[80],DWORD pid){
 swprintf(name,80,L"Local\\panZip.MenuTrace.3.10.0.%lu",pid);
}
inline void mark(LONG flags,HRESULT error=S_OK) noexcept{
 wchar_t name[80];channel(name,GetCurrentProcessId());
 auto h=OpenFileMappingW(FILE_MAP_WRITE,FALSE,name);
 if(!h)return;
 auto data=static_cast<Data*>(MapViewOfFile(h,FILE_MAP_WRITE,0,0,sizeof(Data)));
 if(data){
  if(FAILED(error))InterlockedExchange(&data->error,error);
  InterlockedOr(&data->flags,flags);
  UnmapViewOfFile(data);
 }
 CloseHandle(h);
}
struct Reader{
 HANDLE handle=nullptr;
 Data* data=nullptr;
 Reader()=default;
 Reader(const Reader&)=delete;
 bool start(DWORD pid){
  wchar_t name[80];channel(name,pid);
  handle=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Data),name);
  if(!handle)return false;
  if(GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(handle);handle=nullptr;return false;}
  data=static_cast<Data*>(MapViewOfFile(handle,FILE_MAP_WRITE,0,0,sizeof(Data)));
  return data!=nullptr;
 }
 Data read()const{
  return data?Data{InterlockedCompareExchange(&data->flags,0,0),InterlockedCompareExchange(&data->error,0,0)}:Data{};
 }
 ~Reader(){if(data)UnmapViewOfFile(data);if(handle)CloseHandle(handle);}
};
}
