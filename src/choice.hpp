#pragma once
// 仅响应明确的按钮选择，关闭窗口和 Esc 都保留原设置。
inline int chooseAction(HWND owner,LPCWSTR title,LPCWSTR question,LPCWSTR details,
                       const vector<TASKDIALOG_BUTTON>& buttons,int defaultButton=IDCANCEL,LPCWSTR footer=nullptr){
 auto dialog=reinterpret_cast<decltype(&TaskDialogIndirect)>(GetProcAddress(GetModuleHandleW(L"comctl32.dll"),"TaskDialogIndirect"));
 TASKDIALOGCONFIG cfg{sizeof(cfg)};
 cfg.hwndParent=owner;cfg.pszWindowTitle=title;cfg.pszMainInstruction=question;cfg.pszContent=details;cfg.pszFooter=footer;
 cfg.dwFlags=TDF_ALLOW_DIALOG_CANCELLATION|TDF_POSITION_RELATIVE_TO_WINDOW;
 cfg.pButtons=buttons.data();cfg.cButtons=UINT(buttons.size());cfg.nDefaultButton=defaultButton;
 int result=IDCANCEL;
 check(dialog&&SUCCEEDED(dialog(&cfg,&result,nullptr,nullptr)),tr(L"无法显示确认窗口，已保留原设置。"));
 return result;
}
