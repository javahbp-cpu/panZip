#pragma once
inline void testPreview312(const P& root){
 const string xml=R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>甲&amp;乙</w:t><w:tab/><w:t> C </w:t><w:br/><w:t>&#x4E2D;</w:t><w:instrText>ignored</w:instrText></w:r></w:p><w:p><w:r><w:t>Done</w:t></w:r></w:p></w:body></w:document>)";
 auto make=[](const string& data,bool compress=false,bool duplicate=false){
  zipWriter::File f;f.name="word/document.xml";f.size=data.size();f.crc=libdeflate_crc32(0,data.data(),data.size());
  string bytes=data;
  if(compress){
   unique_ptr<libdeflate_compressor,decltype(&libdeflate_free_compressor)> enc(libdeflate_alloc_compressor(3),libdeflate_free_compressor);
   check(bool(enc),L"docx test encoder");
   bytes.resize(libdeflate_deflate_compress_bound(enc.get(),data.size()));
   bytes.resize(libdeflate_deflate_compress(enc.get(),data.data(),data.size(),bytes.data(),bytes.size()));
   f.method=8;
  }
  f.packed=bytes.size();
  ostringstream out;zipWriter::Records records{out};
  auto header=records.header(f,false);out<<bytes;
  records.finish(vector<zipWriter::File>(duplicate?2:1,f),header+bytes.size());
  return out.str();
 };
 for(bool compressed:{false,true}){
  S text;docxPreview::read(make(xml,compressed),text);
  check(text==L"甲&乙\t C \r\n中\r\nDone",L"docx preview content");
 }
 {
  Stage stage(root);auto file=stage.path/L"sample.docx";
  ofstream(file,ios::binary)<<make(xml,true);
  auto archive=inspect(pack({file},stage.path/L"document.zip"));
  Preview p;preview(archive,archive.files.at(0),p);
  check(p.text==L"甲&乙\t C \r\n中\r\nDone",L"DOCX from ZIP without publishing");
 }
 auto reject=[](const string& data){
  S text;try{docxPreview::read(data,text);}catch(const S&){return;}
  throw S(L"docx preview must reject invalid input");
 };
 reject(make("<!DOCTYPE document [<!ENTITY x 'test'>]>"+xml));
 reject(make(xml.substr(0,xml.size()-6)));
 reject(make(xml,false,true));
 reject(make(xml+string(docxPreview::limit,' '),true));
 auto bad=make(xml);bad[bad.find("Done")]='X';reject(bad);
 reject(bad.substr(0,20));
 Archive ar;
 ar.files={{L"one.JPG"},{L"two.DOCX"},{L"three.txt"},{L"four.bin"},{L"five.txt"},{L"six.jpg"},{L"seven.txt"}};
 ar.files[4].enc=true;ar.files[5].size=(32u<<20)+1;ar.files[6].dir=true;
 vector<int> rows={2,3,4,5,6,1,0};
 check(previewKeys::neighbor(ar,rows,0,1)==5&&previewKeys::neighbor(ar,rows,5,-1)==0&&
       previewKeys::neighbor(ar,rows,5,1)==6&&previewKeys::neighbor(ar,rows,6,1)==-1&&
       !textFile(L".docx"),L"preview order, size, encryption and type checks");
}
