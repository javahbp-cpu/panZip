#pragma once
namespace menuEditor {
enum {Title=1510,Operation,Location,Target,Browse,FormatLabel,Format,LevelLabel,Level,
      VolumeLabel,Volume,Unit,Date,Verify,EncodingLabel,Encoding,Explanation};
struct PresetDialog{
 const menu::Presets& saved;
 DWORD index;
 menu::Preset choice;
 HWND w=nullptr;
 HWND control(int id)const{return GetDlgItem(w,id);}
 int selected(int id)const{return int(SendDlgItemMessageW(w,id,CB_GETCURSEL,0,0));}
 template<class T,size_t N> T value(int id,const T (&values)[N])const{
  auto index=selected(id);check(index>=0&&index<int(N),tr(L"请选择一项设置。"));return values[index];
 }
 void select(int id,int pos){SendDlgItemMessageW(w,id,CB_SETCURSEL,pos,0);}
 void add(int id,const wchar_t* label){SendDlgItemMessageW(w,id,CB_ADDSTRING,0,(LPARAM)label);}
 void refresh(){
  bool pack=selected(Operation)<2,custom=selected(Location)==menu::Chosen;
  for(int id=FormatLabel;id<=Verify;id++)ShowWindow(control(id),pack?SW_SHOW:SW_HIDE);
  for(int id=EncodingLabel;id<=Explanation;id++)ShowWindow(control(id),pack?SW_HIDE:SW_SHOW);
  for(int id:{Target,Browse})EnableWindow(control(id),custom);
  bool split=selected(Format)<2;
  EnableWindow(control(Volume),split||packing::parseVolume(field(control(Volume)))!=0);
  SetDlgItemTextW(w,Unit,split?tr(L"纯数字按 MiB 计算"):tr(L"仅 ZIP 和 7Z 可分卷"));
  if(!split&&selected(Level)==0)select(Level,2);
 }
 void init(HWND window){
  w=window;
  if(index<saved.count)SetWindowTextW(w,tr(L"编辑快捷操作  -  panZip"));
  SendDlgItemMessageW(w,Title,EM_SETLIMITTEXT,size(choice.title)-1,0);
  SendDlgItemMessageW(w,Target,EM_SETLIMITTEXT,size(choice.folder)-1,0);
  packing::volumeChoices(control(Volume),choice.volume);
  SetDlgItemTextW(w,Title,choice.title);SetDlgItemTextW(w,Target,choice.folder);
  for(auto label:{tr(L"压缩为一个文件"),tr(L"分别压缩"),tr(L"智能解压"),tr(L"解压到同名文件夹"),tr(L"直接解压到指定位置")})add(Operation,label);
  for(auto label:{tr(L"原文件所在文件夹"),tr(L"桌面"),tr(L"指定文件夹")})add(Location,label);
  for(auto label:{L"ZIP",L"7Z",L"TAR.GZ",L"TAR.XZ",L"TAR.BZ2"})add(Format,label);
  for(auto label:{tr(L"仅打包"),tr(L"最快"),tr(L"快速"),tr(L"标准"),tr(L"高压缩"),tr(L"极限")})add(Level,label);
  for(auto label:{tr(L"自动"),tr(L"简体中文 GBK"),L"UTF-8",tr(L"日文 Shift-JIS"),tr(L"简体中文 GB18030")})add(Encoding,label);
  for(int id:{Operation,Location,Format,Level,Encoding,Volume})SendDlgItemMessageW(w,id,CB_SETITEMHEIGHT,WPARAM(-1),appearance::scale(w,22));
  select(Location,choice.location);select(Format,choice.format);
  select(Operation,int(find(begin(menu::operations),end(menu::operations),choice.action)-begin(menu::operations)));
  select(Level,int(find(begin(packing::levels),end(packing::levels),choice.level)-begin(packing::levels)));
  select(Encoding,int(find(begin(menu::encodings),end(menu::encodings),choice.cp)-begin(menu::encodings)));
  CheckDlgButton(w,Date,choice.date);CheckDlgButton(w,Verify,choice.verify);
  refresh();
 }
 menu::Preset collect(){
  menu::Preset result;result.position=choice.position;
  auto name=field(control(Title));
  check(!name.empty()&&name.size()<size(result.title)&&!iswspace(name.front())&&!iswspace(name.back())&&
        name.find(L'&')==S::npos,tr(L"请填写菜单名称，不能包含 & 或首尾空格。"));
  for(unsigned i=0;i<menu::Count;++i)check(name!=menu::title(i),tr(L"已有同名命令，请换一个名称。"));
  for(DWORD i=0;i<saved.count;i++)check(i==index||name!=saved.data[i].title,tr(L"已有同名快捷操作，请换一个名称。"));
  copy(name.begin(),name.end(),result.title);
  result.action=value(Operation,menu::operations);
  result.location=BYTE(selected(Location));
  if(result.location==menu::Chosen){
   auto path=field(control(Target));
   check(path.size()<size(result.folder)&&P(path).is_absolute()&&fs::is_directory(ioPath(path)),tr(L"请选择已有的保存目录。"));
   copy(path.begin(),path.end(),result.folder);
  }
  if(result.extract())result.cp=value(Encoding,menu::encodings);
  else{
   result.format=BYTE(selected(Format));
   result.level=BYTE(value(Level,packing::levels));
   check(result.split()||result.level,tr(L"仅打包适用于 ZIP 和 7Z，请选择其他压缩等级。"));
   result.volume=packing::parseVolume(field(control(Volume)));
   check(result.volume!=MAXDWORD,tr(packing::volumeError));
   check(!result.volume||result.split(),tr(L"请先清空分卷大小，或改用 ZIP 或 7Z。"));
   result.date=IsDlgButtonChecked(w,Date)==BST_CHECKED;
   result.verify=IsDlgButtonChecked(w,Verify)==BST_CHECKED;
  }
  check(result.valid(),tr(L"请检查菜单名称和快捷操作设置。"));
  return result;
 }
};
inline INT_PTR CALLBACK presetProc(HWND w,UINT m,WPARAM a,LPARAM b){
 auto d=(PresetDialog*)GetWindowLongPtrW(w,GWLP_USERDATA);
 try{
  if(m==WM_INITDIALOG){appearance::dialog(w);d=(PresetDialog*)b;SetWindowLongPtrW(w,GWLP_USERDATA,b);d->init(w);return TRUE;}
  if(!d)return FALSE;
  if(m==WM_CLOSE){EndDialog(w,0);return TRUE;}
  if(m!=WM_COMMAND)return FALSE;
  auto id=LOWORD(a);
  if(id==IDOK){d->choice=d->collect();EndDialog(w,IDOK);}
  else if(id==IDCANCEL)EndDialog(w,IDCANCEL);
  else if(id==Browse){
   auto p=pickFolder(tr(L"选择保存目录"),field(d->control(Target)),w);
   if(!p.empty()){
    check(p.native().size()<size(d->choice.folder),tr(L"目录太长，请选择更短的路径。"));
    SetDlgItemTextW(w,Target,p.c_str());
   }
  }else if(HIWORD(a)==CBN_SELCHANGE){
   if(id==Volume)d->select(Volume,d->selected(Volume));
   d->refresh();
  }
  return TRUE;
 }catch(...){warning(failure(),w);}
 return FALSE;
}
} // namespace menuEditor
