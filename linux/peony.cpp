#include "locale.hpp"
#include <menu-plugin-iface.h>
#include <QProcess>
#include <QFileInfo>
#include <QUrl>

class panZipMenu final:public QObject,public Peony::MenuPluginInterface {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID MenuPluginInterface_iid)
    Q_INTERFACES(Peony::MenuPluginInterface)
    bool enabled=true;
public:
    PluginType pluginType() override{return Peony::PluginInterface::MenuPlugin;}
    const QString name() override{return "panZip";}
    const QString description() override{return panText::description();}
    const QIcon icon() override{return QIcon::fromTheme("panzip");}
    void setEnable(bool flag) override{enabled=flag;}
    bool isEnable() override{return enabled;}
    QString testPlugin() override{return name();}
    QList<QAction*> menuActions(Types types,const QString &,const QStringList &uris) override{
        if(!enabled||uris.empty()||(!types.testFlag(DirectoryView)&&!types.testFlag(DesktopWindow)))return {};
        QStringList paths;
        bool archives=true;
        const QStringList formats={"zip","7z","tar","rar","gz","bz2","tgz","xz","iso","cab","zst","jar","apk"};
        for(const auto &uri:uris){
            auto u=QUrl(uri);
            if(!u.isLocalFile())return {};
            auto path=u.toLocalFile();
            if(!QFileInfo(path).isAbsolute())return {};
            paths<<path;
            archives=archives&&formats.contains(QFileInfo(path).suffix().toLower());
        }
        QList<QAction*> result;
        auto add=[&](QString title,QString option){
            auto action=new QAction(icon(),title,nullptr);
            connect(action,&QAction::triggered,action,[paths,option]{
                QStringList args=paths;
                if(!option.isEmpty())args.prepend(option);
                QProcess::startDetached("/usr/bin/panzip",args);
            });
            result<<action;
        };
        if(archives&&paths.size()==1)add(panText::openWith(),{});
        if(archives)add(panText::here(),"--here");
        add(panText::addTo(),"--add");
        return result;
    }
};
#include "peony.moc"
