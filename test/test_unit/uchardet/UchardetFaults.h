// Forced include of src\uchardet\UchardetAdapter.cpp: the copy of the detected charset can fail.
#include <string.h>

char* TestCharsetDup(const char* charset);

#define _strdup TestCharsetDup
