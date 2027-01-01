; 应用与安装程序共用 Language 的整数编号。首次安装跟随 Windows，升级和卸载尊重应用设置。
!macro PanLanguage name id description
  !insertmacro MUI_LANGUAGE "${name}"
  VIAddVersionKey /LANG=${id} "ProductName" "panZip"
  VIAddVersionKey /LANG=${id} "FileDescription" "${description}"
  VIAddVersionKey /LANG=${id} "FileVersion" "${APP_VERSION}"
  VIAddVersionKey /LANG=${id} "ProductVersion" "${APP_VERSION}"
  VIAddVersionKey /LANG=${id} "CompanyName" "panZip project"
  VIAddVersionKey /LANG=${id} "LegalCopyright" "panZip contributors"
!macroend

!insertmacro PanLanguage English 1033 "panZip Setup"
LangString PanRun ${LANG_ENGLISH} "Run panZip"
LangString PanRemove ${LANG_ENGLISH} "Uninstall panZip"
LangString PanSystem ${LANG_ENGLISH} "This installer requires 64-bit Windows 7 SP1 or later."
LangString PanServicePack ${LANG_ENGLISH} "Install Windows 7 Service Pack 1 first."
LangString PanUnknownVersion ${LANG_ENGLISH} "Unable to verify the installed version. Check the installation folder and try again."
LangString PanNewer ${LANG_ENGLISH} "panZip $R0 is newer than this installer (${APP_VERSION}). Use an installer for the same or a later version."
LangString PanWriteBlocked ${LANG_ENGLISH} "Cannot replace this file. Close any apps using it or check your permissions, then try again."
LangString PanDeleteBlocked ${LANG_ENGLISH} "Cannot remove this file. Close any apps using it or check your permissions, then try again."
LangString PanLocation ${LANG_ENGLISH} "panZip is already installed in $0. Use that folder or uninstall panZip before changing the location."
LangString PanConflict ${LANG_ENGLISH} "Files with the same names already exist in this folder. Choose a different folder."
LangString PanFailed ${LANG_ENGLISH} "Setup could not finish. Close panZip and make sure you can write to the installation folder, then try again."
LangString PanRemoveFailed ${LANG_ENGLISH} "Uninstall could not finish. Close any apps using these files and check your permissions, then try again."

!insertmacro PanLanguage SimpChinese 2052 "panZip 安装程序"
LangString PanRun ${LANG_SIMPCHINESE} "启动 panZip"
LangString PanRemove ${LANG_SIMPCHINESE} "卸载 panZip"
LangString PanSystem ${LANG_SIMPCHINESE} "此安装包需要 64 位 Windows 7 SP1 或更新版本。"
LangString PanServicePack ${LANG_SIMPCHINESE} "请先安装 Windows 7 Service Pack 1。"
LangString PanUnknownVersion ${LANG_SIMPCHINESE} "无法确认已安装程序的版本。请检查安装目录后重试。"
LangString PanNewer ${LANG_SIMPCHINESE} "已安装的 panZip $R0 比此安装包（${APP_VERSION}）更新。请使用相同或更新版本的安装包。"
LangString PanWriteBlocked ${LANG_SIMPCHINESE} "无法覆盖以下文件。请关闭正在使用它的程序，或检查权限后重试。"
LangString PanDeleteBlocked ${LANG_SIMPCHINESE} "无法删除以下文件。请关闭正在使用它的程序，或检查权限后重试。"
LangString PanLocation ${LANG_SIMPCHINESE} "panZip 已安装在 $0。请使用原目录，或卸载后再更换位置。"
LangString PanConflict ${LANG_SIMPCHINESE} "此目录已有同名文件，请选择其他安装目录。"
LangString PanFailed ${LANG_SIMPCHINESE} "安装未完成。请关闭 panZip，并确认安装目录可写后重试。"
LangString PanRemoveFailed ${LANG_SIMPCHINESE} "卸载未完成。请关闭相关程序并检查权限后重试。"

!insertmacro PanLanguage TradChinese 1028 "panZip 安裝程式"
LangString PanRun ${LANG_TRADCHINESE} "啟動 panZip"
LangString PanRemove ${LANG_TRADCHINESE} "解除安裝 panZip"
LangString PanSystem ${LANG_TRADCHINESE} "安裝程式需要 64 位元的 Windows 7 SP1 或更新版本。"
LangString PanServicePack ${LANG_TRADCHINESE} "請先安裝 Windows 7 Service Pack 1。"
LangString PanUnknownVersion ${LANG_TRADCHINESE} "無法確認已安裝的版本。請檢查安裝資料夾後再試一次。"
LangString PanNewer ${LANG_TRADCHINESE} "已安裝的 panZip $R0 比此安裝程式（${APP_VERSION}）更新。請使用相同或更新版本的安裝程式。"
LangString PanWriteBlocked ${LANG_TRADCHINESE} "無法覆寫下列檔案。請關閉使用該檔案的程式，或檢查權限後再試一次。"
LangString PanDeleteBlocked ${LANG_TRADCHINESE} "無法刪除下列檔案。請關閉使用該檔案的程式，或檢查權限後再試一次。"
LangString PanLocation ${LANG_TRADCHINESE} "panZip 已安裝在 $0。請使用原資料夾，或先解除安裝再變更位置。"
LangString PanConflict ${LANG_TRADCHINESE} "此資料夾已有同名檔案，請選擇其他安裝資料夾。"
LangString PanFailed ${LANG_TRADCHINESE} "安裝未完成。請關閉 panZip 並確認安裝資料夾可寫入後再試一次。"
LangString PanRemoveFailed ${LANG_TRADCHINESE} "解除安裝未完成。請關閉相關程式並檢查權限後再試一次。"

!insertmacro PanLanguage Japanese 1041 "panZip セットアップ"
LangString PanRun ${LANG_JAPANESE} "panZip を起動"
LangString PanRemove ${LANG_JAPANESE} "panZip をアンインストール"
LangString PanSystem ${LANG_JAPANESE} "64 ビット版の Windows 7 SP1 以降が必要です。"
LangString PanServicePack ${LANG_JAPANESE} "先に Windows 7 Service Pack 1 をインストールしてください。"
LangString PanUnknownVersion ${LANG_JAPANESE} "インストール済みのバージョンを確認できません。インストール先を確認してから再試行してください。"
LangString PanNewer ${LANG_JAPANESE} "インストール済みの panZip $R0 はこのインストーラー（${APP_VERSION}）より新しいバージョンです。同じかそれより新しいバージョンのインストーラーを使用してください。"
LangString PanWriteBlocked ${LANG_JAPANESE} "次のファイルを上書きできません。使用中のアプリを閉じるか、アクセス権を確認してから再試行してください。"
LangString PanDeleteBlocked ${LANG_JAPANESE} "次のファイルを削除できません。使用中のアプリを閉じるか、アクセス権を確認してから再試行してください。"
LangString PanLocation ${LANG_JAPANESE} "panZip は $0 にインストールされています。同じフォルダーを使用するか、アンインストールしてから場所を変更してください。"
LangString PanConflict ${LANG_JAPANESE} "同名のファイルがあります。別のフォルダーを選択してください。"
LangString PanFailed ${LANG_JAPANESE} "インストールが完了しませんでした。panZip を閉じ、インストール先への書き込み権限を確認してから再試行してください。"
LangString PanRemoveFailed ${LANG_JAPANESE} "アンインストールが完了しませんでした。関連するアプリを閉じ、アクセス権を確認してから再試行してください。"

!insertmacro PanLanguage Korean 1042 "panZip 설치 프로그램"
LangString PanRun ${LANG_KOREAN} "panZip 실행"
LangString PanRemove ${LANG_KOREAN} "panZip 제거"
LangString PanSystem ${LANG_KOREAN} "64비트 Windows 7 SP1 이상이 필요합니다."
LangString PanServicePack ${LANG_KOREAN} "먼저 Windows 7 서비스 팩 1을 설치하세요."
LangString PanUnknownVersion ${LANG_KOREAN} "설치된 버전을 확인할 수 없습니다. 설치 폴더를 확인한 후 다시 시도하세요."
LangString PanNewer ${LANG_KOREAN} "설치된 panZip $R0 버전이 이 설치 프로그램(${APP_VERSION})보다 최신입니다. 같은 버전이나 더 최신 버전의 설치 프로그램을 사용하세요."
LangString PanWriteBlocked ${LANG_KOREAN} "다음 파일을 덮어쓸 수 없습니다. 파일을 사용하는 앱을 닫거나 권한을 확인한 후 다시 시도하세요."
LangString PanDeleteBlocked ${LANG_KOREAN} "다음 파일을 삭제할 수 없습니다. 파일을 사용하는 앱을 닫거나 권한을 확인한 후 다시 시도하세요."
LangString PanLocation ${LANG_KOREAN} "panZip이 $0에 이미 설치되어 있습니다. 기존 폴더를 사용하거나 panZip을 제거한 후 위치를 변경하세요."
LangString PanConflict ${LANG_KOREAN} "같은 이름의 파일이 있습니다. 다른 설치 폴더를 선택하세요."
LangString PanFailed ${LANG_KOREAN} "설치를 완료하지 못했습니다. panZip을 닫고 설치 폴더에 쓰기 권한이 있는지 확인한 후 다시 시도하세요."
LangString PanRemoveFailed ${LANG_KOREAN} "제거를 완료하지 못했습니다. 관련 앱을 닫고 권한을 확인한 후 다시 시도하세요."

!insertmacro PanLanguage German 1031 "panZip-Setup"
LangString PanRun ${LANG_GERMAN} "panZip starten"
LangString PanRemove ${LANG_GERMAN} "panZip deinstallieren"
LangString PanSystem ${LANG_GERMAN} "Sie benötigen Windows 7 SP1 oder höher in der 64-Bit-Version."
LangString PanServicePack ${LANG_GERMAN} "Installieren Sie zuerst Windows 7 Service Pack 1."
LangString PanUnknownVersion ${LANG_GERMAN} "Die installierte Version konnte nicht ermittelt werden. Prüfen Sie den Installationsordner und versuchen Sie es erneut."
LangString PanNewer ${LANG_GERMAN} "Die installierte Version panZip $R0 ist neuer als dieses Setup (${APP_VERSION}). Verwenden Sie dieselbe oder eine neuere Version."
LangString PanWriteBlocked ${LANG_GERMAN} "Diese Datei konnte nicht ersetzt werden. Schließen Sie alle Programme, die darauf zugreifen, oder prüfen Sie Ihre Berechtigungen."
LangString PanDeleteBlocked ${LANG_GERMAN} "Diese Datei konnte nicht gelöscht werden. Schließen Sie alle Programme, die darauf zugreifen, oder prüfen Sie Ihre Berechtigungen."
LangString PanLocation ${LANG_GERMAN} "panZip ist bereits in $0 installiert. Verwenden Sie diesen Ordner oder deinstallieren Sie panZip, bevor Sie den Speicherort ändern."
LangString PanConflict ${LANG_GERMAN} "Der Ordner enthält bereits gleichnamige Dateien. Wählen Sie einen anderen Ordner."
LangString PanFailed ${LANG_GERMAN} "Die Installation ist fehlgeschlagen. Schließen Sie panZip, prüfen Sie Ihre Schreibrechte im Installationsordner und versuchen Sie es erneut."
LangString PanRemoveFailed ${LANG_GERMAN} "Die Deinstallation ist fehlgeschlagen. Schließen Sie die betroffenen Programme, prüfen Sie Ihre Berechtigungen und versuchen Sie es erneut."

!insertmacro PanLanguage French 1036 "Installation de panZip"
LangString PanRun ${LANG_FRENCH} "Lancer panZip"
LangString PanRemove ${LANG_FRENCH} "Désinstaller panZip"
LangString PanSystem ${LANG_FRENCH} "Windows 7 SP1 ou une version ultérieure est nécessaire en 64 bits."
LangString PanServicePack ${LANG_FRENCH} "Installez d’abord le Service Pack 1 de Windows 7."
LangString PanUnknownVersion ${LANG_FRENCH} "Impossible de vérifier la version installée. Vérifiez le dossier d’installation et réessayez."
LangString PanNewer ${LANG_FRENCH} "La version installée de panZip ($R0) est plus récente que celle de ce programme d’installation (${APP_VERSION}). Utilisez la même version ou une version plus récente."
LangString PanWriteBlocked ${LANG_FRENCH} "Impossible de remplacer ce fichier. Fermez les applications qui l’utilisent ou vérifiez vos droits d’accès, puis réessayez."
LangString PanDeleteBlocked ${LANG_FRENCH} "Impossible de supprimer ce fichier. Fermez les applications qui l’utilisent ou vérifiez vos droits d’accès, puis réessayez."
LangString PanLocation ${LANG_FRENCH} "panZip est déjà installé dans $0. Utilisez ce dossier ou désinstallez panZip avant de changer d’emplacement."
LangString PanConflict ${LANG_FRENCH} "Ce dossier contient déjà des fichiers du même nom. Choisissez un autre dossier."
LangString PanFailed ${LANG_FRENCH} "L’installation n’a pas abouti. Fermez panZip et vérifiez vos droits d’écriture dans le dossier d’installation, puis réessayez."
LangString PanRemoveFailed ${LANG_FRENCH} "La désinstallation n’a pas abouti. Fermez les applications concernées et vérifiez vos droits d’accès, puis réessayez."

!insertmacro PanLanguage Spanish 1034 "Instalador de panZip"
LangString PanRun ${LANG_SPANISH} "Iniciar panZip"
LangString PanRemove ${LANG_SPANISH} "Desinstalar panZip"
LangString PanSystem ${LANG_SPANISH} "Se necesita Windows 7 SP1 o posterior de 64 bits."
LangString PanServicePack ${LANG_SPANISH} "Instala primero el Service Pack 1 de Windows 7."
LangString PanUnknownVersion ${LANG_SPANISH} "No se pudo verificar la versión instalada. Comprueba la carpeta de instalación y vuelve a intentarlo."
LangString PanNewer ${LANG_SPANISH} "La versión instalada de panZip ($R0) es más reciente que la de este instalador (${APP_VERSION}). Usa un instalador de la misma versión o de una posterior."
LangString PanWriteBlocked ${LANG_SPANISH} "No se pudo reemplazar este archivo. Cierra las aplicaciones que lo usen o comprueba tus permisos y vuelve a intentarlo."
LangString PanDeleteBlocked ${LANG_SPANISH} "No se pudo eliminar este archivo. Cierra las aplicaciones que lo usen o comprueba tus permisos y vuelve a intentarlo."
LangString PanLocation ${LANG_SPANISH} "panZip ya está instalado en $0. Usa esa carpeta o desinstala panZip antes de cambiar de ubicación."
LangString PanConflict ${LANG_SPANISH} "La carpeta ya contiene archivos con el mismo nombre. Elige otra carpeta."
LangString PanFailed ${LANG_SPANISH} "No se pudo completar la instalación. Cierra panZip y comprueba los permisos de escritura de la carpeta de instalación antes de volver a intentarlo."
LangString PanRemoveFailed ${LANG_SPANISH} "No se pudo completar la desinstalación. Cierra las aplicaciones correspondientes, comprueba tus permisos y vuelve a intentarlo."

!insertmacro PanLanguage PortugueseBR 1046 "Instalador do panZip"
LangString PanRun ${LANG_PORTUGUESEBR} "Iniciar o panZip"
LangString PanRemove ${LANG_PORTUGUESEBR} "Desinstalar o panZip"
LangString PanSystem ${LANG_PORTUGUESEBR} "É necessário o Windows 7 SP1 ou posterior de 64 bits."
LangString PanServicePack ${LANG_PORTUGUESEBR} "Instale primeiro o Service Pack 1 do Windows 7."
LangString PanUnknownVersion ${LANG_PORTUGUESEBR} "Não foi possível verificar a versão instalada. Confira a pasta de instalação e tente novamente."
LangString PanNewer ${LANG_PORTUGUESEBR} "A versão instalada do panZip ($R0) é mais recente que a deste instalador (${APP_VERSION}). Use um instalador da mesma versão ou de uma versão mais recente."
LangString PanWriteBlocked ${LANG_PORTUGUESEBR} "Não foi possível substituir este arquivo. Feche os aplicativos que estão usando o arquivo ou verifique suas permissões e tente novamente."
LangString PanDeleteBlocked ${LANG_PORTUGUESEBR} "Não foi possível excluir este arquivo. Feche os aplicativos que estão usando o arquivo ou verifique suas permissões e tente novamente."
LangString PanLocation ${LANG_PORTUGUESEBR} "O panZip já está instalado em $0. Use essa pasta ou desinstale o panZip antes de mudar o local de instalação."
LangString PanConflict ${LANG_PORTUGUESEBR} "Já existem arquivos com o mesmo nome nesta pasta. Escolha outra pasta."
LangString PanFailed ${LANG_PORTUGUESEBR} "Não foi possível concluir a instalação. Feche o panZip, confira se você tem permissão para gravar na pasta de instalação e tente novamente."
LangString PanRemoveFailed ${LANG_PORTUGUESEBR} "Não foi possível concluir a desinstalação. Feche os aplicativos relacionados, verifique suas permissões e tente novamente."

!insertmacro PanLanguage Russian 1049 "Установка panZip"
LangString PanRun ${LANG_RUSSIAN} "Запустить panZip"
LangString PanRemove ${LANG_RUSSIAN} "Удалить panZip"
LangString PanSystem ${LANG_RUSSIAN} "Требуется 64-разрядная версия Windows 7 SP1 или более новая версия Windows."
LangString PanServicePack ${LANG_RUSSIAN} "Сначала установите пакет обновления 1 для Windows 7."
LangString PanUnknownVersion ${LANG_RUSSIAN} "Не удалось определить установленную версию. Проверьте папку установки и повторите попытку."
LangString PanNewer ${LANG_RUSSIAN} "Установленная версия panZip $R0 новее версии установщика (${APP_VERSION}). Используйте установщик той же или более новой версии."
LangString PanWriteBlocked ${LANG_RUSSIAN} "Не удалось заменить файл. Закройте использующие его программы или проверьте права доступа и повторите попытку."
LangString PanDeleteBlocked ${LANG_RUSSIAN} "Не удалось удалить файл. Закройте использующие его программы или проверьте права доступа и повторите попытку."
LangString PanLocation ${LANG_RUSSIAN} "panZip уже установлен в папке $0. Используйте эту папку или удалите panZip, прежде чем менять папку установки."
LangString PanConflict ${LANG_RUSSIAN} "В папке уже есть файлы с такими именами. Выберите другую папку."
LangString PanFailed ${LANG_RUSSIAN} "Не удалось завершить установку. Закройте panZip, проверьте права на запись в папку установки и повторите попытку."
LangString PanRemoveFailed ${LANG_RUSSIAN} "Не удалось завершить удаление. Закройте связанные программы, проверьте права доступа и повторите попытку."

!macro PanSelectLanguage
  ReadRegDWORD $R8 HKCU "Software\FengZip" "Language"
  ${If} $R8 < 1
  ${OrIf} $R8 > 10
    System::Call 'kernel32::GetUserDefaultUILanguage() i .r9'
    IntOp $R9 $9 & 0x3ff
    StrCpy $R8 3
    ${If} $R9 == 4
      ${If} $9 == 1028
      ${OrIf} $9 == 3076
      ${OrIf} $9 == 5124
      ${OrIf} $9 == 31748
        StrCpy $R8 2
      ${Else}
        StrCpy $R8 1
      ${EndIf}
    ${ElseIf} $R9 == 17
      StrCpy $R8 4
    ${ElseIf} $R9 == 18
      StrCpy $R8 5
    ${ElseIf} $R9 == 7
      StrCpy $R8 6
    ${ElseIf} $R9 == 12
      StrCpy $R8 7
    ${ElseIf} $R9 == 10
      StrCpy $R8 8
    ${ElseIf} $R9 == 22
      StrCpy $R8 9
    ${ElseIf} $R9 == 25
      StrCpy $R8 10
    ${EndIf}
  ${EndIf}
  StrCpy $LANGUAGE ${LANG_ENGLISH}
  ${If} $R8 == 1
    StrCpy $LANGUAGE ${LANG_SIMPCHINESE}
  ${ElseIf} $R8 == 2
    StrCpy $LANGUAGE ${LANG_TRADCHINESE}
  ${ElseIf} $R8 == 4
    StrCpy $LANGUAGE ${LANG_JAPANESE}
  ${ElseIf} $R8 == 5
    StrCpy $LANGUAGE ${LANG_KOREAN}
  ${ElseIf} $R8 == 6
    StrCpy $LANGUAGE ${LANG_GERMAN}
  ${ElseIf} $R8 == 7
    StrCpy $LANGUAGE ${LANG_FRENCH}
  ${ElseIf} $R8 == 8
    StrCpy $LANGUAGE ${LANG_SPANISH}
  ${ElseIf} $R8 == 9
    StrCpy $LANGUAGE ${LANG_PORTUGUESEBR}
  ${ElseIf} $R8 == 10
    StrCpy $LANGUAGE ${LANG_RUSSIAN}
  ${EndIf}
  ClearErrors
!macroend
