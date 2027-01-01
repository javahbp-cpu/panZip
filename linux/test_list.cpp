#define main panZipApplicationMain
#include "main.cpp"
#undef main

using namespace fz;
static void testRightClick(const QString &zip,const QString &dest,const QString &mixed){
    Window window;
    QAction *cancel=nullptr;
    for(auto *action:window.findChildren<QAction*>())if(action->text()==panText::cancel())cancel=action;
    require(cancel,"cancel action");
    int prompts=0;
    bool replace=false,swapped=false;
    QString warning;
    QTimer dialogs;
    QObject::connect(&dialogs,&QTimer::timeout,[&]{
        auto *active=QApplication::activeModalWidget();
        if(auto *ask=qobject_cast<QInputDialog*>(active)){
            ++prompts;
            if(replace){
                auto copy=mixed+".copy";
                swapped=QFile::copy(mixed,copy)&&QFile::remove(mixed)&&QFile::rename(copy,mixed);
            }
            ask->setTextValue("sample");ask->accept();
        }else if(auto *box=qobject_cast<QMessageBox*>(active)){
            warning=box->text();box->accept();
        }
    });
    dialogs.start(10);
    auto wait=[&]{
        QElapsedTimer elapsed;elapsed.start();
        while(cancel->isEnabled()&&elapsed.elapsed()<10000){
            QCoreApplication::processEvents();
            QThread::msleep(1);
        }
        require(!cancel->isEnabled(),"right-click task timeout");
    };
    for(int step=0;step<3;++step){
        window.show();
        window.dispatch({"--here",zip});
        require(cancel->isEnabled(),"directory job started");
        // 故意延后事件处理，覆盖后台读取已完成、尚未执行界面回调的间隙。
        QThread::msleep(150);
        if(step==0)cancel->trigger();
        if(step==1)window.close();
        wait();
        require(warning.isEmpty()&&!prompts&&QFile::exists(dest)==(step==2),"cancel or retry right-click extraction");
        require(window.isVisible()==(step!=1),"close waits for worker and exits, cancel leaves window open");
    }
    auto output=QFileInfo(mixed).dir().filePath(stem(mixed));
    replace=true;
    window.dispatch({"--here",mixed});wait();
    require(prompts==1&&swapped&&warning.contains(panText::changed())&&!QFile::exists(output),
            "reject replacement during password dialog");
    replace=false;warning.clear();
    window.dispatch({"--here",mixed});wait();
    require(prompts==2&&warning.isEmpty()&&QFile::exists(output+"/B.TXT"),"retry with the new archive");
}
int main(int argc,char **argv){
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    try{
        QTemporaryDir root;
        require(root.isValid(),"temporary directory");
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,root.path());
        auto code=argc==2?QString(argv[1]):QString("zh-CN");
        require(panText::save(code)&&panText::preference()==code,"language preference");
        QString expected=code=="en"?"Open":code=="zh-TW"?"開啟":"打开";
        require(expected==panText::open(),"translated action");
        require(panText::resolve("auto",QLocale("zh_HK"))==panText::Traditional&&
                panText::resolve("auto",QLocale("zh_CN"))==panText::Simplified&&
                panText::resolve("auto",QLocale("fr_FR"))==panText::English,"system language");
        QStringList paths;
        for(QString name:{"a.txt","B.TXT","中文[1].txt","data.bin"}){
            QFile file(root.filePath(name));
            require(file.open(QIODevice::WriteOnly)&&file.write(name.toUtf8())>0,"fixture");
            paths<<file.fileName();
        }
        Task task;
        auto zip=pack(paths,root.filePath("list.zip"),task);
        Task stopped;stopped.stop=true;
        auto cancelled=root.filePath("cancelled.zip");
        bool aborted=false;
        try{publish(zip,cancelled,stopped);}
        catch(const QString &e){aborted=e==panText::canceled();}
        require(aborted&&QFile::exists(zip)&&!QFile::exists(cancelled),"cancel before publishing a result");
        ArchiveModel model;
        QTreeView tree;
        tree.setModel(&model);
        auto &selection=*tree.selectionModel();
        model.replace(inspect(zip,task));
        auto search=[&](const QString &term,int rows){
            model.filter(term,selection);
            require(model.rowCount()==rows,"row count "+term);
        };
        auto select=[&](int i){selection.select(model.index(i,0),QItemSelectionModel::Select|QItemSelectionModel::Rows);};
        select(1);select(2);select(3);
        search(".t",3);search(".TxT",3);
        require(selection.selectedRows().size()==2,"retain visible selections");
        search("[1]",1);search("[1].tx",1);search("[",1);search("",4);
        QSet<QString> names;
        for(const auto &row:selection.selectedRows())names.insert(row.data().toString());
        require(names==QSet<QString>{"中文[1].txt"},"filtered selection");
        auto out=root.filePath("out");
        unpack(zip,out,false,task,names);
        require(QDir(out).entryList(QDir::Files)==QStringList{"中文[1].txt"},"extract selected only");
        search("absent",0);search("B",2);
        require(!selection.hasSelection(),"no stale selection");
        model.replace({{"folder",0,true,false},{"new",3,false,true}});
        require(model.rowCount()==2&&model.index(0,1).data().toString().isEmpty()&&
                model.index(1,2).data().toString()==panText::encrypted(),"reset and display roles");
        QString prefix(300,'x');
        model.replace({{prefix+"甲.txt",4,false,false},{prefix+"乙.txt",5,false,false}});
        search(prefix,2);search(prefix+"乙.TXT",1);select(0);
        search(prefix,2);search("",2);
        require(selection.isRowSelected(1,{}),"selection after long search and backspace");
        auto absent=root.filePath("stale");
        bool rejected=false;
        try{unpack(zip,absent,false,task,{"a.txt","gone.txt"});}
        catch(const QString &){rejected=true;}
        require(rejected&&!QFile::exists(absent),"no partial extraction after a selected entry disappears");
        const auto opened=ArchiveVersion::read(zip);
        auto replacement=root.filePath("replacement.zip");
        require(QFile::copy(zip,replacement)&&QFile::remove(zip)&&QFile::rename(replacement,zip),"replace archive");
        rejected=false;
        try{unpack(zip,absent,false,task,{"a.txt"},&opened);}
        catch(const QString &){rejected=true;}
        require(rejected&&!QFile::exists(absent),"same-name replacement requires a new listing");

        auto mixed=openZip(zip,0);
        auto encrypted=zip_name_locate(mixed.get(),"B.TXT",0);
        require(encrypted>=0&&zip_file_set_encryption(mixed.get(),encrypted,ZIP_EM_AES_256,"sample")==0,"mixed ZIP");
        require(zip_close(mixed.get())==0,"close mixed ZIP");mixed.release();
        model.replace(inspect(zip,task));
        require(model.encryptedSelection({})&&model.encryptedSelection({"B.TXT"})&&
                !model.encryptedSelection({"a.txt"}),"prompt only for selected encrypted files");
        auto plain=unpack(zip,root.filePath("plain"),false,task,{"a.txt"});
        require(QFileInfo(plain).fileName()=="a.txt","read ordinary file without password");
        model.replace({{"folder",0,true,false},{"folder/sub/file",3,false,true},{"other",0,true,false}});
        require(model.encryptedSelection({"folder"})&&!model.encryptedSelection({"other"}),"encrypted descendant");

        auto single=pack({paths.front()},root.filePath("right-click.zip"),task);
        require(QFile::remove(paths.front()),"remove source file");
        testRightClick(single,paths.front(),zip);
        Window window;
        auto menu=window.menuBar()->actions().first()->menu();
        require(menu&&menu->actions().size()==4,"language menu");
        auto next=code=="en"?"zh-TW":"en";
        bool switched=false;
        for(auto action:menu->actions()){
            require(action->isChecked()==(action->data()==code),"saved language selection");
            if(action->data()==next){
                QTimer::singleShot(0,[]{
                    if(auto box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))box->accept();
                });
                action->trigger();
                switched=action->isChecked();
                break;
            }
        }
        require(switched&&panText::preference()==next&&expected==panText::open(),"switch on restart");
        std::cout<<"List filtering, selection, cancellation, mixed ZIP and replacement PASS\n";
    }catch(const QString &s){std::cerr<<s.toStdString()<<'\n';return 1;}
}
