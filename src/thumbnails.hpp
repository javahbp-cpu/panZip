#pragma once
// 主窗口仍使用同一个虚拟列表；切换视图不重建文件目录、选择和拖拽目标。
namespace thumbnails {
constexpr UINT Ready=WM_APP+94,Consider=WM_APP+95,Timer=96;
constexpr auto preference=L"PictureFolders";
HWND button=nullptr;
bool grid=false,asked=false,disabled=false,hasPictures=false;
weak_ptr<Archive> owner;
S lastFolder;
int side=0,failures=0,zoomIndex=2,wheel=0;
constexpr int sizes[]={52,72,92,120,156,208};
WPARAM serial=0;
struct Batch{
 vector<int> rows;
 vector<BYTE> pixels;
};
shared_ptr<Batch> pending;
jthread loader;
// key 是当前虚拟列表中的行号。筛选、排序或换目录时使所有旧行号失效。
map<int,int> cache;
set<int> queue;
bool available(){
 return current&&decodeJob::enabled&&hasPictures&&thumbnailPixels::supported(*current);
}
bool manyPictures(){
 size_t count=0,photos=0;
 for(size_t i=0;i<min<size_t>(visible.size(),256);++i){
  auto& file=current->files[visible[i]];
  if(file.dir)continue;
  ++count;
  if(thumbnailPixels::allowed(file))++photos;
 }
 return photos>=6&&photos*2>=count;
}
DWORD choice(){
 DWORD value=0,len=sizeof(value);
 return RegGetValueW(HKEY_CURRENT_USER,menu::settings,preference,RRF_RT_REG_DWORD,nullptr,&value,&len)==ERROR_SUCCESS&&value<=2?value:0;
}
void remember(bool enabled){
 DWORD value=enabled?1:2;
 RegSetKeyValueW(HKEY_CURRENT_USER,menu::settings,preference,REG_DWORD,&value,sizeof(value));
}
void halt(){
 KillTimer(win,Timer);queue.clear();
 if(loader.joinable())loader.request_stop();
}
// 前台解压、预览和修改优先。工作线程等后台任务释放输入句柄，界面不用等它退出。
jthread suspend(){
 halt();++serial;pending.reset();
 return std::move(loader);
}
void clear(){
 halt();cache.clear();disabled=false;failures=0;
}
void switchView(bool on,bool force=false){
 if(!listBox||(grid==on&&!force))return;
 clear();
 int focus=ListView_GetNextItem(listBox,-1,LVNI_FOCUSED);
 HIMAGELIST images=nullptr;
 if(on){
  side=min(px(sizes[zoomIndex]),224);
  images=ImageList_Create(side,side,ILC_COLOR32,8,8);
  if(!images)on=false;
  else for(int id:{SIID_DOCNOASSOC,SIID_FOLDER}){
   SHSTOCKICONINFO item{sizeof(item)};
   SHGetStockIconInfo(SHSTOCKICONID(id),SHGSI_ICON|SHGSI_LARGEICON,&item);
   ImageList_AddIcon(images,item.hIcon?item.hIcon:LoadIconW(nullptr,IDI_APPLICATION));
   if(item.hIcon)DestroyIcon(item.hIcon);
  }
 }
 grid=on;
 auto old=ListView_SetImageList(listBox,images,LVSIL_NORMAL);
 if(old)ImageList_Destroy(old);
 ListView_SetView(listBox,on?LV_VIEW_ICON:LV_VIEW_DETAILS);
 if(on)ListView_SetIconSpacing(listBox,max(px(94),side+px(46)),side+px(52));
 if(focus>=0)ListView_EnsureVisible(listBox,focus,FALSE);
 if(button)SetWindowTextW(button,on?tr(L"列表"):tr(L"缩略图"));
 InvalidateRect(listBox,nullptr,TRUE);
}
void zoom(int delta){
 if(!grid||busy)return;
 wheel+=delta;
 int direction=wheel/WHEEL_DELTA;wheel%=WHEEL_DELTA;
 int last=2;
 while(last+1<int(size(sizes))&&px(sizes[last])<224)++last;
 int next=delta?clamp(min(zoomIndex,last)+direction,0,last):2;
 if(!delta)wheel=0;
 if(next!=zoomIndex){zoomIndex=next;switchView(true,true);}
}
void arrange(int width,int height,bool showBar){
 bool show=!showBar&&available();
 if(show&&!button)button=child(L"BUTTON",grid?tr(L"列表"):tr(L"缩略图"),BS_OWNERDRAW|WS_TABSTOP,THUMBNAILS);
 if(button){
  if(show)MoveWindow(button,width-px(80),height-px(30),px(72),px(27),TRUE);
  ShowWindow(button,show?SW_SHOW:SW_HIDE);
 }
}
void changed(){
 clear();
 if(grid){
  auto images=ListView_GetImageList(listBox,LVSIL_NORMAL);
  if(images)ImageList_SetImageCount(images,2);
 }
 if(owner.lock()!=current||!current||lastFolder!=folderPrefix){
  // 只在换包时判断一次，纯文档包不显示无用的切换按钮。
  if(!current||owner.lock()!=current)
   hasPictures=current&&decodeJob::enabled&&thumbnailPixels::supported(*current)&&
    any_of(current->files.begin(),current->files.end(),thumbnailPixels::allowed);
  owner=current;lastFolder=folderPrefix;
  bool autoView=available()&&!decodeSandbox::legacy()&&manyPictures();
  auto setting=autoView?choice():0;
  switchView(autoView&&setting==1);
  if(autoView&&!setting&&!asked)PostMessageW(win,Consider,0,0);
 }
}
void consider(){
 if(asked||busy||!available()||!IsWindowVisible(win)||!IsWindowEnabled(win)||IsIconic(win)||
    choice()||!manyPictures()||decodeSandbox::legacy())return;
 asked=true;
 auto before=current;
 int result=chooseAction(win,L"panZip",tr(L"图片较多时，自动显示缩略图？"),
     tr(L"只为当前可见的图片生成缩略图。以后可点窗口右下角切换。"),
     {{IDYES,tr(L"自动显示")},{IDNO,tr(L"保持列表")}},IDNO);
 if(!busy&&before==current&&(result==IDYES||result==IDNO)){
  remember(result==IDYES);switchView(result==IDYES);
 }
}
void toggle(){
 if(busy||!available())return;
 if(!grid)decodeSandbox::notice();
 switchView(!grid);SetFocus(listBox);
 if(!decodeSandbox::legacy()&&manyPictures()){asked=true;remember(grid);}
}
int icon(int row,const Entry& file){
 if(file.dir)return 1;
 if(auto it=cache.find(row);it!=cache.end())return it->second;
 if(!disabled&&!busy&&thumbnailPixels::allowed(file)&&queue.size()<1024){
  bool empty=queue.empty();queue.insert(row);
  if(empty&&!loader.joinable())SetTimer(win,Timer,110,nullptr);
 }
 return 0;
}
bool onScreen(int row){
 RECT item{},client{},part{};
 return row>=0&&row<int(visible.size())&&GetClientRect(listBox,&client)&&
        ListView_GetItemRect(listBox,row,&item,LVIR_BOUNDS)&&IntersectRect(&part,&client,&item);
}
void start(){
 KillTimer(win,Timer);
 if(!grid||busy||disabled||loader.joinable()||!available())return;
 auto batch=make_shared<Batch>();
 vector<const Entry*> list;
 while(!queue.empty()&&list.size()<thumbnailPixels::batch){
  auto row=*queue.begin();
  bool needed=!cache.contains(row)&&onScreen(row);
  queue.erase(row);
  if(!needed)continue;
  auto& file=current->files[visible[row]];
  if(!thumbnailPixels::allowed(file))continue;
  batch->rows.push_back(row);list.push_back(&file);
 }
 if(list.empty())return;
 pending=batch;
 loader=jthread([archive=current,list=std::move(list),batch,w=win,id=++serial](stop_token stop){
  SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
  try{
   decodeJob::Transfer t{decodeJob::Mode::Thumbnails};
   t.stop=stop;t.pictures=&batch->pixels;
   decodeJob::run(*archive,list,{},true,nullptr,nullptr,t);
  }catch(...){batch->pixels.clear();}
  PostMessageW(w,Ready,id,0);
 });
}
// 单个缓存按 DPI 决定容量。不为长列表中的每个文件分配位图。
int place(const BYTE* rgba){
 if(!rgba[0])return 0;
 int index=-1;
 auto images=ListView_GetImageList(listBox,LVSIL_NORMAL);
 if(!images)return 0;
 int limit=min(512,(24<<20)/(side*side*4));
 if(ImageList_GetImageCount(images)>=limit){
  auto evict=find_if(cache.begin(),cache.end(),[](auto& p){return p.second>1&&!onScreen(p.first);});
  if(evict==cache.end())return 0;
  index=evict->second;cache.erase(evict);
 }
 BITMAPINFO info{};auto& h=info.bmiHeader;
 h.biSize=sizeof(h);h.biPlanes=1;h.biBitCount=32;
 h.biWidth=side;h.biHeight=-side;
 void* data=nullptr;
 HBITMAP bitmap=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&data,nullptr,0);
 if(!bitmap)return 0;
 // ImageList_Add 将横向位图按槽宽拆分。缩放完成后再提交完整一格，避免截掉图像。
 auto dst=static_cast<DWORD*>(data);
 for(int y=0;y<side;++y){
  auto src=rgba+4+(y*thumbnailPixels::side/side)*thumbnailPixels::stride;
  for(int x=0;x<side;++x)memcpy(dst++,src+(x*thumbnailPixels::side/side)*4,4);
 }
 if(index<0)index=ImageList_Add(images,bitmap,nullptr);
 else if(!ImageList_Replace(images,index,bitmap,nullptr))index=0;
 DeleteObject(bitmap);return max(0,index);
}
void finish(WPARAM id){
 if(id!=serial||!loader.joinable())return;
 bool stale=loader.get_stop_token().stop_requested();
 loader.join();auto batch=std::move(pending);
 if(!grid||busy)return;
 if(!stale){
  bool ok=batch->pixels.size()==batch->rows.size()*thumbnailPixels::slot;
  // 沙箱启动失败、超时或解码异常时停止连续重试；单张坏图只显示文件图标。
  if(!ok&&++failures>=2)disabled=true;
  for(size_t i=0;i<batch->rows.size();++i){
   int row=batch->rows[i];
   queue.erase(row);
   cache[row]=ok?place(batch->pixels.data()+i*thumbnailPixels::slot):0;
   ListView_RedrawItems(listBox,row,row);
  }
  // 坏图没有分配位图，只保留当前可见范围的失败记录。
  if(cache.size()>1024)erase_if(cache,[](auto& entry){return !entry.second&&!onScreen(entry.first);});
 }
 if(!disabled&&!queue.empty())SetTimer(win,Timer,50,nullptr);
}
}
