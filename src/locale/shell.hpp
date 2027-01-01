#pragma once
namespace menu {
// 顺序与 Action 和 Language 的持久化编号一致。自定义命令始终显示用户输入的名称。
struct Labels {
 const wchar_t* verbs[Count];
 const wchar_t* description;
 const wchar_t* typePrefix;
 const wchar_t* typeSuffix;
};
inline constexpr Labels labels[]={
 {{L"panZip",L"打开压缩包",L"解压到当前文件夹",L"解压到同名文件夹",L"智能解压",L"添加到压缩包…",
   L"压缩为 ZIP",L"压缩为 7Z",L"加密压缩…",L"压缩为 TAR.GZ",L"分别压缩…",L"自定义菜单…"},
  L"打开 ZIP、RAR 和 7Z 压缩包",L"panZip ",L" 压缩包"},
 {{L"panZip",L"開啟壓縮檔",L"解壓縮到目前的資料夾",L"解壓縮到同名資料夾",L"智慧解壓縮",L"加入壓縮檔…",
   L"壓縮為 ZIP",L"壓縮為 7Z",L"加密壓縮…",L"壓縮為 TAR.GZ",L"分別壓縮…",L"自訂選單…"},
  L"開啟 ZIP、RAR 和 7Z 壓縮檔",L"panZip ",L" 壓縮檔"},
 {{L"panZip",L"Open archive",L"Extract here",L"Extract to named folder",L"Smart extract",L"Add to archive…",
   L"Compress to ZIP",L"Compress to 7Z",L"Create encrypted archive…",L"Compress to TAR.GZ",L"Compress separately…",L"Customize menu…"},
  L"Open ZIP, RAR and 7Z archives",L"panZip ",L" archive"},
 {{L"panZip",L"書庫を開く",L"ここに展開",L"同名のフォルダーに展開",L"スマート展開",L"書庫に追加…",
   L"ZIP に圧縮",L"7Z に圧縮",L"暗号化して圧縮…",L"TAR.GZ に圧縮",L"個別に圧縮…",L"メニューをカスタマイズ…"},
  L"ZIP、RAR、7Z 形式の書庫を開きます",L"panZip ",L" 書庫"},
 {{L"panZip",L"압축 파일 열기",L"여기에 풀기",L"같은 이름의 폴더에 풀기",L"알아서 풀기",L"압축 파일에 추가…",
   L"ZIP으로 압축",L"7Z로 압축",L"암호를 설정해 압축…",L"TAR.GZ로 압축",L"각각 압축…",L"메뉴 사용자 지정…"},
  L"ZIP, RAR, 7Z 압축 파일 열기",L"panZip ",L" 압축 파일"},
 {{L"panZip",L"Archiv öffnen",L"Hier entpacken",L"In gleichnamigen Ordner entpacken",L"Intelligent entpacken",L"Zum Archiv hinzufügen…",
   L"Als ZIP komprimieren",L"Als 7Z komprimieren",L"Verschlüsseltes Archiv erstellen…",L"Als TAR.GZ komprimieren",L"Einzeln komprimieren…",L"Menü anpassen…"},
  L"ZIP-, RAR- und 7Z-Archive öffnen",L"panZip ",L"-Archiv"},
 {{L"panZip",L"Ouvrir l’archive",L"Extraire ici",L"Extraire dans un dossier du même nom",L"Extraction intelligente",L"Ajouter à l’archive…",
   L"Compresser en ZIP",L"Compresser en 7Z",L"Créer une archive chiffrée…",L"Compresser en TAR.GZ",L"Compresser séparément…",L"Personnaliser le menu…"},
  L"Ouvrir les archives ZIP, RAR et 7Z",L"Archive panZip ",L""},
 {{L"panZip",L"Abrir archivo comprimido",L"Extraer aquí",L"Extraer en una carpeta del mismo nombre",L"Extracción inteligente",L"Añadir al archivo comprimido…",
   L"Comprimir en ZIP",L"Comprimir en 7Z",L"Crear archivo cifrado…",L"Comprimir en TAR.GZ",L"Comprimir por separado…",L"Personalizar menú…"},
  L"Abrir archivos ZIP, RAR y 7Z",L"Archivo panZip ",L""},
 {{L"panZip",L"Abrir arquivo compactado",L"Extrair aqui",L"Extrair para uma pasta com o mesmo nome",L"Extração inteligente",L"Adicionar ao arquivo compactado…",
   L"Compactar em ZIP",L"Compactar em 7Z",L"Criar arquivo criptografado…",L"Compactar em TAR.GZ",L"Compactar separadamente…",L"Personalizar menu…"},
  L"Abrir arquivos ZIP, RAR e 7Z",L"Arquivo panZip ",L""},
 {{L"panZip",L"Открыть архив",L"Извлечь здесь",L"Извлечь в одноимённую папку",L"Умная распаковка",L"Добавить в архив…",
   L"Сжать в ZIP",L"Сжать в 7Z",L"Создать зашифрованный архив…",L"Сжать в TAR.GZ",L"Сжать по отдельности…",L"Настроить меню…"},
  L"Открывать архивы ZIP, RAR и 7Z",L"Архив panZip ",L""}
};
static_assert(std::size(labels)==unsigned(i18n::Language::Russian));
inline const Labels& localized(i18n::Language language=i18n::current()){
 auto n=unsigned(language);
 return labels[(n&&n<=std::size(labels)?n:unsigned(i18n::Language::English))-1];
}
inline const wchar_t* title(unsigned action,i18n::Language language=i18n::current()){
 return localized(language).verbs[action];
}
}
