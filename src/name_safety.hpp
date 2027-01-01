#pragma once
namespace nameSafety {
// 只改显示文字，读取、校验及保存仍使用归档内的原始名称。
inline bool directional(wchar_t c){
 return c==0x061c||c==0x200e||c==0x200f||(c>=0x202a&&c<=0x202e)||(c>=0x2066&&c<=0x2069);
}
inline S visible(S name){
 for(auto& c:name)if(directional(c))c=L'◇';
 return name;
}
inline wstring_view leaf(wstring_view name){
 auto pos=name.find_last_of(L"\\/");
 return pos==wstring_view::npos?name:name.substr(pos+1);
}
inline bool suspicious(wstring_view path,bool folder=false){
 if(any_of(path.begin(),path.end(),directional))return true;
 if(folder)return false;
 auto name=leaf(path);auto dot=name.rfind(L'.');
 if(dot==wstring_view::npos||!dot||name.size()-dot>8)return false;
 auto stem=name.substr(0,dot);
 while(!stem.empty()&&(stem.back()==L' '||stem.back()==L'.'))stem.remove_suffix(1);
 auto first=stem.rfind(L'.');
 if(first==wstring_view::npos||stem.size()-first>8)return false;
 // 仅提示伪装成常用文档、图片等的可执行文件，保留普通版本号和 .tar.gz 等复合后缀。
 static const set<S> executable={L".exe",L".scr",L".com",L".pif",L".msi",L".cmd",L".bat",L".ps1",L".vbs",
  L".vbe",L".js",L".jse",L".wsf",L".wsh",L".hta",L".lnk",L".url",L".cpl",L".reg",L".chm",L".jar"};
 static const set<S> document={L".pdf",L".txt",L".doc",L".docx",L".xls",L".xlsx",L".ppt",L".pptx",L".rtf",
  L".csv",L".jpg",L".jpeg",L".png",L".gif",L".bmp",L".webp",L".mp3",L".mp4",L".avi",L".mkv",L".zip",L".rar",L".7z"};
 return executable.contains(lower(S(name.substr(dot))))&&document.contains(lower(S(stem.substr(first))));
}
inline S label(wstring_view path,bool folder=false,bool full=false){
 auto text=full?path:leaf(path);
 if(!suspicious(path,folder))return S(text);
 auto name=leaf(path);auto dot=name.rfind(L'.');
 S ext=folder?tr(L"目录"):dot==wstring_view::npos||dot==0?tr(L"无后缀"):visible(S(name.substr(dot)));
 return tr(L"注意 [")+ext+L"]  "+visible(S(text));
}
// 仅给同名行加原始目录序号。排序和筛选不会改变序号，也不改变实际保存的文件名。
inline S rowLabel(const S& name,bool dir,int index,bool clash,bool full=false){
 auto text=label(name,dir,full);
 if(clash)text=L"[#"+to_wstring(index+1)+L"] "+text;
 return text;
}
inline bool confirm(HWND owner,const Archive& a,const vector<int>& selected={}){
 size_t count=0;S sample;
 auto visit=[&](const Entry& e){
  if(!suspicious(e.name,e.dir))return;
  if(!count++)sample=label(e.name,e.dir);
 };
 if(selected.empty()){for(auto& e:a.files)visit(e);}
 else for(int i:selected)visit(a.files.at(i));
 if(!count)return true;
 auto message=visible(a.file.filename().wstring())+tr(L" 中有 ")+to_wstring(count)+tr(L" 项使用易混淆的双后缀或文字方向控制符。\n\n")+
  sample+tr(L"\n\n方括号内为实际后缀或类型，◇ 表示方向控制符。请确认来源可信后再继续解压。");
 return MessageBoxW(owner,message.c_str(),tr(L"请核对文件名"),MB_OKCANCEL|MB_DEFBUTTON2|MB_ICONWARNING)==IDOK;
}
}
