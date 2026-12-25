#pragma once
#include <bcrypt.h>

// 只接收界面提供的密码。AES、SHA 和 PBKDF2 使用 Windows 自带的 CNG。
namespace rarCrypto {
using namespace fengzip::rar;
inline void ok(NTSTATUS status){check(status>=0,L"系统无法完成 RAR 解密。");}
struct Algorithm{
 BCRYPT_ALG_HANDLE h=nullptr;
 Algorithm(LPCWSTR name,ULONG flags=0){ok(BCryptOpenAlgorithmProvider(&h,name,nullptr,flags));}
 Algorithm(const Algorithm&)=delete;
 ~Algorithm(){BCryptCloseAlgorithmProvider(h,0);}
};
struct Hash{
 BCRYPT_HASH_HANDLE h=nullptr;
 Hash()=default;
 Hash(const Hash&)=delete;
 ~Hash(){if(h)BCryptDestroyHash(h);}
};
template<size_t N> struct SecretBytes{
 Byte data[N]{};
 ~SecretBytes(){SecureZeroMemory(data,N);}
};
} // namespace rarCrypto
#include "rar_old_crypto.hpp"
namespace rarCrypto {
struct Material{
 SecretBytes<32> key,mac;
 SecretBytes<16> iv;
 void modern(const Encryption& e,const S& password){
  Algorithm sha(BCRYPT_SHA256_ALGORITHM,BCRYPT_ALG_HANDLE_HMAC_FLAG);
  SecretBytes<2048> bytes;
  int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,password.data(),int(password.size()),
                            reinterpret_cast<char*>(bytes.data),sizeof(bytes.data),nullptr,nullptr);
  check(n>0,L"RAR 密码无效。");
  auto derive=[&](unsigned extra,Byte* out){
   checkpoint();
   ok(BCryptDeriveKeyPBKDF2(sha.h,bytes.data,n,const_cast<Byte*>(e.salt.data()),16,
                            (1ull<<e.power)+extra,out,32,0));
  };
  if(e.verify){
   Algorithm plain(BCRYPT_SHA256_ALGORITHM);
   Hash validation;SecretBytes<32> sum,proof;
   ok(BCryptCreateHash(plain.h,&validation.h,nullptr,0,nullptr,0,0));
   ok(BCryptHashData(validation.h,const_cast<Byte*>(e.check.data()),8,0));
   ok(BCryptFinishHash(validation.h,sum.data,32,0));
   require(!memcmp(sum.data,e.check.data()+8,4));
   derive(32,proof.data);
   unsigned diff=0;
   for(unsigned i=0;i<8;++i)diff|=proof.data[i]^proof.data[i+8]^proof.data[i+16]^proof.data[i+24]^e.check[i];
   check(!diff,L"RAR 密码不正确。");
  }
  derive(0,key.data);
  if(e.mac)derive(16,mac.data);
 }
 void legacy(const Encryption& e,const S& password){
  Algorithm sha(BCRYPT_SHA1_ALGORITHM);Hash hash;
  ok(BCryptCreateHash(sha.h,&hash.h,nullptr,0,nullptr,0,0));
  size_t length=password.size()*2;
  SecretBytes<1040> record;
  check(length&&length<=1024,L"RAR 密码长度无效。");
  memcpy(record.data,password.data(),length);
  if(e.salted){memcpy(record.data+length,e.salt.data(),8);length+=8;}
  SecretBytes<20> sum;
  for(unsigned i=0;i<(1u<<18);++i){
   memcpy(record.data+length,&i,3);
   ok(BCryptHashData(hash.h,record.data,ULONG(length+3),0));
   if(!(i&16383)){
    checkpoint();Hash snapshot;
    ok(BCryptDuplicateHash(hash.h,&snapshot.h,nullptr,0,0));
    ok(BCryptFinishHash(snapshot.h,sum.data,20,0));
    iv.data[i>>14]=sum.data[19];
   }
  }
  ok(BCryptFinishHash(hash.h,sum.data,20,0));
  for(unsigned i=0;i<16;++i)key.data[i]=sum.data[i^3];
 }
 Digest authenticate(const Byte* data,ULONG size)const{
  Algorithm sha(BCRYPT_SHA256_ALGORITHM,BCRYPT_ALG_HANDLE_HMAC_FLAG);
  Hash hash;Digest sum{};
  ok(BCryptCreateHash(sha.h,&hash.h,nullptr,0,const_cast<Byte*>(mac.data),32,0));
  ok(BCryptHashData(hash.h,const_cast<Byte*>(data),size,0));
  ok(BCryptFinishHash(hash.h,sum.data(),32,0));return sum;
 }
 Word checksum(Word crc)const{
  auto sum=authenticate(reinterpret_cast<Byte*>(&crc),4);
  Word value=0;
  for(unsigned i=0;i<32;++i)value^=Word(sum[i])<<(8*(i%4));
  return value;
 }
};
struct CBC{
 Algorithm aes{BCRYPT_AES_ALGORITHM};
 BCRYPT_KEY_HANDLE key=nullptr;
 SecretBytes<16> iv;
 CBC(const Encryption& e,Material& m){
  memcpy(iv.data,e.modern?e.iv.data():m.iv.data,16);
  ok(BCryptSetProperty(aes.h,BCRYPT_CHAINING_MODE,(PUCHAR)BCRYPT_CHAIN_MODE_CBC,sizeof(BCRYPT_CHAIN_MODE_CBC),0));
  ok(BCryptGenerateSymmetricKey(aes.h,&key,nullptr,0,m.key.data,e.modern?32:16,0));
 }
 ~CBC(){if(key)BCryptDestroyKey(key);}
 void decrypt(Byte* p,size_t n){
  require(n%16==0&&n<=ULONG_MAX);
  ULONG count=0;
  ok(BCryptDecrypt(key,p,ULONG(n),nullptr,iv.data,16,p,ULONG(n),&count,0));require(count==n);
 }
};
inline Open session(Key password){
 if(!password)return {};
 // 同一轮读取仅缓存最近一组派生密钥。每个文件头和数据流仍使用各自的 IV。
 return [password,last=Encryption{},cache=shared_ptr<Material>{}](const Encryption& e)mutable{
  if(e.old){
   auto old=std::make_shared<OldCipher>(e.old);
   old->init(password->value);
   Cipher result;
   result.decrypt=[old](Byte* p,size_t n){old->decrypt(p,n);};
   return result;
  }
  if(!cache||last.modern!=e.modern||last.salted!=e.salted||last.salt!=e.salt||
     last.power!=e.power||last.verify!=e.verify||last.check!=e.check||last.mac!=e.mac){
   auto m=make_shared<Material>();
   if(e.modern)m->modern(e,password->value);else m->legacy(e,password->value);
   last=e;cache=std::move(m);
  }
  Cipher result;
  result.decrypt=[cbc=make_shared<CBC>(e,*cache)](Byte* p,size_t n){cbc->decrypt(p,n);};
  if(e.mac){
   result.checksum=[m=cache](Word crc){return m->checksum(crc);};
   result.authenticate=[m=cache](const Digest& hash){return m->authenticate(hash.data(),32);};
  }
  return result;
 };
}
} // namespace rarCrypto
