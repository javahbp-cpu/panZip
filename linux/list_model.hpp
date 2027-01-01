#pragma once
#include "archive.hpp"
#include <QAbstractTableModel>
#include <QItemSelectionModel>
#include <QStringMatcher>

namespace fz {
// 直接读取后台生成的目录，仅在视图需要某个单元格时才格式化文字。
class ArchiveModel final:public QAbstractTableModel {
    List entries;
    QString key;
    vector<int> hits;
    int sourceRow(int row)const{return key.isEmpty()?row:hits[row];}
    int shownRow(int source)const{
        if(key.isEmpty())return source;
        auto it=std::lower_bound(hits.begin(),hits.end(),source);
        return it!=hits.end()&&*it==source?int(it-hits.begin()):-1;
    }
public:
    using QAbstractTableModel::QAbstractTableModel;
    bool encryptedSelection(const QSet<QString> &selection)const{return needsPassword(entries,selection);}
    void replace(List files){
        beginResetModel();
        entries=std::move(files);key.clear();vector<int>().swap(hits);
        endResetModel();
    }
    void filter(const QString &text,QItemSelectionModel &selection){
        if(key==text)return;
        // 先按原包序号保存选中项，避免筛选后同一行指向另一个文件。
        vector<int> selected;
        for(const auto &range:selection.selection())
            for(int row=range.top();row<=range.bottom();++row)selected.push_back(sourceRow(row));
        beginResetModel();
        // 多字符查询复用匹配器。单字符直接查找，避免逐字符走通用匹配流程。
        QStringMatcher matcher(text,Qt::CaseInsensitive);
        auto match=[&](int i){
            const auto &path=entries[i].path;
            return text.size()==1?path.contains(text,Qt::CaseInsensitive):matcher.indexIn(path)>=0;
        };
        if(text.isEmpty())hits.clear();
        else if(!key.isEmpty()&&text.startsWith(key)){
            hits.erase(std::remove_if(hits.begin(),hits.end(),[&](int i){return !match(i);}),hits.end());
        }else{
            hits.clear();
            for(int i=0;i<int(entries.size());++i)if(match(i))hits.push_back(i);
        }
        key=text;
        endResetModel();
        if(selected.empty())return;
        QItemSelection keep;
        int first=-1,last=-1;
        for(int source:selected){
            int row=shownRow(source);
            if(row<0)continue;
            if(first<0||row!=last+1){
                if(first>=0)keep.select(index(first,0),index(last,2));
                first=row;
            }
            last=row;
        }
        if(first>=0)keep.select(index(first,0),index(last,2));
        selection.select(keep,QItemSelectionModel::ClearAndSelect);
    }
    int rowCount(const QModelIndex &parent={}) const override{
        return parent.isValid()?0:int(key.isEmpty()?entries.size():hits.size());
    }
    int columnCount(const QModelIndex &parent={}) const override{return parent.isValid()?0:3;}
    QVariant headerData(int section,Qt::Orientation orientation,int role)const override{
        if(orientation!=Qt::Horizontal||role!=Qt::DisplayRole||section<0||section>=3)return {};
        static const QString labels[]={panText::name(),panText::originalSize(),panText::type()};
        return labels[section];
    }
    QVariant data(const QModelIndex &idx,int role)const override{
        if(!idx.isValid()||idx.row()>=rowCount())return {};
        if(role==Qt::TextAlignmentRole&&idx.column()==1)return int(Qt::AlignRight|Qt::AlignVCenter);
        if(role!=Qt::DisplayRole)return {};
        const auto &m=entries[sourceRow(idx.row())];
        if(idx.column()==0)return m.path;
        if(idx.column()==1)return m.directory?QString():QLocale().formattedDataSize(m.size);
        return QString::fromUtf8(m.directory?panText::folder():m.encrypted?panText::encrypted():panText::file());
    }
};
} // namespace fz
