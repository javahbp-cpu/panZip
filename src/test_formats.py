import hashlib,os,pathlib,subprocess,tempfile,struct,json,binascii,sys
base=pathlib.Path(__file__).resolve().parents[1]
app=base/os.environ.get("FENGZIP_TEST_BIN","panZip.exe")
samples=base/'build/v11'

def test_quota():
    # python src/test_formats.py --asar-quota 只需 C++17 编译器，无需 Windows 或样本包。
    source = r"""
#include <cassert>
#include <cstdint>
using U=std::uint64_t;
void check(bool ok,const wchar_t* why){if(!ok)throw why;}
#define PANZIP_ASAR_QUOTA_ONLY
#include "native_read.hpp"
using nativeRead::AsarQuota;
void reject(AsarQuota& q,U units,U size){
 auto before=q;
 try{q.add(units,size);assert(false);}
 catch(const wchar_t*){
  assert(q.entries==before.entries && q.pathUnits==before.pathUnits && q.bytes==before.bytes);
 }
}
int main(){
 AsarQuota count,paths,file,total;
 for(int i=0;i<200000;++i)count.add(1,0);
 reject(count,1,0);
 for(int i=0;i<65536;++i)paths.add(256,0);
 reject(paths,1,0);
 constexpr U limit=32ull<<30;
 reject(file,1,limit+1);
 file.add(1,limit);
 file.add(1,0);
 reject(file,1,1);
 for(int i=0;i<32768;++i)total.add(8,1ull<<20);
 assert(total.bytes==limit);
 reject(total,8,1);
 reject(total,8,UINT64_MAX);
 reject(total,UINT64_MAX,0);
}
"""
    with tempfile.TemporaryDirectory() as tmp:
        cpp=pathlib.Path(tmp)/'quota.cpp'
        exe=cpp.with_suffix('.exe')
        cpp.write_text(source,encoding='utf-8')
        subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-I',base/'src',cpp,'-o',exe],check=True)
        subprocess.run([exe],check=True)
    print('ASAR quota boundaries PASS')

if sys.argv[1:]==['--asar-quota']:
    test_quota()
    sys.exit(0)

def write_asar(path,files,data=b''):
    header=json.dumps({'files':files},separators=(',',':')).encode()
    padded=(len(header)+3)//4*4
    path.write_bytes(struct.pack('<4I',4,padded+8,padded+4,len(header))+header.ljust(padded,b'\0')+data)

def test_asar(root):
    archive=root/'limits.asar'
    dest=root/'blocked'
    empty={'size':0}
    def accepted(files):
        write_asar(archive,files)
        subprocess.run([app,'--test',archive],check=True,timeout=90)

    def blocked(files,reason,data=b''):
        # 即使配额检查失效，末尾的链接也会阻止真正写出大批文件。
        write_asar(archive,{**files,'stop':{'link':'x'}},data)
        p=subprocess.run([app,'--extract',archive,dest],capture_output=True,timeout=90)
        error=p.stderr.decode('utf-16le',errors='replace')
        assert p.returncode==1 and reason in error,(reason,error)
        assert not dest.exists()

    shared={'size':3,'offset':'0'}
    write_asar(archive,{'a':{'files':{'one':shared}},'b':{'files':{'two':shared}},'zero':empty},b'abc')
    normal=root/'shared'
    subprocess.run([app,'--extract',archive,normal],check=True,timeout=40)
    assert {p.name:p.read_bytes() for p in normal.rglob('*') if p.is_file()}=={
        'one':b'abc','two':b'abc','zero':b''}

    leaves={str(i):empty for i in range(99999)}
    files={'a':{'files':leaves},'b':{'files':leaves}}
    accepted(files)
    blocked({**files,'extra':empty},'ASAR 条目超过')

    # 两个 250 单元目录，子路径各 256 单元，再补 12 单元，恰好 16 Mi。
    leaves={f'{i:05}':empty for i in range(32767)}
    files={c*248+'😀':{'files':leaves} for c in 'ab'}
    files['x'*12]=empty
    accepted(files)
    blocked({**files,'y':empty},'ASAR 完整路径总长超过')

    block=bytes(1<<20)
    leaves={str(i):{'offset':'0','size':len(block)} for i in range(16384)}
    files={'a':{'files':leaves},'b':{'files':leaves}}
    # 恰好 32 GiB 时应读到最后的链接，超出一个字节则提前拒绝。
    blocked(files,'不支持外置文件或符号链接',block)
    blocked({**files,'extra':{'offset':0,'size':1}},'ASAR 累计解压大小超过',block)
    blocked({'big':{'offset':0,'size':(32<<30)+1}},'ASAR 单文件超过')
    print('ASAR archive-wide limits PASS')

# 只运行 ASAR 集成测试时无需准备 RAR 样本。
if sys.argv[1:]==['--asar-only']:
    with tempfile.TemporaryDirectory() as tmp:
        test_asar(pathlib.Path(tmp))
    sys.exit(0)

def check(a,d,ok=True):
    p=subprocess.run([app,'--extract',a,d],capture_output=True,timeout=40)
    assert p.returncode==(0 if ok else 1),(a,p.stderr.decode('utf-16le',errors='replace'))
    if not ok:return
    files=[p for p in d.rglob('*') if p.is_file()]
    assert len(files)==1,files
    return files[0].read_bytes()
with tempfile.TemporaryDirectory(dir=base/'build') as tmp:
    root=pathlib.Path(tmp)
    data=b'FengZip test payload!!'
    # SHA-256 of the original files decoded by stock 7-Zip 26.06.
    for name,digest in {
        'test_read_format_rar_noeof':'5a5f16e01faf8adf92eb4499a2d3e93010c4b41dbb7f698f4a8466d9f58e6dd2',
        'test_read_format_rar5_stored':'fef9ad8cf601b43f76c6320075f62267c6e5c0a526d750a70b80c919a4a0aad8',
        'test_read_format_rar5_compressed':'588870a2dade35c2650fbb7898c9a9c7f21fce7c281198604e8d0c9737f2c375',
    }.items():
        a=samples/(name+'.rar')
        assert hashlib.sha256(check(a,root/name)).hexdigest()==digest
        print(name,'PASS',flush=True)
    for name in ['test_read_format_rar','test_read_format_rar_compress_normal']:
        check(samples/(name+'.rar'),root/name,False)
        print(name,'link rejected PASS',flush=True)
    write_asar(root/'demo.asar',{'test':{'files':{'file.txt':{'offset':'0','size':len(data)}}}},data)
    test_asar(root)
    line=binascii.b2a_uu(data,backtick=True).strip(b'\n')
    for ext in ['uu','uue','xxe']:
        payload=line
        if ext=='xxe':
            alphabet=b'+-0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz'
            payload=bytes(alphabet[(v-32)&63] for v in line)
        (root/('demo.'+ext)).write_bytes(b'begin 644 file.txt\n'+payload+b'\nend\n')
        # 同一个包内逐项识别。GBK 的“乗”含 0x5c 尾字节，不能当路径分隔符。
        mixed=root/('mixed.'+ext)
        names=[('报告.txt','utf8'),('乗车.txt','gbk'),('café.txt','latin1')]
        mixed.write_bytes(b''.join(b'begin 644 '+name.encode(enc)+b'\r\n'+payload+b'\r\nend\r\n'
                                   for name,enc in names))
        out=root/('mixed-'+ext)
        subprocess.run([app,'--extract',mixed,out],check=True,timeout=30)
        assert {f.name:f.read_bytes() for f in out.rglob('*') if f.is_file()}=={s:data for s,_ in names}
        for invalid in [b'folder/name',b'folder\\name']:
            mixed.write_bytes(b'begin 644 '+invalid+b'\n'+payload+b'\nend\n')
            check(mixed,root/'rejected',False)
            assert not (root/'rejected').exists()
    # 只测试目录，不在磁盘上创建 20 万个空文件。
    many=root/'many.uue'
    with many.open('wb') as stream:
        for i in range(200000):
            stream.write(b'begin 644 %d.txt\n\x60\nend\n'%i)
    subprocess.run([app,'--test',many],check=True,timeout=90)
    with many.open('ab') as stream:
        stream.write(b'begin 644 extra.txt\n\x60\nend\n')
    result=subprocess.run([app,'--test',many],capture_output=True,timeout=90)
    assert result.returncode==1 and '编码文件条目过多' in result.stderr.decode('utf-16le')
    print('UU, UUE, XXE mixed UTF-8, GBK, Latin-1, path and count limits PASS')
    (root/'demo.br').write_bytes(bytes.fromhex('8b0a8046656e675a69702074657374207061796c6f6164212103'))
    (root/'demo.lz4').write_bytes(bytes.fromhex('04224d186070731600008046656e675a69702074657374207061796c6f6164212100000000'))
    for ext in ['asar','br','lz4','uu','uue','xxe']:
        assert check(root/('demo.'+ext),root/ext)==data
        print(ext,'roundtrip PASS',flush=True)
    for ext in ['br','lz4','uu','uue','xxe']:
        bad=root/('bad.'+ext)
        bad.write_bytes((root/('demo.'+ext)).read_bytes()[:-4])
        check(bad, root/('invalid-'+ext), False)
        assert not (root/('invalid-'+ext)).exists()
    frame=(root/'demo.lz4').read_bytes()
    (root/'multiple.lz4').write_bytes(frame*3)
    assert check(root/'multiple.lz4',root/'frames')==data*3
    print('Truncated inputs rejected and concatenated LZ4 frames decoded PASS')
    # 目录解析失败时不发布结果
    (root/'bad.asar').write_bytes(b'broken')
    check(root/'bad.asar',root/'invalid',False)
    assert not (root/'invalid').exists()
    print('Malformed ASAR rejected PASS')
