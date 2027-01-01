#pragma once
#include <shlwapi.h>

namespace thumbnailPixels {
constexpr unsigned side=128, stride=side*4, bytes=side*stride, slot=bytes+4;
constexpr size_t batch=48;
constexpr U maxFile=16u<<20;
inline bool picture(wstring_view name){
 auto i=name.rfind(L'.');
 if(i==wstring_view::npos||name.size()-i>5)return false;
 auto ext=name.substr(i);
 for(auto kind:{L".jpg",L".jpeg",L".png",L".bmp",L".gif",L".tif",L".tiff"})
  if(CompareStringOrdinal(ext.data(),int(ext.size()),kind,-1,TRUE)==CSTR_EQUAL)return true;
 return false;
}
inline bool allowed(const Entry& e){
 return !e.dir&&!e.enc&&!e.link&&e.size&&e.size<=maxFile&&picture(e.name);
}
inline bool supported(const Archive& a){
 if(a.key||a.locked||a.fromEngine)return false;
 if(a.fast)return true;
 // 固实包可能必须从头读到最后一张图，大包留给用户按需预览。
 return a.bytes<=(1ull<<30)&&(a.seven||a.rar||(a.tar&&(tarStream::codec(a.file)==L"tar"||tarStream::codec(a.file)==L"gzip")));
}
// 图片编解码留在受限的工作进程。跨进程只传定长像素，主窗口不解析原图或图片元数据。
inline void render(const string& data,BYTE* out){
 struct Stream{
  IStream* p;
  ~Stream(){if(p)p->Release();}
 } stream{SHCreateMemStream(reinterpret_cast<const BYTE*>(data.data()),UINT(data.size()))};
 if(!stream.p)return;
 Gdiplus::Image image(stream.p,FALSE);
 auto width=image.GetWidth(),height=image.GetHeight();
 if(image.GetLastStatus()!=Gdiplus::Ok||!width||!height||U(width)*height>32000000)return;
 auto ratio=double(side)/max(width,height);
 int w=max(1,int(width*ratio)),h=max(1,int(height*ratio));
 // TAR 目录名称长度可能导致载荷未对齐，GDI+ 的像素缓冲单独分配。
 vector<BYTE> pixels(bytes);
 Gdiplus::Bitmap target(side,side,stride,PixelFormat32bppPARGB,pixels.data());
 if(target.GetLastStatus()!=Gdiplus::Ok)return;
 {
  Gdiplus::Graphics graphics(&target);
  if(graphics.GetLastStatus()!=Gdiplus::Ok||
     graphics.DrawImage(&image,(int(side)-w)/2,(int(side)-h)/2,w,h)!=Gdiplus::Ok)return;
 }
 memcpy(out+4,pixels.data(),bytes);
 out[0]=1;
}
inline void decode(const Archive& a,const vector<const Entry*>& list,BYTE* out){
 check(supported(a)&&!list.empty()&&list.size()<=batch&&all_of(list.begin(),list.end(),[](auto e){return allowed(*e);}),decodeIO::badRequest);
 Gdiplus::GdiplusStartupInput options;
 options.SuppressExternalCodecs=TRUE;
 struct Startup{ULONG_PTR token=0;~Startup(){if(token)Gdiplus::GdiplusShutdown(token);}} runtime;
 check(Gdiplus::GdiplusStartup(&runtime.token,&options,nullptr)==Gdiplus::Ok,L"无法初始化图片缩略图。");
 decodeJob::visitContent(a,list,maxFile,[&](size_t i,const string& data){
  checkpoint();
  render(data,out+i*slot);
 });
}
}
