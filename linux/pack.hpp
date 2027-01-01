#pragma once
#include "archive.hpp"

namespace fz {
struct Input {QString file,name;bool dir;U size;};
inline void zipPack(const vector<Input>& inputs,const QString &target,Task &task){
    auto z=openZip(target,ZIP_CREATE|ZIP_EXCL);
    for(const auto &item:inputs){
        task.check();auto name=item.name.toUtf8();
        if(item.dir){
            require(zip_dir_add(z.get(),name.constData(),ZIP_FL_ENC_UTF_8)>=0,panText::duplicateDir()+item.name);
            continue;
        }
        auto src=zip_source_file(z.get(),QFile::encodeName(item.file).constData(),0,0);
        require(src,panText::read()+item.file);
        auto i=zip_file_add(z.get(),name.constData(),src,ZIP_FL_ENC_UTF_8);
        if(i<0){zip_source_free(src);throw QString(panText::add()+item.name);}
        if(!task.password.isEmpty())require(zip_file_set_encryption(z.get(),i,ZIP_EM_AES_256,task.password.constData())==0,panText::aes());
    }
    zip_register_progress_callback_with_state(z.get(),0.01,[](zip_t*,double ratio,void *ctx){
        auto &t=*static_cast<Task*>(ctx);t.done=U(t.total.load()*ratio);
    },nullptr,&task);
#if LIBZIP_VERSION_MAJOR > 1 || LIBZIP_VERSION_MINOR >= 6
    zip_register_cancel_callback_with_state(z.get(),[](zip_t*,void *ctx)->int{
        return static_cast<Task*>(ctx)->stop.load();
    },nullptr,&task);
#endif
    if(zip_close(z.get())<0){task.check();throw QString::fromUtf8(zip_strerror(z.get()));}
    z.release();
}
inline void otherPack(const vector<Input>& inputs,const QString &target,bool seven,bool gzip,Task &task){
    unique_ptr<archive,decltype(&archive_write_free)> ar(archive_write_new(),archive_write_free);
    require(bool(ar),panText::memory());
    auto ok=[&](int rc){if(rc!=ARCHIVE_OK)throw archiveError(ar.get());};
    if(seven)ok(archive_write_set_format_7zip(ar.get()));
    else{
        ok(archive_write_set_format_pax_restricted(ar.get()));
        if(gzip)ok(archive_write_add_filter_gzip(ar.get()));
    }
    ok(archive_write_open_filename(ar.get(),QFile::encodeName(target).constData()));
    QByteArray buf(256*1024,Qt::Uninitialized);
    for(const auto &item:inputs){
        task.check();
        unique_ptr<archive_entry,decltype(&archive_entry_free)> e(archive_entry_new(),archive_entry_free);
        require(bool(e),panText::memory());
        archive_entry_copy_pathname(e.get(),item.name.toUtf8().constData());
        archive_entry_set_filetype(e.get(),item.dir?AE_IFDIR:AE_IFREG);
        archive_entry_set_perm(e.get(),item.dir?0755:0644);
        archive_entry_set_mtime(e.get(),QFileInfo(item.file).lastModified().toSecsSinceEpoch(),0);
        archive_entry_set_size(e.get(),item.size);
        ok(archive_write_header(ar.get(),e.get()));
        if(item.dir)continue;
        QFile src(item.file);require(src.open(QIODevice::ReadOnly),panText::unreadable()+item.file);
        for(U left=item.size;left;){
            task.check();
            auto n=src.read(buf.data(),std::min<U>(left,buf.size()));
            require(n>0&&archive_write_data(ar.get(),buf.constData(),n)==n,panText::compress()+item.name);
            left-=n;task.done+=n;
        }
        ok(archive_write_finish_entry(ar.get()));
    }
    ok(archive_write_close(ar.get()));
}
inline QString pack(const QStringList &paths,const QString &target,Task &task){
    bool zip=isZip(target),seven=target.endsWith(".7z",Qt::CaseInsensitive);
    bool gzip=target.endsWith(".tar.gz",Qt::CaseInsensitive)||target.endsWith(".tgz",Qt::CaseInsensitive);
    require(zip||seven||gzip||target.endsWith(".tar",Qt::CaseInsensitive),panText::format());
    require(zip||task.password.isEmpty(),panText::zipOnly());
    QDir parent=QFileInfo(target).absoluteDir();
    require(!paths.empty()&&parent.exists(),panText::invalidTarget());
    task.done=0;task.total=0;task.workers=1;
    vector<Input> inputs;QSet<QString> names;
    auto add=[&](const QFileInfo &info,const QString &name){
        task.check();
        require(!info.isSymLink()&&(info.isFile()||info.isDir())&&info.isReadable(),panText::unsupported()+info.filePath());
        require(!name.contains('\\')&&safeName(name,info.isDir())==name&&!names.contains(name),panText::conflict()+name);
        names.insert(name);
        U size=info.isDir()?0:info.size();task.total+=size;
        inputs.push_back({info.absoluteFilePath(),name,info.isDir(),size});
    };
    for(const auto &path:paths){
        QFileInfo info(QFileInfo(path).absoluteFilePath());
        auto base=info.fileName();
        require(!base.isEmpty(),panText::root());
        add(info,base);
        if(!info.isDir())continue;
        auto from=info.canonicalFilePath(),to=parent.canonicalPath();
        require(!from.isEmpty()&&from!=to&&!to.startsWith(from+'/'),panText::outside());
        QDirIterator it(info.absoluteFilePath(),QDir::NoDotAndDotDot|QDir::AllEntries|QDir::Hidden|QDir::System,QDirIterator::Subdirectories);
        while(it.hasNext()){
            it.next();add(it.fileInfo(),base+'/'+QDir(info.absoluteFilePath()).relativeFilePath(it.filePath()));
        }
    }
    QTemporaryDir temp(parent.filePath(".panzip-XXXXXX"));
    require(temp.isValid(),panText::temp());
    auto tmp=temp.filePath("payload");
    if(zip)zipPack(inputs,tmp,task);else otherPack(inputs,tmp,seven,gzip,task);
    return publish(tmp,target,task);
}
} // namespace fz
