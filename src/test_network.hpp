#pragma once
// 只模拟盘符和目录属性，不连接共享、不创建映射盘。
inline void testNetworkPaths(){
 unsigned devices=0,probes=0;
 auto drive=[&](wchar_t letter){++devices;return letter==L'C';};
 auto timeout=[&](LPCWSTR)->DWORD{++probes;SetLastError(ERROR_SEM_TIMEOUT);return INVALID_FILE_ATTRIBUTES;};
 for(auto path:{LR"(\\nas\share\demo.zip)",LR"(\\?\UNC\nas\share)",L"//host/share",L"relative"})
  check(!uiPath::local(path,drive,timeout),L"do not resolve network or relative paths");
 check(!devices&&!probes,L"no UNC queries");
 for(auto path:{LR"(Z:\offline)",LR"(\\?\Z:\offline)",L"Z:/share"})
  check(!uiPath::local(path,drive,timeout),L"mapped drive disconnected");
 check(devices==3&&!probes,L"no probe on disconnected drive");
 check(!uiPath::local(LR"(C:\lost\folder)",drive,timeout)&&probes==1,L"stop on first timeout");
 auto link=[&](LPCWSTR path)->DWORD{
  ++probes;
  check(wstring_view(path)==LR"(C:\share)",L"followed network junction");
  return FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT;
 };
 check(!uiPath::local(LR"(C:\share\photo)",drive,link)&&probes==2,L"stop at junction");
 auto dir=[](LPCWSTR)->DWORD{return FILE_ATTRIBUTE_DIRECTORY;};
 check(uiPath::local(LR"(C:\)",drive,dir)&&uiPath::local(L"C:/目录/",drive,dir)&&
       uiPath::local(LR"(\\?\C:\工作\目录)",drive,dir),L"local folders retained");
 auto here=fs::current_path();
 check(uiPath::initialFolder(here)==here,L"keep local default folder");
 Archive sample;sample.file=LR"(\\offline\share\demo.zip)";sample.files.resize(1);
 sample.files[0].size=bulkZipBytes;sample.files[0].name=L"large";
 P suggested=here;
 check(!extractionUI::summary(sample,{},&suggested).empty()&&suggested.empty(),L"no disk hint for network source");
 auto fallback=uiPath::initialFolder(sample.file.parent_path());
 check(!fallback.empty()&&uiPath::local(fallback),L"local picker fallback");
 cout<<"Offline UNC, mapped drives, timeout, junctions and local picker fallback PASS"<<endl;
}
