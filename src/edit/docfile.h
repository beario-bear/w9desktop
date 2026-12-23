#ifndef WEDIT_DOCFILE_H
#define WEDIT_DOCFILE_H
#include <sys/types.h>
#include <sys/stat.h>
#include "textarea.h"
#define DF_OK 0
#define DF_IO (-1)
#define DF_BADTEXT (-2)
#define DF_TOOLARGE (-3)
#define DF_EXISTS (-4)
#define DF_CHANGED (-5)
#define DF_UNSAFE (-6)
#define DF_MISSING (-7)
extern int df_load(), df_save();
extern char *df_message();
#endif
