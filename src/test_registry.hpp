#pragma once
struct TestRegistry {
 HKEY key=nullptr;
 S name;
 TestRegistry(){
  GUID id;CoCreateGuid(&id);wchar_t guid[48];StringFromGUID2(id,guid,48);
  name=S(L"Software\\FengZipTest-")+guid;
  check(RegCreateKeyExW(HKEY_CURRENT_USER,name.c_str(),0,nullptr,REG_OPTION_NON_VOLATILE,KEY_ALL_ACCESS,nullptr,&key,nullptr)==0,L"test key");
  check(!RegOverridePredefKey(HKEY_CURRENT_USER,key),L"redirect HKCU");
 }
 ~TestRegistry(){
  RegOverridePredefKey(HKEY_CURRENT_USER,nullptr);RegCloseKey(key);
  RegDeleteTreeW(HKEY_CURRENT_USER,name.c_str());
 }
};
