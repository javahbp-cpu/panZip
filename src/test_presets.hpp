#pragma once
// 调用方已隔离 HKCU。直接操作隐藏对话框，不注册或刷新真实 Explorer 菜单。
void testPresets(menuEditor::Dialog& editor,const vector<P>& files,const P& root){
 namespace e=menuEditor;
 menu::Presets saved;
 check(menu::readPresets(saved)&&!saved.count,L"old menu has no presets");
 e::PresetDialog d{saved,0};
 HWND w=CreateDialogParamW(appInst,MAKEINTRESOURCEW(150),nullptr,e::presetProc,(LPARAM)&d);
 check(w&&!IsWindowVisible(w)&&d.selected(e::Operation)==0&&d.selected(e::Level)==2,L"preset editor");
 auto rejected=[&]{try{d.collect();}catch(const S&){return true;}return false;};
 auto set=[&](int id,const wchar_t* value){SetDlgItemTextW(w,id,value);};
 check(rejected(),L"empty preset name");
 set(e::Title,L"备份报表");d.select(e::Location,menu::Chosen);d.refresh();
 check(rejected()&&IsWindowEnabled(d.control(e::Browse)),L"custom destination required");
 set(e::Target,root.c_str());
 d.select(e::Format,1);d.select(e::Level,3);
 set(e::Volume,L"0");check(rejected(),L"preset invalid volume");
 set(e::Volume,L"10");d.select(e::Format,2);d.refresh();check(rejected(),L"preset TAR split");
 d.select(e::Format,1);d.refresh();
 CheckDlgButton(w,e::Date,BST_CHECKED);CheckDlgButton(w,e::Verify,BST_CHECKED);
 auto item=d.collect();editor.insert(item);
 check(editor.custom(editor.selected())==0&&editor.presets.valid(),L"insert before customize");
 auto plan=presetPlan(files,item);
 check(plan.options.verify&&plan.options.volumeMiB==10&&plan.options.level==5&&
       plan.dest==root/L"报表.7z"&&!plan.stamp.empty()&&!plan.separate,L"preset plan");
 Result result;packPlan(files,plan,result,false);
 check(!result.opened&&result.path.filename()==L"报表"+plan.stamp+L".7z.001"&&inspect(result.path).bytes==7,
       L"dated preset verified split output");
 check(plan.options.volumeBytes()==10485760,L"legacy preset MiB size");
 set(e::Volume,L"1 GB");
 auto decimal=d.collect();
 check(decimal.valid()&&presetPlan(files,decimal).options.volumeBytes()==1000000000,L"decimal preset");
 decimal.volume=menu::decimalMB;check(!decimal.valid(),L"reject empty decimal preset");
 set(e::Volume,L"1 GiB");
 check(presetPlan(files,d.collect()).options.volumeBytes()==1073741824,L"binary preset");
 set(e::Title,L"解压报表");d.select(e::Operation,3);d.select(e::Encoding,1);d.refresh();
 auto extract=d.collect();
 check(extract.action==menu::Folder&&extract.cp==936&&!extract.volume&&!extract.verify&&
       presetTarget(extract)==root,L"extract settings ignore hidden pack choices");
 d.select(e::Encoding,4);
 check(d.collect().cp==54936,L"GB18030 preset");
 DestroyWindow(w);
 editor.insert(extract);
 editor.command(e::Up);editor.command(e::Up);
 check(editor.selected()==9&&editor.custom(9)==1&&editor.presets.valid(),L"mixed preset order");
 ListView_SetCheckState(editor.list,9,FALSE);editor.read();
 check(menu::writePresets(editor.presets)&&menu::readPresets(saved)&&saved.count==2,L"persist presets");
 S token=menu::argument(saved.revision,0);
 check(menu::parse(token)==menu::Shortcut&&saved.lookup(token)&&!saved.lookup(token+L"1")&&
       !saved.lookup(menu::argument(saved.revision,1)),L"preset token and hidden command");
 editor.command(e::Remove);
 check(editor.presets.count==1&&editor.presets.valid()&&menu::writePresets(editor.presets)&&
       !editor.presets.lookup(token),L"removed preset invalidates stale menu");
 bool stale=false;
 try{runPreset(token,files);}catch(const S&){stale=true;}
 check(stale,L"reject stale invocation");
 saved.data[0].format=255;
 check(!menu::writePresets(saved),L"preset format bounds");
 check(!RegSetKeyValueW(HKEY_CURRENT_USER,menu::settings,menu::presetKey,REG_BINARY,&saved,sizeof(saved))&&
       !menu::readPresets(saved)&&!saved.count,L"invalid preset settings ignored");
 check(menu::writePresets(saved)&&menu::readPresets(saved)&&!saved.count,L"clear presets");
 cout<<"Custom menu editor, pack and extract presets, stale and invalid commands PASS"<<endl;
}
