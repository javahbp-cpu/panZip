#pragma once
#include <QLocale>
#include <QSettings>

namespace panText {
inline QString preference(){
    QSettings settings(QSettings::IniFormat,QSettings::UserScope,"panZip","panZip");
    return settings.value("language","auto").toString();
}
inline bool save(const QString &code){
    QSettings settings(QSettings::IniFormat,QSettings::UserScope,"panZip","panZip");
    settings.setValue("language",code);
    settings.sync();
    return settings.status()==QSettings::NoError;
}
enum Language { Simplified, Traditional, English };
inline Language resolve(const QString &code,const QLocale &system){
    if(code=="zh-CN")return Simplified;
    if(code=="zh-TW")return Traditional;
    if(code=="en"||system.language()!=QLocale::Chinese)return English;
    return system.script()==QLocale::TraditionalChineseScript?Traditional:Simplified;
}
// Keep one language for the whole process, including background tasks.
inline Language current(){
    static const Language language=resolve(preference(),QLocale::system());
    return language;
}
struct Message {
    const char *zh,*tw,*en;
    const char *operator()() const {
        switch(current()){
        case Simplified:return zh;
        case Traditional:return tw;
        default:return en;
        }
    }
};
inline constexpr Message language{"语言 / Language","語言 / Language","Language"};
inline constexpr Message automaticLanguage{"跟随系统","跟隨系統","System default"};
inline constexpr Message restart{"重新打开 panZip 后生效。","重新開啟 panZip 後生效。","Reopen panZip to apply the change."};
inline constexpr Message settingsError{"无法保存语言设置。","無法儲存語言設定。","Cannot save language settings."};
inline constexpr Message failed{"操作失败","操作失敗","Operation failed"};
inline constexpr Message badPassword{"密码为空或包含非法字符。","密碼為空或含有無效字元。","The password is empty or contains invalid characters."};
inline constexpr Message drop{"拖入压缩包查看内容，拖入文件或文件夹创建压缩包","拖入壓縮檔檢視內容，拖入檔案或資料夾建立壓縮檔","Drop an archive to open it, or files and folders to compress them"};
inline constexpr Message working{"处理中   %1 线程    %2","處理中   %1 個執行緒    %2","Processing    Threads: %1    %2"};
inline constexpr Message canceled{"已取消","已取消","Canceled"};
inline constexpr Message incomplete{"操作未完成","操作未完成","Operation incomplete"};
inline constexpr Message reading{"正在读取目录","正在讀取目錄","Reading archive"};
inline constexpr Message summary{"%1 项    %2    %3","%1 項    %2    %3","Items: %1    %2    %3"};
inline constexpr Message password{"压缩包密码","壓縮檔密碼","Archive password"};
inline constexpr Message encryptedZip{"加密 ZIP","加密 ZIP","Encrypted ZIP"};
inline constexpr Message repeat{"再次输入密码","再次輸入密碼","Confirm password"};
inline constexpr Message mismatch{"两次输入的密码不一致。","兩次輸入的密碼不一致。","The passwords do not match."};
inline constexpr Message destination{"选择解压位置","選擇解壓縮位置","Choose destination"};
inline constexpr Message batch{"批量解压","批次解壓縮","Batch extract"};
inline constexpr Message sharedKey{"这些压缩包需要使用同一个密码吗？","這些壓縮檔需要使用同一組密碼嗎？","Use the same password for all archives?"};
inline constexpr Message testing{"正在测试","正在測試","Testing"};
inline constexpr Message extracting{"正在解压","正在解壓縮","Extracting"};
inline constexpr Message passed{"完整性测试通过","完整性測試通過","Integrity test passed"};
inline constexpr Message extracted{"解压完成    ","解壓縮完成    ","Extracted    "};
inline constexpr Message batchDone{"已解压 %1 个压缩包","已解壓縮 %1 個壓縮檔","Archives extracted: %1"};
inline constexpr Message zipFilter{"加密 ZIP (*.zip)","加密 ZIP (*.zip)","Encrypted ZIP (*.zip)"};
inline constexpr Message saveAs{"新建压缩包（重名保留两份）","建立壓縮檔（同名時保留兩份）","Create archive (keep both if the name exists)"};
inline constexpr Message packing{"正在压缩","正在壓縮","Compressing"};
inline constexpr Message packed{"压缩完成    ","壓縮完成    ","Created    "};
inline constexpr Message openArchive{"打开压缩包","開啟壓縮檔","Open archive"};
inline constexpr Message stopping{"正在取消，请稍候…","正在取消，請稍候…","Canceling, please wait…"};
inline constexpr Message toolbar{"常用操作","常用操作","Common actions"};
inline constexpr Message open{"打开","開啟","Open"};
inline constexpr Message extract{"解压到","解壓縮至","Extract to"};
inline constexpr Message create{"新建","新增","New"};
inline constexpr Message files{"选择文件","選擇檔案","Choose files"};
inline constexpr Message packFiles{"压缩文件…","壓縮檔案…","Compress files…"};
inline constexpr Message packFolder{"压缩文件夹…","壓縮資料夾…","Compress folder…"};
inline constexpr Message folderPicker{"选择文件夹","選擇資料夾","Choose folder"};
inline constexpr Message encryptFiles{"加密 ZIP 文件…","加密 ZIP 檔案…","Add files to encrypted ZIP…"};
inline constexpr Message encryptFolder{"加密 ZIP 文件夹…","加密 ZIP 資料夾…","Add folder to encrypted ZIP…"};
inline constexpr Message test{"测试","測試","Test"};
inline constexpr Message cancel{"取消","取消","Cancel"};
inline constexpr Message automatic{"自动线程","自動執行緒","Auto threads"};
inline constexpr Message threads{"%1 线程","%1 個執行緒","Threads: %1"};
inline constexpr Message search{"搜索包内文件","搜尋壓縮檔內的檔案","Search archive"};
inline constexpr Message selected{"解压选中项…","解壓縮選取項目…","Extract selected…"};
inline constexpr Message spaceRead{"无法读取磁盘剩余空间。","無法讀取磁碟可用空間。","Cannot read available disk space."};
inline constexpr Message spaceStop{"解压过程中磁盘剩余空间不足，已停止写入。","解壓縮時磁碟空間不足，已停止寫入。","Writing stopped because the disk ran out of space during extraction."};
inline constexpr Message statFailed{"无法读取压缩包信息，请重新打开。","無法讀取壓縮檔資訊，請重新開啟。","Cannot read archive details. Open it again."};
inline constexpr Message changed{"压缩包已变化，请重新打开。","壓縮檔已變更，請重新開啟。","The archive has changed. Open it again."};
inline constexpr Message badPath{"归档路径无效","壓縮檔路徑無效","Invalid archive path"};
inline constexpr Message depth{"归档目录过深","目錄層級過深","Archive path is too deep"};
inline constexpr Message unsafe{"不安全的路径：","不安全的路徑：","Unsafe path: "};
inline constexpr Message move{"当前文件系统无法安全移动目录，请改用本地 Linux 目录。","此檔案系統無法安全移動目錄，請改用本機 Linux 目錄。","Cannot safely move folders on this file system. Try a local Linux folder."};
inline constexpr Message saveFailed{"无法保存结果，请检查目录权限、空间及文件系统支持。","無法儲存結果，請檢查目錄權限、空間及檔案系統支援。","Cannot save the result. Check permissions, space and file system support."};
inline constexpr Message duplicates{"重名文件过多。","同名檔案過多。","Too many files with the same name."};
inline constexpr Message zipOpen{"无法打开 ZIP：","無法開啟 ZIP：","Cannot open ZIP: "};
inline constexpr Message io{"归档读写失败","壓縮檔讀寫失敗","Archive I/O failed"};
inline constexpr Message memory{"内存不足","記憶體不足","Out of memory"};
inline constexpr Message link{"已拒绝链接或特殊文件。","已拒絕連結或特殊檔案。","Links and special files are not allowed."};
inline constexpr Message badName{"文件名或长度异常。","檔名或長度異常。","Invalid file name or size."};
inline constexpr Message limit{"归档条目过多或路径总长超出限制。","壓縮檔項目過多或路徑總長度超出限制。","Too many entries or excessive combined path length."};
inline constexpr Message duplicate{"归档中有重名项目：","壓縮檔中有同名項目：","Duplicate archive entry: "};
inline constexpr Message zipDirectory{"ZIP 目录异常或条目过多。","ZIP 目錄異常或項目過多。","Invalid ZIP directory or too many entries."};
inline constexpr Message zipHeader{"ZIP 文件头损坏","ZIP 檔頭損壞","Damaged ZIP header"};
inline constexpr Message zipAttributes{"ZIP 文件属性无效","ZIP 檔案屬性無效","Invalid ZIP file attributes"};
inline constexpr Message zipLink{"已拒绝 ZIP 链接或特殊文件。","已拒絕 ZIP 連結或特殊檔案。","ZIP links and special files are not allowed."};
inline constexpr Message zipLength{"ZIP 目录长度异常","ZIP 目錄長度異常","Invalid ZIP directory size"};
inline constexpr Message createFile{"无法新建文件：","無法建立檔案：","Cannot create file: "};
inline constexpr Message verify{"解压或校验失败，请检查密码和文件：","解壓縮或驗證失敗，請檢查密碼和檔案：","Extraction or verification failed. Check the password and file: "};
inline constexpr Message write{"写入失败，请检查剩余空间。","寫入失敗，請檢查可用空間。","Write failed. Check available space."};
inline constexpr Message size{"文件长度不符：","檔案長度不符：","File size mismatch: "};
inline constexpr Message saveFile{"无法保存文件：","無法儲存檔案：","Cannot save file: "};
inline constexpr Message zipKey{"请检查 ZIP 密码。","請檢查 ZIP 密碼。","Check the ZIP password."};
inline constexpr Message zipRead{"无法读取 ZIP 条目：","無法讀取 ZIP 項目：","Cannot read ZIP entry: "};
inline constexpr Message zipVerify{"ZIP 校验失败：","ZIP 驗證失敗：","ZIP verification failed: "};
inline constexpr Message total{"解压总长度异常。","解壓縮總長度異常。","Invalid total uncompressed size."};
inline constexpr Message selection{"压缩包中的选中项已变化，请重新打开。","壓縮檔中的選取項目已變更，請重新開啟。","Selected entries have changed. Reopen the archive."};
inline constexpr Message target{"无法创建目标目录。","無法建立目的地目錄。","Cannot create destination folder."};
inline constexpr Message space{"磁盘空间不足，请清理空间或换一个目录。","磁碟空間不足，請清理空間或更換目錄。","Not enough disk space. Free up space or choose another folder."};
inline constexpr Message temp{"无法创建暂存目录。","無法建立暫存目錄。","Cannot create temporary folder."};
inline constexpr Message mkdir{"无法创建目录：","無法建立目錄：","Cannot create folder: "};
inline constexpr Message contents{"归档内容已变化。","壓縮檔內容已變更。","Archive contents have changed."};
inline constexpr Message empty{"未找到可提取的项目。","找不到可解壓縮的項目。","No entries to extract."};
inline constexpr Message duplicateDir{"目录重名：","目錄重名：","Duplicate folder: "};
inline constexpr Message read{"读取失败：","讀取失敗：","Read failed: "};
inline constexpr Message add{"无法添加文件：","無法加入檔案：","Cannot add file: "};
inline constexpr Message aes{"当前 libzip 不支持 AES-256。","目前的 libzip 不支援 AES-256。","This version of libzip does not support AES-256."};
inline constexpr Message unreadable{"无法读取：","無法讀取：","Cannot read: "};
inline constexpr Message compress{"压缩失败：","壓縮失敗：","Compression failed: "};
inline constexpr Message format{"请使用 ZIP、7Z、TAR 或 TAR.GZ。","請使用 ZIP、7Z、TAR 或 TAR.GZ。","Use ZIP, 7Z, TAR or TAR.GZ."};
inline constexpr Message zipOnly{"加密压缩需要选择 ZIP。","加密壓縮需選擇 ZIP。","Choose ZIP for encryption."};
inline constexpr Message invalidTarget{"请选择文件和有效保存目录。","請選擇檔案與有效的儲存目錄。","Choose files and a valid destination folder."};
inline constexpr Message unsupported{"不支持链接、特殊文件或不可读项目：","不支援連結、特殊檔案或無法讀取的項目：","Unsupported link, special file or unreadable item: "};
inline constexpr Message conflict{"归档内路径冲突：","壓縮檔內路徑衝突：","Conflicting archive path: "};
inline constexpr Message root{"请勿选择根目录。","請勿選擇根目錄。","Do not select the root folder."};
inline constexpr Message outside{"请把压缩包保存到源目录之外。","請將壓縮檔儲存至來源目錄之外。","Save the archive outside the source folder."};
inline constexpr Message name{"名称","名稱","Name"};
inline constexpr Message originalSize{"原始大小","原始大小","Original size"};
inline constexpr Message type{"类型","類型","Type"};
inline constexpr Message folder{"文件夹","資料夾","Folder"};
inline constexpr Message encrypted{"加密文件","加密檔案","Encrypted file"};
inline constexpr Message file{"文件","檔案","File"};
inline constexpr Message description{"panZip右键菜单","panZip 快顯功能表","panZip context menu"};
inline constexpr Message openWith{"用 panZip 打开","使用 panZip 開啟","Open with panZip"};
inline constexpr Message here{"panZip · 智能解压","panZip · 智慧解壓縮","panZip · Extract here"};
inline constexpr Message addTo{"panZip · 添加到压缩包…","panZip · 加入壓縮檔…","panZip · Add to archive…"};
}
