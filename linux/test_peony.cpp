#include <menu-plugin-iface.h>
#include <QApplication>
#include <QDebug>

int main(int argc,char **argv){
    QApplication app(argc,argv);
    if(argc!=2)return 2;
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
    if(count({zip})!=3||count({zip,"file:///tmp/b.7z"})!=2||
       count({"file:///tmp/doc.txt"})!=1||count({"smb://server/a.zip"})!=0)return 1;
    plugin->setEnable(false);
    if(count({zip})!=0||!loader.unload())return 1;
    return 0;
}
