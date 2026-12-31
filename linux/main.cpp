#include "pack.hpp"
#include "list_model.hpp"
#include <QtWidgets>
#include <iostream>
#include <clocale>

using namespace fz;
static QString message(){
    try{throw;}catch(const QString &s){return s;}
    catch(const std::exception &e){return QString::fromLocal8Bit(e.what());}
    catch(...){return "操作失败";}
}
static int cli(QStringList args){
    Task task;bool password=false;
    while(!args.isEmpty()){
        if(args.front().startsWith("--threads=")){
            bool ok=false;task.threads=args.takeFirst().mid(10).toUInt(&ok);
            if(!ok||!task.threads||task.threads>fengzip::maxThreads)return 2;
        }else if(args.front()=="--password-stdin"){password=true;args.takeFirst();}
        else break;
    }
    if(args.size()<2){
        std::cout<<"panzip [--threads=1..64] [--password-stdin] --list FILE | --test FILE | --extract FILE DIR | --pack ARCHIVE FILE...\n";
        return args.contains("--help")?0:2;
    }
    if(password){
        std::string s;std::getline(std::cin,s);
        if(!s.empty()&&s.back()=='\r')s.pop_back();
        require(!s.empty()&&s.find('\0')==std::string::npos,"密码为空或包含非法字符。");
        task.password=QByteArray::fromStdString(s);
    }
    auto op=args.takeFirst(),file=QFileInfo(args.takeFirst()).absoluteFilePath();
    QString output;
    if(op=="--list"&&args.isEmpty()){
        for(const auto &item:inspect(file,task))std::cout<<item.size<<"\t"<<item.path.toStdString()<<"\n";
        return 0;
    }else if(op=="--test"&&args.isEmpty())unpack(file,{},true,task);
    else if(op=="--extract"&&args.size()==1)output=unpack(file,QFileInfo(args.first()).absoluteFilePath(),false,task);
    else if(op=="--pack"&&!args.isEmpty())output=pack(args,file,task);
    else return 2;
    std::cout<<"workers="<<task.workers.load()<<" bytes="<<task.done.load()<<" "<<output.toStdString()<<"\n";
    return 0;
}

class Window final:public QMainWindow {
    QTreeView *tree=new QTreeView;
    ArchiveModel *model=new ArchiveModel(tree);
    QLineEdit *search=new QLineEdit;
    QComboBox *threads=new QComboBox;
    QProgressBar *progress=new QProgressBar;
    QLabel *status=new QLabel("拖入压缩包查看内容，拖入文件或文件夹创建压缩包");
    QAction *cancel=nullptr;
    QList<QAction*> actions;
    QString current,error,result;
    bool busy=false,closing=false;
    ArchiveVersion currentVersion{},pendingVersion{};
    List contents;
    std::shared_ptr<Task> task;
    std::thread worker;
    std::atomic<bool> finished{false};
    QTimer timer;
    std::function<void()> complete;
    void start(const QString &label,const QByteArray &key,std::function<void(Task&)> job,std::function<void()> callback={}){
        if(busy)return;
        task=std::make_shared<Task>();task->threads=threads->currentData().toUInt();task->password=key;
        finished=false;error.clear();result.clear();complete=std::move(callback);
        busy=true;for(auto action:actions)action->setEnabled(false);
        cancel->setEnabled(true);threads->setEnabled(false);
        progress->setRange(0,0);progress->show();status->setText(label);
        worker=std::thread([this,job]{
            try{job(*task);}catch(...){error=message();}
            finished=true;
        });
        timer.start(90);
    }
    void tick(){
        if(!finished){
            U total=task->total.load();
            if(total){progress->setRange(0,1000);progress->setValue(int(1000.0*task->done.load()/total));}
            if(task->workers)status->setText(QString("处理中   %1 线程    %2").arg(task->workers.load()).arg(QLocale().formattedDataSize(task->done.load())));
            return;
        }
        timer.stop();worker.join();
        // 读取线程可能已退出，但界面还没收到这一轮定时器通知。此时取消仍须阻止后续解压。
        bool cancelled=task->stop.load()&&complete&&error.isEmpty();
        task.reset();busy=false;
        for(auto action:actions)action->setEnabled(true);
        cancel->setEnabled(false);threads->setEnabled(true);progress->hide();
        auto callback=std::move(complete);
        if(cancelled||!error.isEmpty())List().swap(contents);
        if(closing){closing=false;close();return;}
        if(cancelled){status->setText("已取消");return;}
        if(!error.isEmpty()){
            status->setText(error=="已取消"?error:"操作未完成");
            if(error!="已取消")QMessageBox::warning(this,"panZip",error.left(1500));
        }else{
            status->setText(result);
            if(callback)callback();
        }
    }
    void readDirectory(const QString &path,Task &t){
        pendingVersion=ArchiveVersion::read(path);
        contents=inspect(path,t);
        pendingVersion.verify(path);
    }
    void open(QString path){
        start("正在读取目录",{},[this,path](Task &t){
            readDirectory(path,t);
            contents.erase(std::remove_if(contents.begin(),contents.end(),[](const Member &m){return m.path.isEmpty();}),contents.end());
        },[this,path]{
            current=path;currentVersion=pendingVersion;
            setWindowTitle(QFileInfo(path).fileName()+" — panZip");
            U sum=0;
            for(const auto &m:contents)sum+=m.size;
            model->replace(std::move(contents));
            search->clear();
            status->setText(QString("%1 项    %2    %3").arg(model->rowCount()).arg(QLocale().formattedDataSize(sum)).arg(path));
        });
    }
    QByteArray ask(bool &ok,bool confirm){
        auto key=QInputDialog::getText(this,"panZip","压缩包密码",QLineEdit::Password,{},&ok);
        if(!ok||key.isEmpty()){ok=false;return {};}
        if(confirm){
            auto again=QInputDialog::getText(this,"加密 ZIP","再次输入密码",QLineEdit::Password,{},&ok);
            if(ok&&again!=key){ok=false;QMessageBox::warning(this,"panZip","两次输入的密码不一致。");}
        }
        return key.toUtf8();
    }
    void extract(QStringList paths,bool testing=false,bool here=false,QSet<QString> selection={}){
        if(paths.isEmpty()){choose();return;}
        QString parent;
        if(!testing&&!here){
            parent=QFileDialog::getExistingDirectory(this,"选择解压位置",QFileInfo(paths.first()).absolutePath());
            if(parent.isEmpty())return;
        }
        if(paths.size()==1&&paths.first()!=current&&isZip(paths.first())){
            // 右键直接解压时，先在后台读取目录，只有加密包需要输入密码。
            start("正在读取目录",{},[this,paths](Task &t){readDirectory(paths.first(),t);},[=]{
                bool secret=needsPassword(contents,selection);
                List().swap(contents);
                extractReady(paths,testing,here,selection,parent,secret,&pendingVersion);
            });
            return;
        }
        extractReady(paths,testing,here,selection,parent,paths.first()==current&&model->encryptedSelection(selection));
    }
    void extractReady(QStringList paths,bool testing,bool here,QSet<QString> selection,QString parent,bool secret,
                      const ArchiveVersion *inspected=nullptr){
        // 在弹出密码对话框前固定本次读取的版本，避免等待期间换包。
        auto listed=inspected?paths.first():current;
        auto version=inspected?*inspected:currentVersion;
        bool ok=true;QByteArray key;
        if(secret||paths.size()>1){
            if(paths.size()==1||QMessageBox::question(this,"批量解压","这些压缩包需要使用同一个密码吗？",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)
                key=ask(ok,false);
        }
        if(!ok)return;
        start(testing?"正在测试":"正在解压",key,[=](Task &t){
            QString last;
            for(auto &p:paths){
                t.check();
                try{last=unpack(p,here?QFileInfo(p).absolutePath():parent,testing,t,selection,p==listed?&version:nullptr);}
                catch(const QString &s){if(s=="已取消")throw;throw QString(QFileInfo(p).fileName()+"\n"+s);}
            }
            result=testing?"完整性测试通过":paths.size()==1?"解压完成    "+last:QString("已解压 %1 个压缩包").arg(paths.size());
        });
    }
    void create(QStringList files,bool secret=false){
        if(files.empty())return;
        auto first=QFileInfo(files.first());
        auto base=files.size()==1?first.fileName():first.dir().dirName();
        QString filter=secret?"加密 ZIP (*.zip)":"ZIP (*.zip);;7Z (*.7z);;TAR (*.tar);;TAR.GZ (*.tar.gz)";
        QString choice;
        auto target=QFileDialog::getSaveFileName(this,"新建压缩包（重名保留两份）",first.absolutePath()+"/"+base,filter,&choice,QFileDialog::DontConfirmOverwrite);
        if(target.isEmpty())return;
        auto ext=choice.section('*',1).section(')',0,0);
        if(!target.endsWith(ext,Qt::CaseInsensitive))target+=ext;
        bool ok=true;auto key=secret?ask(ok,true):QByteArray();
        if(ok)start("正在压缩",key,[=](Task &t){result="压缩完成    "+pack(files,target,t);});
    }
    void choose(){
        auto paths=QFileDialog::getOpenFileNames(this,"打开压缩包");
        if(paths.size()==1)open(paths.first());else if(!paths.empty())extract(paths);
    }
    void closeEvent(QCloseEvent *e) override{
        if(busy){closing=true;task->stop=true;status->setText("正在取消，请稍候…");e->ignore();}
        else e->accept();
    }
    void dragEnterEvent(QDragEnterEvent *e) override{if(!busy&&e->mimeData()->hasUrls())e->acceptProposedAction();}
    void dropEvent(QDropEvent *e) override{
        if(busy)return;
        QStringList files;for(const auto &url:e->mimeData()->urls())if(url.isLocalFile())files<<url.toLocalFile();
        dispatch(files);
    }
public:
    Window(){
        setWindowTitle("panZip");resize(920,560);setMinimumSize(700,380);setAcceptDrops(true);
        auto bar=addToolBar("常用操作");bar->setMovable(false);bar->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        bar->setIconSize(QSize(24,24));
        auto button=[&](QString name,QStyle::StandardPixmap icon,const QKeySequence &key,auto fn){
            auto a=bar->addAction(style()->standardIcon(icon),name);a->setShortcut(key);
            connect(a,&QAction::triggered,this,fn);actions<<a;return a;
        };
        button("打开",QStyle::SP_DialogOpenButton,QKeySequence::Open,[this]{choose();});
        button("解压到",QStyle::SP_DialogSaveButton,QKeySequence("Ctrl+E"),[this]{extract(current.isEmpty()?QStringList():QStringList{current});});
        auto add=button("新建",QStyle::SP_FileDialogNewFolder,QKeySequence::New,[this]{create(QFileDialog::getOpenFileNames(this,"选择文件"));});
        auto menu=new QMenu(this);
        menu->addAction("压缩文件…",this,[this]{create(QFileDialog::getOpenFileNames(this,"选择文件"));});
        menu->addAction("压缩文件夹…",this,[this]{auto d=QFileDialog::getExistingDirectory(this,"选择文件夹");if(!d.isEmpty())create({d});});
        menu->addAction("加密 ZIP 文件…",this,[this]{create(QFileDialog::getOpenFileNames(this,"选择文件"),true);});
        menu->addAction("加密 ZIP 文件夹…",this,[this]{auto d=QFileDialog::getExistingDirectory(this,"选择文件夹");if(!d.isEmpty())create({d},true);});
        add->setMenu(menu);static_cast<QToolButton*>(bar->widgetForAction(add))->setPopupMode(QToolButton::MenuButtonPopup);
        button("测试",QStyle::SP_DialogApplyButton,QKeySequence("F5"),[this]{if(!current.isEmpty())extract({current},true);});
        button("批量解压",QStyle::SP_DirOpenIcon,{},[this]{auto files=QFileDialog::getOpenFileNames(this,"批量解压");if(!files.empty())extract(files);});
        cancel=bar->addAction(style()->standardIcon(QStyle::SP_DialogCancelButton),"取消");cancel->setEnabled(false);
        connect(cancel,&QAction::triggered,this,[this]{if(task)task->stop=true;});
        auto spacer=new QWidget;spacer->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);bar->addWidget(spacer);
        threads->addItem("自动线程",0);for(int n:{1,2,4,8,16,24,32,48,64})threads->addItem(QString("%1 线程").arg(n),n);
        bar->addWidget(threads);search->setPlaceholderText("搜索包内文件");search->setClearButtonEnabled(true);search->setMaximumWidth(220);bar->addWidget(search);
        tree->setModel(model);tree->setRootIsDecorated(false);tree->setUniformRowHeights(true);
        tree->setSelectionMode(QAbstractItemView::ExtendedSelection);tree->header()->setStretchLastSection(false);
        tree->header()->setSectionResizeMode(0,QHeaderView::Stretch);tree->setColumnWidth(1,140);
        auto selected=new QAction("解压选中项…",tree);actions<<selected;tree->addAction(selected);tree->setContextMenuPolicy(Qt::ActionsContextMenu);
        connect(selected,&QAction::triggered,this,[this]{
            QSet<QString> names;for(const auto &row:tree->selectionModel()->selectedRows())names.insert(row.data().toString());
            if(!names.empty())extract({current},false,false,names);
        });
        setCentralWidget(tree);status->setTextFormat(Qt::PlainText);status->setMinimumWidth(0);
        statusBar()->addWidget(status,1);statusBar()->addPermanentWidget(progress);progress->hide();
        connect(search,&QLineEdit::textChanged,this,[this](const QString &text){
            model->filter(text,*tree->selectionModel());
        });
        connect(&timer,&QTimer::timeout,this,[this]{tick();});
    }
    ~Window(){if(worker.joinable()){task->stop=true;worker.join();}}
    void dispatch(QStringList paths){
        if(paths.empty())return;
        if(paths.front()=="--add"){paths.removeFirst();create(paths);}
        else if(paths.front()=="--here"){paths.removeFirst();if(!paths.isEmpty())extract(paths,false,true);}
        else if(!std::all_of(paths.begin(),paths.end(),isArchive))create(paths);
        else if(paths.size()==1)open(paths.front());
        else extract(paths);
    }
};
int main(int argc,char **argv){
    std::setlocale(LC_ALL,"");
    QTextCodec::setCodecForLocale(QTextCodec::codecForName("UTF-8"));
    try{
        if(argc>1&&QByteArray(argv[1]).startsWith("--")&&QByteArray(argv[1])!="--add"&&QByteArray(argv[1])!="--here"&&QByteArray(argv[1])!="--ui-test"){
            QCoreApplication app(argc,argv);return cli(app.arguments().mid(1));
        }
        QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
        QApplication app(argc,argv);app.setApplicationName("panZip");app.setWindowIcon(QIcon::fromTheme("panzip"));
        Window w;w.show();
        auto args=app.arguments().mid(1);
        if(args==QStringList{"--ui-test"}){
            app.processEvents();return w.findChild<QTreeView*>()&&w.findChild<QComboBox*>()->count()==10?0:1;
        }
        QTimer::singleShot(0,&w,[&]{w.dispatch(args);});
        return app.exec();
    }catch(...){std::cerr<<message().toStdString()<<'\n';return 1;}
}
