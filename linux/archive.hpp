#pragma once
#include "locale.hpp"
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
            if(available<0)throw QString::fromUtf8(panText::spaceRead());
            return U(available);
        },false,force))throw QString::fromUtf8(panText::spaceStop());
    }
    void check() const { if(stop) throw QString::fromUtf8(panText::canceled()); }
};
inline void require(bool ok,const QString &message){ if(!ok)throw message; }
// 目录检查会对每个条目执行多次。成功时无需把每条错误提示都转换成 QString。
inline void require(bool ok,const char *message){ if(!ok)throw QString::fromUtf8(message); }
struct Member { QString path; U size; bool directory; bool encrypted; };
using List = vector<Member>;
// 用户选好文件再选择解压目录时，原包有可能已被另一个程序替换。
struct ArchiveVersion {
    dev_t device;
    ino_t inode;
    off_t size;
    timespec modified;
    static ArchiveVersion read(const QString &path){
        struct stat st{};
        require(::stat(QFile::encodeName(path).constData(),&st)==0,panText::statFailed());
        return {st.st_dev,st.st_ino,st.st_size,st.st_mtim};
    }
    void verify(const QString &path)const{
        auto now=read(path);
        require(device==now.device&&inode==now.inode&&size==now.size&&
                modified.tv_sec==now.modified.tv_sec&&modified.tv_nsec==now.modified.tv_nsec,
                panText::changed());
    }
};
inline bool selectedParent(QString path,const QSet<QString> &selected){
    for(int pos=path.lastIndexOf('/');pos>0;pos=path.lastIndexOf('/')){
        path.truncate(pos);
        if(selected.contains(path))return true;
    }
    return false;
}
inline bool needsPassword(const List &entries,const QSet<QString> &selection={}){
    return std::any_of(entries.begin(),entries.end(),[&](const Member &m){
        return m.encrypted&&!m.directory&&(selection.isEmpty()||selection.contains(m.path)||selectedParent(m.path,selection));
    });
}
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
    while(name.startsWith(QLatin1String("./")))name.remove(0,2);
    if(dir && name.endsWith('/'))name.chop(1);
    if(dir && (name.isEmpty()||name=="."))return {};
    require(!name.isEmpty()&&!name.startsWith('/')&&!name.contains(QChar::Null)&&
            !name.contains(QChar::ReplacementCharacter)&&name.size()<4096&&
            !(name.size()>1&&name[1]==':'),panText::badPath());
    auto parts=name.splitRef('/');
    require(parts.size()<=128,panText::depth());
    for(const auto &s:parts)
        if(s.isEmpty()||s==QLatin1String(".")||s==QLatin1String(".."))throw QString(panText::unsafe()+name);
    return name;
}
inline QString publish(const QString &src,const QString &dest,const Task &task){
    bool directory=QFileInfo(src).isDir();
    // 开头的点属于隐藏文件名。重名时仍保留它，并保留 .tar.gz 等复合扩展名。
    auto name=QFileInfo(dest).fileName();
    int dot=name.indexOf('.',1);
    QString ext=directory||dot<0||dot==name.size()-1?QString():name.mid(dot);
    for(int n=1;n<=9999;n++){
        task.check();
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
                throw QString(panText::move());
            }
        }
        if(errno!=EEXIST)throw QString(panText::saveFailed());
    }
    throw QString(panText::duplicates());
}
using Zip=unique_ptr<zip_t,decltype(&zip_discard)>;
inline Zip openZip(const QString &file,int flags=ZIP_RDONLY){
    int error=0;
    Zip z(zip_open(QFile::encodeName(file).constData(),flags,&error),zip_discard);
    require(bool(z),panText::zipOpen()+file);
    return z;
}
inline QString archiveError(archive *ar){
    const char *error=archive_error_string(ar);
    return error?QString::fromUtf8(error):QString(panText::io());
}
using Reader=unique_ptr<archive,decltype(&archive_read_free)>;
inline Reader openOther(const QString &file,const QByteArray &key){
    Reader ar(archive_read_new(),archive_read_free);
    require(bool(ar),panText::memory());
    archive_read_support_format_all(ar.get());archive_read_support_filter_all(ar.get());
    if(!key.isEmpty())archive_read_add_passphrase(ar.get(),key.constData());
    if(archive_read_open_filename(ar.get(),QFile::encodeName(file).constData(),262144)!=ARCHIVE_OK)
        throw archiveError(ar.get());
    return ar;
}
inline Member otherMember(archive_entry *entry){
    auto type=archive_entry_filetype(entry);
    require((type==AE_IFREG||type==AE_IFDIR)&&!archive_entry_hardlink(entry)&&!archive_entry_symlink(entry),panText::link());
    auto p=archive_entry_pathname_utf8(entry);
    if(!p)p=archive_entry_pathname(entry);
    require(p&&archive_entry_size(entry)>=0,panText::badName());
    return {safeName(QString::fromUtf8(p),type==AE_IFDIR),U(archive_entry_size(entry)),type==AE_IFDIR,archive_entry_is_encrypted(entry)>0};
}
inline List inspect(const QString &file,Task &task,Zip *reuse=nullptr){
    task.check();
    List items;
    QSet<QString> seen;
    fengzip::DirectoryBudget budget{1000000,64ull<<20};
    auto add=[&](Member m){
        require(budget.take(m.path.size()),panText::limit());
        auto before=seen.size();
        seen.insert(m.path);
        if(seen.size()==before)throw QString(panText::duplicate()+m.path);
        items.push_back(std::move(m));
    };
    if(isZip(file)){
        auto z=openZip(file);
        auto n=zip_get_num_entries(z.get(),0);
        require(n>=0&&U(n)<=budget.entries,panText::zipDirectory());
        items.reserve(size_t(n));seen.reserve(int(n));
        for(zip_int64_t i=0;i<n;i++){
            task.check();zip_stat_t st{};
            require(zip_stat_index(z.get(),i,0,&st)==0&&st.name,panText::zipHeader());
            zip_uint8_t os=0;zip_uint32_t attrs=0;
            require(zip_file_get_external_attributes(z.get(),i,0,&os,&attrs)==0,panText::zipAttributes());
            auto mode=os==ZIP_OPSYS_UNIX?((attrs>>16)&S_IFMT):0;
            require(!mode||mode==S_IFREG||mode==S_IFDIR,panText::zipLink());
            auto path=QString::fromUtf8(st.name);
            bool dir=path.endsWith('/')||mode==S_IFDIR;
            require(!dir||st.size==0,panText::zipLength());
            add({safeName(std::move(path),dir),st.size,dir,st.encryption_method!=ZIP_EM_NONE});
        }
        // 目录检查完毕后把同一个句柄交给第一个工作线程，不再重读一遍中央目录。
        if(reuse)*reuse=std::move(z);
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
template<class Read> void stream(Task &task,const Member &item,const QString &root,QByteArray &buf,Read read){
    QFile out;
    if(!root.isEmpty()){
        task.checkSpace(root);
        out.setFileName(root+'/'+item.path);
        if(!out.open(QIODevice::WriteOnly|QIODevice::NewOnly))throw QString(panText::createFile()+item.path);
    }
    U count=0;
    for(;;){
        task.check();
        auto n=read(buf.data(),buf.size());
        if(n==0)break;
        if(n<0||U(n)>item.size-count)throw QString(panText::verify()+item.path);
        if(out.isOpen()){
            task.checkSpace(root,U(n));
            require(out.write(buf.constData(),n)==n,panText::write());
        }
        count+=n;task.done+=n;
    }
    if(count!=item.size)throw QString(panText::size()+item.path);
    if(out.isOpen()&&!out.flush())throw QString(panText::saveFile()+item.path);
}
inline void readZip(const QString &file,const List &items,const vector<size_t> &files,const QString &root,Task &task,Zip first){
    if(files.empty())return;
    // 每个工作线程独占 libzip 句柄，避免共享游标。大目录按条目数量限制内存。
    U cost=1024*1024+items.size()*768;
    for(const auto &m:items)cost+=m.path.size()*4;
    unsigned n=fengzip::workerCount(files.size(),cost,task.threads);
    // 自动模式下，普通小文件少开几个 ZIP 句柄。加密文件每项都要解密，仍按原预算并行。
    if(!task.threads&&task.total.load()<=U(files.size())*4096&&
       std::none_of(files.begin(),files.end(),[&](size_t i){return items[i].encrypted;}))
        n=std::min(n,root.isEmpty()?2u:4u);
    std::atomic<size_t> next{0};
    std::mutex mutex;std::exception_ptr error;
    auto run=[&](unsigned worker){
        try{
            auto z=worker==0?std::move(first):openZip(file);
            QByteArray buf(256*1024,Qt::Uninitialized);
            for(;;){
                task.check();size_t pos=next++;
                if(pos>=files.size())break;
                auto i=files[pos];const Member &m=items[i];
                unique_ptr<zip_file_t,decltype(&zip_fclose)> in(
                    zip_fopen_index_encrypted(z.get(),i,0,m.encrypted?task.password.constData():nullptr),zip_fclose);
                if(!in)throw (m.encrypted?QString(panText::zipKey()):panText::zipRead()+m.path);
                stream(task,m,root,buf,[&](char *p,int size){return zip_fread(in.get(),p,size);});
                if(zip_fclose(in.release())!=0)throw QString(panText::zipVerify()+m.path);
            }
        }catch(...){
            std::lock_guard<std::mutex> lock(mutex);
            if(!error)error=std::current_exception();
            task.stop=true;
        }
    };
    vector<std::thread> pool;pool.reserve(n);
    try{for(unsigned i=0;i<n;i++){pool.emplace_back(run,i);++task.workers;}}
    catch(...){task.stop=true;for(auto &t:pool)t.join();throw;}
    for(auto &t:pool)t.join();
    if(error)std::rethrow_exception(error);
}
inline QString unpack(const QString &file,const QString &parent,bool test,Task &task,
                      const QSet<QString> &selected={},const ArchiveVersion *expected=nullptr){
    task.workers=0;task.done=0;task.total=0;task.monitor=false;
    task.check();
    auto version=expected?*expected:ArchiveVersion::read(file);
    if(expected)version.verify(file);
    Zip first(nullptr,zip_discard);
    auto items=inspect(file,task,&first);
    vector<size_t> files;QSet<QString> dirs;
    U bytes=0;int matched=0;
    for(size_t i=0;i<items.size();i++){
        task.check();
        const auto &m=items[i];
        if(m.path.isEmpty())continue;
        if(!selected.isEmpty()){
            if(selected.contains(m.path))++matched;
            else if(!selectedParent(m.path,selected))continue;
        }
        if(m.directory)dirs.insert(m.path);
        else{
            require(m.size<=U(INT64_MAX)-bytes,panText::total());bytes+=m.size;
            if(m.path.contains('/'))dirs.insert(m.path.left(m.path.lastIndexOf('/')));
            files.push_back(i);
        }
    }
    // inspect 已检查重名。所有显式选中项都应在新目录中出现，不能悄悄提取其中一部分。
    require(matched==selected.size(),panText::selection());
    task.total=bytes;
    unique_ptr<QTemporaryDir> temp;
    QString root;
    if(!test){
        require(QDir().mkpath(parent),panText::target());
        QStorageInfo disk(parent);
        require(disk.bytesAvailable()<0||bytes<=fengzip::writableBytes(disk.bytesAvailable()),panText::space());
        if(disk.bytesAvailable()>=0){task.space.start(U(disk.bytesAvailable()));task.monitor=true;}
        temp.reset(new QTemporaryDir(parent+"/.panzip-XXXXXX"));
        require(temp->isValid(),panText::temp());root=temp->path();
        for(const auto &dir:dirs){
            task.check();task.checkSpace(root);
            require(QDir(root).mkpath(dir),panText::mkdir()+dir);
        }
    }
    if(first)readZip(file,items,files,root,task,std::move(first));
    else{
        task.workers=1;
        QByteArray buf(256*1024,Qt::Uninitialized);
        auto ar=openOther(file,task.password);
        size_t pos=0;
        for(size_t i=0;i<items.size();i++){
            task.check();archive_entry *entry=nullptr;
            if(archive_read_next_header(ar.get(),&entry)!=ARCHIVE_OK)throw archiveError(ar.get());
            if(pos<files.size()&&files[pos]==i){
                auto m=otherMember(entry);
                require(m.path==items[i].path&&m.size==items[i].size,panText::contents());
                stream(task,m,root,buf,[&](char *p,int size){return archive_read_data(ar.get(),p,size);});pos++;
            }else if(archive_read_data_skip(ar.get())!=ARCHIVE_OK)throw archiveError(ar.get());
        }
    }
    task.check();
    if(test){version.verify(file);return {};}
    task.checkSpace(root,0,true);
    // 只需区分一个或多个顶层项目，无需读完并排序整个目录。移出暂存区前再核对来源和取消状态。
    QString single;
    {
        QDirIterator it(root,QDir::AllEntries|QDir::Hidden|QDir::System|QDir::NoDotAndDotDot);
        require(it.hasNext(),panText::empty());
        it.next();
        if(!it.hasNext())single=it.fileName();
    }
    version.verify(file);
    if(!single.isEmpty())return publish(root+'/'+single,parent+'/'+single,task);
    auto dest=publish(root,parent+'/'+stem(file),task);temp->setAutoRemove(false);return dest;
}
} // namespace fz
