// Forced include of src\Styles.cpp: redirects its file, INI cache, message and diagnostic calls to StylesFakes.cpp,
// and its view and indicator calls into Edit.cpp to StylesApp.cpp.
#define Path_QueryAttributesPath StylesQueryAttributes
#define Path_ListFilesText StylesListFiles
#define Path_StrgComparePathText StylesComparePaths
#define Path_NormalizeText StylesNormalizePath
#define Path_CreateFilePath StylesCreateFile
#define Path_CreateDirectoryExPath StylesCreateDirectory
#define LoadIniFileCache StylesLoadIniFileCache
#define SaveIniFileCache StylesSaveIniFileCache
#define ResetIniFileCache StylesResetIniFileCache
#define OpenSettingsFile StylesOpenSettingsFile
#define CloseSettingsFile StylesCloseSettingsFile
#define CreateIniFile StylesCreateIniFile
#define InfoBoxLng StylesInfoBoxLng
#define DiagLog StylesDiagLog
#define EditToggleView StylesEditToggleView
#define EditUpdateVisibleIndicators StylesEditUpdateVisibleIndicators
#define EditUpdateIndicators StylesEditUpdateIndicators
