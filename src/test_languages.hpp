#pragma once
void testLanguages(HWND window){
 using i18n::Language;
 TestRegistry isolated;
 auto invalid=[](auto parse){
  try{parse();}catch(const S&){return;}
  check(false,L"invalid language resource accepted");
 };
 invalid([]{i18n::readIndex(wstring_view(L"a\0a\0",4));});
 invalid([]{i18n::readCatalog(L"unfinished",1);});
 invalid([]{i18n::readCatalog(S(L"a\0\0",3),2);});
 invalid([]{i18n::readCatalog(S(L"a\0",2),2);});
 invalid([]{i18n::readCatalog(S(L"a\0b\0",4),1);});
 LPCWSTR retained=nullptr;
 S previous;
 check(i18n::preference()==Language::Auto&&i18n::systemLanguage(0x0804)==Language::Simplified&&
       i18n::systemLanguage(0x1004)==Language::Simplified&&i18n::systemLanguage(0x0404)==Language::Traditional&&
       i18n::systemLanguage(0x0c04)==Language::Traditional&&i18n::systemLanguage(0x1404)==Language::Traditional&&
       i18n::systemLanguage(0x7c04)==Language::Traditional&&i18n::systemLanguage(0x0410)==Language::English&&
       i18n::systemLanguage(0x0816)==Language::Portuguese,L"system UI language and fallback");
 DWORD unknown=999;
 check(!RegSetKeyValueW(HKEY_CURRENT_USER,menu::settings,L"Language",REG_DWORD,&unknown,sizeof(unknown))&&
       i18n::preference()==Language::Auto&&!i18n::save(Language(unknown)),L"invalid language preference");
 // 即使翻译和用户指定的名称相同，也不碰用户的默认打开方式和自定义描述。
 S zip=integration::classes+L"panZip.Archive.zip";
 S choice=L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\.zip\\UserChoice";
 integration::put(choice,L"ProgId",L"Other.App");
 associations::registerApp(home/L"panZip.exe");
 integration::put(zip,nullptr,L"My ZIP");
 auto archive=current;
 S original=archive->files.front().name;
 SetWindowTextW(query,L"密码");
 for(unsigned n=1;n<size(i18n::names);n++){
  command(LANG_BASE+n);
  if(retained)check(previous==retained,L"previous translation pointer remains valid");
  if(n==2){retained=i18n::lookup(L"打开");check(retained!=nullptr,L"translation missing");previous=retained;}
  check(i18n::current()==Language(n)&&i18n::preference()==Language(n),L"language persistence");
  check(integration::get(integration::classes+L"panZip.Archive.rar")==associations::typeName(L".rar")&&integration::get(zip)==L"My ZIP"&&integration::get(choice,L"ProgId")==L"Other.App",L"retain user file associations");
  auto dc=GetDC(window);auto old=SelectObject(dc,body);
  auto fits=[&](HWND button){
   auto text=field(button);SIZE extent{};RECT rc{};
   GetClientRect(button,&rc);GetTextExtentPoint32W(dc,text.c_str(),int(text.size()),&extent);
   check(extent.cx<=rc.right,L"translated caption clipped: "+text);
  };
  for(auto b:buttons)if(GetDlgCtrlID(b)!=CANCELJOB&&browseOptions::shown(GetDlgCtrlID(b)))fits(b);
  for(auto b:{welcomeNew,welcomeTasks,welcomeOpen,welcomeSearch})fits(b);
  SelectObject(dc,old);ReleaseDC(window,dc);
  check(current==archive&&current->files.front().name==original&&field(query)==L"密码",L"preserve archive and query");
  check(field(GetDlgItem(window,OPEN))==tr(L"打开")&&field(welcomeOpen)==tr(L"打开压缩包…"),L"home labels");
  if(n>1)check(field(GetDlgItem(window,OPEN))!=L"打开",L"language catalog not applied");
  wchar_t label[128]{};LVCOLUMNW col{};col.mask=LVCF_TEXT;col.pszText=label;col.cchTextMax=size(label);
  check(ListView_GetColumn(listBox,0,&col)&&S(label)==tr(L"名称"),L"column label");
  auto popup=buildMenu({{LANG_MENU,L""}});
  auto choices=GetSubMenu(popup,0);
  check(choices&&GetMenuItemCount(choices)==int(size(i18n::names))+1&&
        (GetMenuState(choices,LANG_BASE+n,MF_BYCOMMAND)&MF_CHECKED),L"language submenu selection");
  DestroyMenu(popup);
  auto page=helpBook::read(helpBook::Dialog::manual());
  check(page.size()>=6&&page.back().title==L"GNU GPL v3"&&page.back().text.find(L"END OF TERMS AND CONDITIONS")!=S::npos,
        L"local guide and unmodified license");
  check(packing::parseVolume(packing::volumeLabel(0))==0&&packing::parseVolume(L"100 MiB")==100,L"localized volume choice");
  HWND dialog=CreateDialogW(appInst,MAKEINTRESOURCEW(107),nullptr,nullptr);
  check(dialog&&!IsWindowVisible(dialog),L"hidden creation dialog");
  SetDlgItemTextW(dialog,1400,L"打开");SetDlgItemTextW(dialog,1101,L"密码");
  appearance::dialog(dialog);
  check(field(GetDlgItem(dialog,IDOK))==tr(L"开始压缩")&&field(GetDlgItem(dialog,1400))==L"打开"&&
        field(GetDlgItem(dialog,1101))==L"密码",L"static translations only");
  DestroyWindow(dialog);
  if(n>1){
   check(i18n::lookup(L"未选择文件。")&&i18n::lookup(L"无法新建文件，可能有重名或权限限制。\n"),L"localized errors");
   try{throw S(L"无法新建文件，可能有重名或权限限制。\n打开.txt");}
   catch(...){check(failure()==S(tr(L"无法新建文件，可能有重名或权限限制。\n"))+L"打开.txt",L"preserve file name in errors");}
  }
 }
 command(LANG_BASE);
 check(i18n::current()==i18n::systemLanguage(GetUserDefaultUILanguage())&&i18n::preference()==Language::Auto,L"restore auto");
 command(LANG_BASE+int(Language::Simplified));
 SetWindowTextW(query,L"");
 cout<<"10 languages: detection, menu, persistence, archive, list, password, help and GPL PASS"<<endl;
}
