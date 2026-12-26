// 构建期用项目现有的 libdeflate 分别压缩组件。长度和 CRC32 均为小端。
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "libdeflate.h"

int main(int argc,char** argv){
 if(argc!=3)return 2;
 FILE* in=fopen(argv[1],"rb");
 if(!in||fseek(in,0,SEEK_END))return 1;
 long length=ftell(in);
 if(length<=0||length>(16<<20)||fseek(in,0,SEEK_SET))return 1;
 uint32_t size=(uint32_t)length;
 unsigned char* data=malloc(size);
 if(!data||fread(data,1,size,in)!=size||fclose(in))return 1;
 struct libdeflate_compressor* enc=libdeflate_alloc_compressor(10);
 if(!enc)return 1;
 size_t bound=libdeflate_deflate_compress_bound(enc,size);
 unsigned char* packed=malloc(bound);
 if(!packed)return 1;
 size_t count=libdeflate_deflate_compress(enc,data,size,packed,bound);
 libdeflate_free_compressor(enc);
 uint32_t header[]={size,libdeflate_crc32(0,data,size)};
 free(data);
 if(!count)return 1;
 FILE* out=fopen(argv[2],"wb");
 if(!out)return 1;
 int ok=fwrite(header,1,sizeof(header),out)==sizeof(header)&&fwrite(packed,1,count,out)==count;
 free(packed);
 return fclose(out)||!ok;
}
