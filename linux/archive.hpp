#pragma once
#include <QtCore>
#include <archive.h>
#include <archive_entry.h>
#include <zip.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <fcntl.h>
#include <atomic>
#include <mutex>
#include <vector>
#include "../src/parallel.hpp"
#include "../src/archive_limits.hpp"

namespace fz {
using std::unique_ptr;
using std::vector;
using U = quint64;
struct Task {
    std::atomic<bool> stop{false};
    std::atomic<unsigned> workers{0};
    std::atomic<U> done{0}, total{0};
    unsigned threads=0;
    QByteArray password;
    fengzip::SpaceBudget space;
    bool monitor=false;
    void checkSpace(const QString &root,U bytes=0,bool force=false){
        if(monitor&&!space.allow(bytes,[&]{
            auto available=QStorageInfo(root).bytesAvailable();
            if(available<0)throw QStringLiteral("无法读取磁盘剩余空间。");
            return U(available);
        },false,force))throw QStringLiteral("解压过程中磁盘剩余空间不足，已停止写入。");
    }
    void check() const { if(stop) throw QStringLiteral("已取消"); }
};
inline void require(bool ok,const QString &message){ if(!ok)throw message; }
struct Member { QString path; U size; bool directory; bool encrypted; };
using List = vector<Member>;
inline bool isZip(const QString &name){return name.endsWith(".zip",Qt::CaseInsensitive);}
inline bool isArchive(const QString &name){
    static const QStringList types={"zip","7z","rar","tar","tgz","gz","bz2","xz","zst","iso","cab","jar","apk","cpio"};
    return QFileInfo(name).isFile() && types.contains(QFileInfo(name).suffix().toLower());
}
inline QString stem(const QString &file){
    auto s=QFileInfo(file).completeBaseName();
    if(s.endsWith(".tar",Qt::CaseInsensitive))s.chop(4);
    if(s.isEmpty()||s=="."||s=="..")return "Archive";
    return s;
}
// 仅将普通文件和目录写入私有暂存区。禁止链接、绝对路径和重复条目。
inline QString safeName(QString name,bool dir){
    name.replace('\\','/');
    while(name.startsWith("./"))name.remove(0,2);
    if(dir && name.endsWith('/'))name.chop(1);
    if(dir && (name.isEmpty()||name=="."))return {};
    require(!name.isEmpty()&&!name.startsWith('/')&&!name.contains(QChar::Null)&&
            !name.contains(QChar::ReplacementCharacter)&&name.size()<4096&&
            !(name.size()>1&&name[1]==':'),"归档路径无效");
    auto parts=name.split('/');
    require(parts.size()<=128,"归档目录过深");
    for(const auto &s:parts)require(!s.isEmpty()&&s!="."&&s!="..","不安全的路径："+name);
    return name;
}
inline QString publish(const QString &src,const QString &dest){
    QFileInfo info(dest);
    bool directory=QFileInfo(src).isDir();
    QString ext=directory?QString():info.completeSuffix();
    if(!ext.isEmpty())ext.prepend('.');
    for(int n=1;n<=9999;n++){
        QString target=n==1?dest:dest.left(dest.size()-ext.size())+" ("+QString::number(n)+")"+ext;
        auto from=QFile::encodeName(src),to=QFile::encodeName(target);
        // 同一文件系统内原子发布，即使两个任务同时解压也不覆盖现有文件。
        if(syscall(SYS_renameat2,AT_FDCWD,from.constData(),AT_FDCWD,to.constData(),1u)==0)return target;
        if(errno==EINVAL||errno==EOPNOTSUPP||errno==ENOSYS){
            // 部分共享盘没有 RENAME_NOREPLACE。文件用硬链接，目录先独占新建空目录。
            if(!directory){
                if(::link(from.constData(),to.constData())==0)return target;
            }else if(::mkdir(to.constData(),0700)==0){
                if(::rename(from.constData(),to.constData())==0)return target;
                ::rmdir(to.constData());
                throw QString("当前文件系统无法安全移动目录，请改用本地 Linux 目录。");
            }
        }
        if(errno!=EEXIST)throw QString("无法保存结果，请检查目录权限、空间及文件系统支持。");
    }
    throw QString("重名文件过多。");
}
using Zip=unique_ptr<zip_t,decltype(&zip_discard)>;
inline Zip openZip(const QString &file,int flags=ZIP_RDONLY){
    int error=0;
    Zip z(zip_open(QFile::encodeName(file).constData(),flags,&error),zip_discard);
    require(bool(z),"无法打开 ZIP："+file);
    return z;
}
inline QString archiveError(archive *ar){
    const char *error=archive_error_string(ar);
    return error?QString::fromUtf8(error):QString("归档读写失败");
}
using Reader=unique_ptr<archive,decltype(&archive_read_free)>;
inline Reader openOther(const QString &file,const QByteArray &key){
    Reader ar(archive_read_new(),archive_read_free);
    require(bool(ar),"内存不足");
    archive_read_support_format_all(ar.get());archive_read_support_filter_all(ar.get());
    if(!key.isEmpty())archive_read_add_passphrase(ar.get(),key.constData());
    if(archive_read_open_filename(ar.get(),QFile::encodeName(file).constData(),262144)!=ARCHIVE_OK)
        throw archiveError(ar.get());
    return ar;
}
inline Member otherMember(archive_entry *entry){
    auto type=archive_entry_filetype(entry);
    require((type==AE_IFREG||type==AE_IFDIR)&&!archive_entry_hardlink(entry)&&!archive_entry_symlink(entry),"已拒绝链接或特殊文件。");
    auto p=archive_entry_pathname_utf8(entry);
    if(!p)p=archive_entry_pathname(entry);
    require(p&&archive_entry_size(entry)>=0,"文件名或长度异常。");
    return {safeName(QString::fromUtf8(p),type==AE_IFDIR),U(archive_entry_size(entry)),type==AE_IFDIR,archive_entry_is_encrypted(entry)>0};
}
inline List inspect(const QString &file,Task &task){
    task.check();
    List items;
    QSet<QString> seen;
    fengzip::DirectoryBudget budget{1000000,64ull<<20};
    auto add=[&](Member m){
        require(budget.take(m.path.size()),"归档条目过多或路径总长超出限制。");
        require(!seen.contains(m.path),"归档中有重名项目："+m.path);
        seen.insert(m.path);
        items.push_back(std::move(m));
    };
    if(isZip(file)){
        auto z=openZip(file);
        auto n=zip_get_num_entries(z.get(),0);
        require(n>=0&&U(n)<=budget.entries,"ZIP 目录异常或条目过多。");
        for(zip_int64_t i=0;i<n;i++){
            task.check();zip_stat_t st{};
            require(zip_stat_index(z.get(),i,0,&st)==0&&st.name,"ZIP 文件头损坏");
            zip_uint8_t os=0;zip_uint32_t attrs=0;
            require(zip_file_get_external_attributes(z.get(),i,0,&os,&attrs)==0,"ZIP 文件属性无效");
            auto mode=os==ZIP_OPSYS_UNIX?((attrs>>16)&S_IFMT):0;
            require(!mode||mode==S_IFREG||mode==S_IFDIR,"已拒绝 ZIP 链接或特殊文件。");
            auto path=QString::fromUtf8(st.name);
            bool dir=path.endsWith('/')||mode==S_IFDIR;
            require(!dir||st.size==0,"ZIP 目录长度异常");
            add({safeName(path,dir),st.size,dir,st.encryption_method!=ZIP_EM_NONE});
        }
    }else{
        auto ar=openOther(file,task.password);
        archive_entry *entry=nullptr;
        for(;;){
            task.check();int rc=archive_read_next_header(ar.get(),&entry);
            if(rc==ARCHIVE_EOF)break;
            if(rc!=ARCHIVE_OK)throw archiveError(ar.get());
            add(otherMember(entry));
            if(archive_read_data_skip(ar.get())!=ARCHIVE_OK)throw archiveError(ar.get());
        }
    }
    return items;
}
template<class Read> void stream(Task &task,const Member &item,const QString &root,Read read){
    QFile out;
    if(!root.isEmpty()){
        task.checkSpace(root);
        out.setFileName(root+'/'+item.path);
        require(out.open(QIODevice::WriteOnly|QIODevice::NewOnly),"无法新建文件："+item.path);
    }
    QByteArray buf(256*1024,Qt::Uninitialized);
    U count=0;
    for(;;){
        task.check();
        auto n=read(buf.data(),buf.size());
        if(n==0)break;
        require(n>0&&U(n)<=item.size-count,"解压或校验失败，请检查密码和文件："+item.path);
        if(out.isOpen()){
            task.checkSpace(root,U(n));
            require(out.write(buf.constData(),n)==n,"写入失败，请检查剩余空间。");
        }
        count+=n;task.done+=n;
    }
    require(count==item.size,"文件长度不符："+item.path);
    if(out.isOpen())require(out.flush(),"无法保存文件："+item.path);
}
inline void readZip(const QString &file,const List &items,const vector<size_t> &files,const QString &root,Task &task){
    if(files.empty())return;
    // 每个工作线程独占 libzip 句柄，避免共享游标。大目录按条目数量限制内存。
    U cost=1024*1024+items.size()*768;
    for(const auto &m:items)cost+=m.path.size()*4;
    unsigned n=fengzip::workerCount(files.size(),cost,task.threads);
    std::atomic<size_t> next{0};
    std::mutex mutex;std::exception_ptr error;
    auto run=[&](){
        try{
            auto z=openZip(file);
            for(;;){
                task.check();size_t pos=next++;
                if(pos>=files.size())break;
                auto i=files[pos];const Member &m=items[i];
                unique_ptr<zip_file_t,decltype(&zip_fclose)> in(
                    zip_fopen_index_encrypted(z.get(),i,0,m.encrypted?task.password.constData():nullptr),zip_fclose);
                require(bool(in),m.encrypted?"请检查 ZIP 密码。":"无法读取 ZIP 条目："+m.path);
                stream(task,m,root,[&](char *p,int size){return zip_fread(in.get(),p,size);});
                require(zip_fclose(in.release())==0,"ZIP 校验失败："+m.path);
            }
        }catch(...){
            std::lock_guard<std::mutex> lock(mutex);
            if(!error)error=std::current_exception();
            task.stop=true;
        }
    };
    vector<std::thread> pool;pool.reserve(n);
    try{for(unsigned i=0;i<n;i++){pool.emplace_back(run);++task.workers;}}
    catch(...){task.stop=true;for(auto &t:pool)t.join();throw;}
    for(auto &t:pool)t.join();
    if(error)std::rethrow_exception(error);
}
inline QString unpack(const QString &file,const QString &parent,bool test,Task &task,const QSet<QString> &selected={}){
    task.workers=0;task.done=0;task.total=0;task.monitor=false;
    auto items=inspect(file,task);
    vector<size_t> files;QSet<QString> dirs;
    U bytes=0;
    for(size_t i=0;i<items.size();i++){
        const auto &m=items[i];
        if(m.path.isEmpty())continue;
        if(!selected.isEmpty()){
            QString p=m.path;
            while(!selected.contains(p)&&p.contains('/'))p.truncate(p.lastIndexOf('/'));
            if(!selected.contains(p))continue;
        }
        if(m.directory)dirs.insert(m.path);
        else{
            require(m.size<=U(INT64_MAX)-bytes,"解压总长度异常。");bytes+=m.size;
            if(m.path.contains('/'))dirs.insert(m.path.left(m.path.lastIndexOf('/')));
            files.push_back(i);
        }
    }
    task.total=bytes;
    unique_ptr<QTemporaryDir> temp;
    QString root;
    if(!test){
        require(QDir().mkpath(parent),"无法创建目标目录。");
        QStorageInfo disk(parent);
        require(disk.bytesAvailable()<0||bytes<=fengzip::writableBytes(disk.bytesAvailable()),"磁盘空间不足，请清理空间或换一个目录。");
        if(disk.bytesAvailable()>=0){task.space.start(U(disk.bytesAvailable()));task.monitor=true;}
        temp.reset(new QTemporaryDir(parent+"/.panzip-XXXXXX"));
        require(temp->isValid(),"无法创建暂存目录。");root=temp->path();
        for(const auto &dir:dirs){
            task.checkSpace(root);
            require(QDir(root).mkpath(dir),"无法创建目录："+dir);
        }
    }
    if(isZip(file))readZip(file,items,files,root,task);
    else{
        task.workers=1;
        auto ar=openOther(file,task.password);
        size_t pos=0;
        for(size_t i=0;i<items.size();i++){
            task.check();archive_entry *entry=nullptr;
            if(archive_read_next_header(ar.get(),&entry)!=ARCHIVE_OK)throw archiveError(ar.get());
            if(pos<files.size()&&files[pos]==i){
                auto m=otherMember(entry);
                require(m.path==items[i].path&&m.size==items[i].size,"归档内容已变化。");
                stream(task,m,root,[&](char *p,int size){return archive_read_data(ar.get(),p,size);});pos++;
            }else if(archive_read_data_skip(ar.get())!=ARCHIVE_OK)throw archiveError(ar.get());
        }
    }
    task.check();if(test)return {};
    task.checkSpace(root,0,true);
    auto names=QDir(root).entryList(QDir::AllEntries|QDir::Hidden|QDir::System|QDir::NoDotAndDotDot);
    require(!names.empty(),"未找到可提取的项目。");
    if(names.size()==1)return publish(root+'/'+names.first(),parent+'/'+names.first());
    auto dest=publish(root,parent+'/'+stem(file));temp->setAutoRemove(false);return dest;
}
} // namespace fz
