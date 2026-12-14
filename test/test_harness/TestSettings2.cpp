#include "TypeDefs.h"

SETTINGS2_T Settings2{};

void TestSetSqlNumberSignAsComment(bool value)
{
    Settings2.LexerSQLNumberSignAsComment = value;
}

LPCWSTR TestPreferredLanguageLocaleName(void)
{
    return Settings2.PreferredLanguageLocaleName;
}

void TestSetBridgeSettings(void)
{
#ifdef D_NP3_WIN10_DARK_MODE
    Settings2.DarkModeBkgColor = 0x112233;
    Settings2.DarkModeBtnFaceColor = 0x445566;
    Settings2.DarkModeTxtColor = 0x778899;
#endif
    Settings2.LargeIconScalePrecent = 150;
}
