#pragma once
#include <xmllite.h>
namespace docxPreview {
constexpr size_t limit=2u<<20;
inline void require(bool ok){
 if(!ok)throw S(tr(L"无法预览 DOCX 正文，请解压后查看。"));
}
// 只在内存中取一个固定成员。忽略关系、模板、图片及其他嵌入对象。
inline void document(string_view bytes,string& xml){
 using zipDirectory::word;
 using zipDirectory::dword;
 constexpr string_view part="word/document.xml";
 require(bytes.size()>=22&&bytes.size()<=limit);
 auto data=reinterpret_cast<const unsigned char*>(bytes.data());
 size_t end=bytes.size()-22;
 const size_t floor=end>65535?end-65535:0;
 while(dword(data+end)!=0x06054b50||word(data+end+20)!=bytes.size()-22-end){
  require(end>floor);--end;
 }
 auto footer=data+end;
 size_t dir=dword(footer+16),pos=dir,count=word(footer+10);
 require(!dword(footer+4)&&word(footer+8)==count&&count<=4096&&dir<=end&&dword(footer+12)==end-dir);
 const unsigned char* entry=nullptr;
 for(size_t i=0;i<count;++i){
  require(end-pos>=46);
  auto p=data+pos;
  const size_t n=word(p+28),length=46+n+word(p+30)+word(p+32);
  require(dword(p)==0x02014b50&&length<=end-pos&&!word(p+34));
  if(bytes.substr(pos+46,n)==part){
   require(!entry);entry=p;
  }
  pos+=length;
 }
 require(pos==end&&entry);
 size_t local=dword(entry+42),packed=dword(entry+20),size=dword(entry+24);
 auto flags=word(entry+8),method=word(entry+10);
 require(local<=dir&&dir-local>=30&&size&&size<=limit&&!(flags&~0x80eu)&&(method==0||method==8));
 auto header=data+local;
 require(dword(header)==0x04034b50&&word(header+6)==flags&&word(header+8)==method&&
         word(header+26)==part.size()&&bytes.substr(local+30,part.size())==part);
 if(!(flags&8))require(dword(header+14)==dword(entry+16)&&dword(header+18)==packed&&dword(header+22)==size);
 size_t start=local+30+part.size()+word(header+28);
 require(start<=dir&&packed<=dir-start);
 if(!method){
  require(packed==size);xml.assign(bytes.substr(start,size));
 }else{
  unique_ptr<libdeflate_decompressor,decltype(&libdeflate_free_decompressor)> dec(
    libdeflate_alloc_decompressor(),libdeflate_free_decompressor);
  xml.resize(size);
  size_t used=0;
  require(dec&&libdeflate_deflate_decompress_ex(dec.get(),data+start,packed,xml.data(),size,&used,nullptr)==LIBDEFLATE_SUCCESS&&used==packed);
 }
 require(libdeflate_crc32(0,xml.data(),xml.size())==dword(entry+16));
}
inline void read(string_view bytes,S& text){
 struct Plain{string xml;~Plain(){wipePreview(xml);}} plain;
 document(bytes,plain.xml);
 // XmlLite 随 Windows 提供。只加载系统目录中的版本，不解析 DTD 或外部引用。
 wchar_t dir[MAX_PATH];
 auto n=GetSystemDirectoryW(dir,MAX_PATH);
 require(n&&n<MAX_PATH);
 unique_ptr<remove_pointer_t<HMODULE>,decltype(&FreeLibrary)> dll(
  LoadLibraryW((P(dir)/L"xmllite.dll").c_str()),FreeLibrary);
 require(bool(dll));
 auto create=reinterpret_cast<decltype(&CreateXmlReader)>(GetProcAddress(dll.get(),"CreateXmlReader"));
 struct Input{
  IStream* stream=nullptr;IXmlReader* reader=nullptr;
  ~Input(){if(reader)reader->Release();if(stream)stream->Release();}
 } input;
 auto& r=input.reader;
 input.stream=SHCreateMemStream(reinterpret_cast<const BYTE*>(plain.xml.data()),UINT(plain.xml.size()));
 require(create&&input.stream&&SUCCEEDED(create(__uuidof(IXmlReader),reinterpret_cast<void**>(&r),nullptr))&&r&&
         SUCCEEDED(r->SetProperty(XmlReaderProperty_DtdProcessing,DtdProcessing_Prohibit))&&
         SUCCEEDED(r->SetProperty(XmlReaderProperty_XmlResolver,0))&&
         SUCCEEDED(r->SetProperty(XmlReaderProperty_MaxElementDepth,128))&&SUCCEEDED(r->SetInput(input.stream)));
 XmlNodeType node;
 HRESULT status;
 bool body=false,seen=false;
 UINT run=0;
 text.reserve(plain.xml.size());
 unsigned nodes=0;
 while((status=r->Read(&node))==S_OK){
  if(!(++nodes%1024))checkpoint();
  UINT depth=0;
  require(SUCCEEDED(r->GetDepth(&depth))&&depth<=128);
  if(node==XmlNodeType_Element||node==XmlNodeType_EndElement){
   const wchar_t *uri=nullptr,*local=nullptr;UINT ns=0,len=0;
   require(SUCCEEDED(r->GetNamespaceUri(&uri,&ns))&&SUCCEEDED(r->GetLocalName(&local,&len))&&local);
   wstring_view space(uri?uri:L"",ns),tag(local,len);
   bool word=space==L"http://schemas.openxmlformats.org/wordprocessingml/2006/main"||
             space==L"http://purl.oclc.org/ooxml/wordprocessingml/main";
   bool open=node==XmlNodeType_Element;
   if(!depth)require(word&&tag==L"document");
   if(!word)continue;
   if(depth==1&&tag==L"body"){
    if(open){require(!seen);seen=true;}
    body=open&&!r->IsEmptyElement();
   }else if(body){
    if(tag==L"t")run=open&&!r->IsEmptyElement()?depth:0;
    else if(tag==L"p"&&(!open||r->IsEmptyElement()))text+=L"\r\n";
    else if(open&&(tag==L"br"||tag==L"cr"))text+=L"\r\n";
    else if(open&&tag==L"tab")text+=L'\t';
   }
  }else if(body&&run&&depth==run+1&&(node==XmlNodeType_Text||node==XmlNodeType_CDATA||node==XmlNodeType_Whitespace)){
   const wchar_t* value=nullptr;UINT length=0;
   require(SUCCEEDED(r->GetValue(&value,&length))&&value);
   appendPreviewLines(text,wstring_view(value,length));
  }
  require(text.size()<=limit);
 }
 require(status==S_FALSE&&seen&&text.find_first_not_of(L" \t\r\n")!=S::npos);
 if(text.ends_with(L"\r\n"))text.resize(text.size()-2);
}
}
