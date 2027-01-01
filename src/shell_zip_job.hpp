#pragma once
#include "shell_zip_request.hpp"
inline void runZipDrop(const vector<P>& files){
 ZipDropRequest job(files);
 auto question=job.paths.size()==1?tr(L"添加「")+nameSafety::visible(job.paths.front())+tr(L"」？"):
   tr(L"添加这 ")+to_wstring(job.paths.size())+tr(L" 个项目？");
 auto details=tr(L"添加到 ")+nameSafety::visible(job.file.native())+tr(L"\n\n原文件会保留，原压缩包会备份为 .bak。");
 if(chooseAction(win,tr(L"添加到 ZIP"),question.c_str(),details.c_str(),{{IDYES,tr(L"添加")},{IDCANCEL,tr(L"取消")}})!=IDYES)return;
 begin(tr(L"添加并校验"),[job=std::move(job)](Result& r){r.path=job.add();});
}
