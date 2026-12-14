#include "TypeDefs.h"

SETTINGS_T Settings{};
#ifdef TEST_DEFINE_PATHS
PATHS_T Paths{};
#endif

void TestSetDefaultEncoding(cpi_enc_t value) { Settings.DefaultEncoding = value; }
void TestSetSettingsBridgeValues(void)
{
    Settings.DarkModeHiglightContrast = 37;
    Settings.DialogsLayoutRTL = true;
    Settings.MuteMessageBeep = true;
}
