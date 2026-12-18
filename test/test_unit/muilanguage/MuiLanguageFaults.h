// Forced include of src\MuiLanguage.cpp: redirects its PathLib, INI, diagnostics and closing calls to MuiLanguageFakes.cpp.
#define Path_AbsoluteFromAppText MuiAbsoluteFromAppText
#define Path_QueryAttributesPath MuiQueryAttributesPath
#define DiagLog MuiDiagLog
#define CloseApplication MuiCloseApplication
#define CloseNonModalDialogs MuiCloseNonModalDialogs
#define IniFileGetString MuiIniFileGetString
#define IniFileSetString MuiIniFileSetString
#define IniFileGetLong MuiIniFileGetLong
#define IniFileDelete MuiIniFileDelete
