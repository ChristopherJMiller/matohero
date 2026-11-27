#ifndef APILANG_H
#define APILANG_H

/* The PC's menu text tables (apilang.c; names ours). */

#ifdef __cplusplus
extern "C" {
#endif

extern char *PcKeepDisplayText;
extern char *PcRestoreDisplayText;
extern char *PcAntialiasNames[5];
extern char *PcLangText[2402];
extern int PcCtlCount;
extern char PcCtlBlank1[36];
extern char *PcCtlBackText;
extern char *PcCtlApplyText;
extern char *PcActionNames[312];

#ifdef __cplusplus
}
#endif

#endif
