#pragma once
void testThumbnails(HWND w,const P& parent){
 namespace t=thumbnails;
 namespace p=thumbnailPixels;
 Stage stage(parent);
 auto source=stage.path/L"photos";fs::create_directory(source);
 auto saved=executable;
 wchar_t app[32768]{};
 check(GetModuleFileNameW(nullptr,app,32768)>0,L"decoder test path");
 executable=app;
 decodeJob::enabled=true;
 // 大目录让非 TAR 任务的缓冲区越过一个整页，捎带验证预览/搜索与图片批量路径共用的偏移。
 vector<P> photos;
 for(int i=0;i<8;i++){
  auto file=source/(to_wstring(i)+L".BMP");
  photos.push_back(file);
  BITMAPFILEHEADER hdr{0x4d42,70,0,0,54};
  BITMAPINFOHEADER meta{40,2,2,1,32,BI_RGB,16};
  DWORD pixels[]={0x00cc5544,0x00cc5544,0x00cc5544,0x00cc5544};
  ofstream out(file,ios::binary);
  out.write((char*)&hdr,sizeof(hdr)).write((char*)&meta,sizeof(meta)).write((char*)pixels,16);
 }
 auto bad=source/L"invalid.jpg";ofstream(bad)<<"broken";photos.push_back(bad);
 auto children=source/L"docs";fs::create_directory(children);
 for(int i=0;i<300;i++)ofstream(children/(to_wstring(i)+L".txt"))<<"extra";
 photos.push_back(children);
 vector<shared_ptr<Archive>> archives;
 for(S suffix:{L".zip",L".7z",L".tar.gz"}){
  auto a=make_shared<Archive>(inspect(pack(photos,stage.path/(L"photos"+suffix))));
  check(p::supported(*a),L"thumbnail format "+suffix);
  auto text=find_if(a->files.begin(),a->files.end(),[](auto& e){return e.name.ends_with(L".txt");});
  check(text!=a->files.end(),L"text sample");
  Preview previewed;preview(*a,*text,previewed);
  check(previewed.text==L"extra",L"large directory preview "+suffix);
  archiveSearch::Stats stats;
  auto hits=archiveSearch::matching(*a,L"extra",stats);
  check(count(hits.begin(),hits.end(),true)==300,L"large directory content search "+suffix);
  vector<const Entry*> list;
  for(auto& file:a->files)if(p::allowed(file))list.push_back(&file);
  check(list.size()==9,L"photo sample count");
  reverse(list.begin(),list.end());
  decodeJob::Transfer tx{decodeJob::Mode::Thumbnails};
  vector<BYTE> bytes;tx.pictures=&bytes;
  decodeJob::run(*a,list,{},true,nullptr,nullptr,tx);
  check(bytes.size()==list.size()*p::slot,L"thumbnail buffer");
  for(size_t i=0;i<list.size();i++){
   auto result=bytes.data()+i*p::slot;
   if(list[i]->name==bad.filename())check(!result[0],L"invalid picture skipped");
   else check(result[0]==1&&result[4+(p::side/2)*p::stride+2*p::side+2]>160,L"sandbox pixels "+suffix);
  }
  archives.push_back(a);
 }
 auto a=archives.front();
 Entry hidden=a->files.front();hidden.name=L"secret.bmp";hidden.enc=true;
 check(!p::allowed(hidden),L"encrypted photo");
 hidden.enc=false;hidden.size=p::maxFile+1;
 check(!p::allowed(hidden),L"oversize photo");
 {
  TestRegistry registry;
  t::remember(true);check(t::choice()==1,L"thumbnail choice");
  if(!listBox)archiveControls();
  auto docs=make_shared<Archive>(inspect(pack({children/L"0.txt"},stage.path/L"docs.zip")));
  displayArchive(docs);controls();
  check(!t::available()&&(!t::button||!(GetWindowLongW(t::button,GWL_STYLE)&WS_VISIBLE)),L"no gallery button on documents");
  displayArchive(a,0,L".BMP");controls();
  if(decodeSandbox::legacy())command(THUMBNAILS);
  check(t::grid&&ListView_GetView(listBox)==LV_VIEW_ICON&&visible.size()==8,L"thumbnail gallery");
  ListView_SetItemState(listBox,0,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
  auto id=visible.at(0);
  t::icon(0,a->files[id]);t::start();
  check(t::loader.joinable(),L"load visible only");
  auto wait=[&]{
   auto end=GetTickCount64()+12000;
   while(t::loader.joinable()){
    MSG msg;
    if(PeekMessageW(&msg,w,t::Ready,t::Ready,PM_REMOVE))DispatchMessageW(&msg);
    else Sleep(1);
    check(GetTickCount64()<end,L"thumbnail timeout");
   }
  };
  wait();
  check(t::cache.contains(0)&&t::cache[0]>=2,L"thumbnail applied");
  RECT first{},second{};
  check(ListView_GetItemRect(listBox,0,&first,LVIR_ICON)&&ListView_GetItemRect(listBox,1,&second,LVIR_ICON)&&
        first.right<=second.left&&first.top==second.top&&first.right-first.left>=t::side,L"thumbnail grid placement");
  auto dc=GetDC(w),memory=CreateCompatibleDC(dc);
  auto bitmap=CreateCompatibleBitmap(dc,t::side,t::side);
  auto old=SelectObject(memory,bitmap);
  bool drawn=ImageList_Draw(ListView_GetImageList(listBox,LVSIL_NORMAL),t::cache.at(0),memory,0,0,ILD_NORMAL);
  auto color=GetPixel(memory,t::side/2,t::side/2);
  SelectObject(memory,old);DeleteObject(bitmap);DeleteDC(memory);ReleaseDC(w,dc);
  check(drawn&&GetRValue(color)>160&&GetBValue(color)<100,L"thumbnail pixels in native list "+to_wstring(drawn)+L" "+to_wstring(color));
  t::icon(1,a->files[visible[1]]);t::start();
  SetWindowTextW(query,L"0.BMP");wait();
  check(t::cache.empty()&&visible.size()==1,L"ignore stale thumbnail");
  SetWindowTextW(query,L".BMP");
  ListView_SetItemState(listBox,0,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
  auto original=t::side;
  t::zoom(-60);check(t::side==original,L"half wheel");
  t::zoom(-60);check(t::side<original&&selection()==vector<int>{id},L"smaller thumbnails");
  t::zoom(240);check(t::side>=original,L"larger thumbnails");
  t::zoom(0);check(t::side==original,L"reset thumbnails");
  int initial=dpi;
  for(int value:{192,initial}){
   RECT r{0,0,MulDiv(900,value,96),MulDiv(600,value,96)};
   SendMessageW(w,WM_DPICHANGED,MAKELONG(value,value),(LPARAM)&r);
   int x=0,y=0;
   check(ImageList_GetIconSize(ListView_GetImageList(listBox,LVSIL_NORMAL),&x,&y)&&x==t::side&&x==y,L"thumbnail DPI");
  }
  t::icon(0,a->files[visible.front()]);t::start();
  check(t::loader.joinable(),L"new thumbnail batch");
  begin(L"前台任务",[](Result&){});
  auto end=GetTickCount64()+12000;
  while(busy){
   MSG msg;
   if(PeekMessageW(&msg,w,FINISHED,FINISHED,PM_REMOVE))DispatchMessageW(&msg);
   else Sleep(1);
   check(GetTickCount64()<end,L"thumbnail foreground timeout");
  }
  check(!t::loader.joinable()&&t::cache.empty(),L"abort for foreground task");
  command(THUMBNAILS);
  check(!t::grid&&selection()==vector<int>{id}&&ListView_GetView(listBox)==LV_VIEW_DETAILS,L"list selection preserved");
  if(!decodeSandbox::legacy())check(t::choice()==2,L"list choice");
  command(CLEAR);check(t::cache.empty()&&!t::loader.joinable()&&!current,L"thumbnail cleanup");
 }
 decodeJob::enabled=false;executable=saved;
 cout<<"Sandbox thumbnail batches, corrupt photo, cache, scaling and selection PASS"<<endl;
}
