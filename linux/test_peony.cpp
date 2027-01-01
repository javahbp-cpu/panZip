#include <menu-plugin-iface.h>
#include <QApplication>
#include <QDebug>
#include <QTemporaryDir>
#include "locale.hpp"

int main(int argc,char **argv){
    QApplication app(argc,argv);
    if(argc!=3)return 2;
    QTemporaryDir root;
    if(!root.isValid())return 1;
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,root.path());
    QString code=argv[2];
    if(!panText::save(code))return 1;
    QPluginLoader loader(argv[1]);
    using Menu=Peony::MenuPluginInterface;
    auto plugin=qobject_cast<Menu*>(loader.instance());
    if(!plugin){qWarning()<<loader.errorString();return 1;}
    auto count=[&](QStringList files){
        auto actions=plugin->menuActions(Menu::DirectoryView,"file:///tmp",files);
        qDeleteAll(actions);
        return actions.size();
    };
    QString zip="file:///tmp/a%20b.zip";
    auto menu=plugin->menuActions(Menu::DirectoryView,"file:///tmp",{zip});
    QString title=code=="en"?"Open with panZip":code=="zh-TW"?"使用 panZip 開啟":"用 panZip 打开";
    bool translated=!menu.isEmpty()&&menu.front()->text()==title;
    qDeleteAll(menu);
    if(!translated)return 1;
    if(count({zip})!=3||count({zip,"file:///tmp/b.7z"})!=2||
       count({"file:///tmp/doc.txt"})!=1||count({"smb://server/a.zip"})!=0)return 1;
    plugin->setEnable(false);
    if(count({zip})!=0||!loader.unload())return 1;
    return 0;
}
