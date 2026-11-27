#include <stddef.h>

#include "gui/gamemenu/apilang.h"

/* The PC's menu text (names ours): the controls and display screens' strings in each language
 * (PcLangText), the action names (PcActionNames) and the small tables around them. In the
 * original the languages' tables are laid out one after another, each in its own order, so
 * the text is picked by the address of the slot (apiinput.cpp's LT and LA). The strings are
 * UTF-8; the table values are the exe's. */

/* The display options screen's texts: "Keep this display" and "Restore previous display". */
// GLOBAL: BIONICLE 0x60c4f0
char *PcKeepDisplayText = "Keep this display";

// GLOBAL: BIONICLE 0x60c4f4
char *PcRestoreDisplayText = "Restore previous display";

/* The antialiasing choices (the first is the control panel's, set from the language). */
// GLOBAL: BIONICLE 0x60c540
char *PcAntialiasNames[5] = {"             ", "1x", "2x", "4x", "8x"};

/* The language texts: per language the screens' labels, the key names by scan code and the
 * pad and mouse button names. */
// GLOBAL: BIONICLE 0x60c560
char *PcLangText[2402] = {
    // STRING: BIONICLE 0x5d06a4
    "Keep this display",
    // STRING: BIONICLE 0x5d0688
    "Restore previous display",
    "ANTIALIAS",
    // STRING: BIONICLE 0x5d0650
    "Press ENTER to change controller settings",
    "DISABLED",
    // STRING: BIONICLE 0x5d0638
    "PLAYER 1",
    // STRING: BIONICLE 0x5d062c
    "PLAYER 2",
    "ON",
    "OFF",
    "mouse",
    // STRING: BIONICLE 0x5d061c
    "Back",
    // STRING: BIONICLE 0x5d0614
    "Apply",
    // STRING: BIONICLE 0x5d060c
    "MOUSE X",
    // STRING: BIONICLE 0x5d0604
    "MOUSE Y",
    // STRING: BIONICLE 0x5d05fc
    "MOUSE Z",
    // STRING: BIONICLE 0x5d05f0
    "LEFT MOUSE",
    // STRING: BIONICLE 0x5d05e4
    "RIGHT MOUSE",
    // STRING: BIONICLE 0x5d05d4
    "MIDDLE MOUSE",
    // STRING: BIONICLE 0x5d05cc
    "(empty)",
    // STRING: BIONICLE 0x5d05c8
    "ESC",
    "1",
    "2",
    "3",
    "4",
    // STRING: BIONICLE 0x5d05b4
    "5",
    // STRING: BIONICLE 0x5d05b0
    "6",
    // STRING: BIONICLE 0x5d05ac
    "7",
    // STRING: BIONICLE 0x5d05a8
    "8",
    // STRING: BIONICLE 0x5d05a4
    "9",
    "0",
    // STRING: BIONICLE 0x5d0598
    "MINUS",
    // STRING: BIONICLE 0x5d0590
    "EQUALS",
    // STRING: BIONICLE 0x5d0588
    "BACK",
    // STRING: BIONICLE 0x5d0584
    "TAB",
    // STRING: BIONICLE 0x5d0580
    "Q",
    // STRING: BIONICLE 0x5d057c
    "W",
    // STRING: BIONICLE 0x5d0578
    "E",
    // STRING: BIONICLE 0x5d0574
    "R",
    // STRING: BIONICLE 0x5d0570
    "T",
    "Y",
    // STRING: BIONICLE 0x5d0568
    "U",
    // STRING: BIONICLE 0x5d0564
    "I",
    // STRING: BIONICLE 0x5d0560
    "O",
    // STRING: BIONICLE 0x5d055c
    "P",
    // STRING: BIONICLE 0x5d0550
    "LBRACKET",
    // STRING: BIONICLE 0x5d0544
    "RBRACKET",
    // STRING: BIONICLE 0x5d053c
    "ENTER",
    // STRING: BIONICLE 0x5d0534
    "L CTRL",
    "A",
    // STRING: BIONICLE 0x5d0530
    "S",
    // STRING: BIONICLE 0x5d052c
    "D",
    // STRING: BIONICLE 0x5d0528
    "F",
    // STRING: BIONICLE 0x5d0524
    "G",
    // STRING: BIONICLE 0x5d0520
    "H",
    // STRING: BIONICLE 0x5d051c
    "J",
    // STRING: BIONICLE 0x5d0518
    "K",
    // STRING: BIONICLE 0x5d0514
    "L",
    // STRING: BIONICLE 0x5d0508
    "SEMICOLON",
    // STRING: BIONICLE 0x5d04fc
    "APOSTROPHE",
    // STRING: BIONICLE 0x5d04f4
    "GRAVE",
    // STRING: BIONICLE 0x5d04ec
    "L SHIFT",
    // STRING: BIONICLE 0x5d04e8
    "#",
    "Z",
    "X",
    "C",
    // STRING: BIONICLE 0x5d04dc
    "V",
    "B",
    // STRING: BIONICLE 0x5d04d8
    "N",
    // STRING: BIONICLE 0x5d04d4
    "M",
    // STRING: BIONICLE 0x5d04cc
    "COMMA",
    // STRING: BIONICLE 0x5d04c4
    "STOP",
    // STRING: BIONICLE 0x5d04b8
    "FORE SLASH",
    // STRING: BIONICLE 0x5d04b0
    "R SHIFT",
    // STRING: BIONICLE 0x5d04a8
    "MULT",
    // STRING: BIONICLE 0x5d04a0
    "L ALT",
    // STRING: BIONICLE 0x5d0498
    "SPACE",
    // STRING: BIONICLE 0x5d0490
    "CAPLOCK",
    // STRING: BIONICLE 0x5d048c
    "F1",
    // STRING: BIONICLE 0x5d0488
    "F2",
    // STRING: BIONICLE 0x5d0484
    "F3",
    // STRING: BIONICLE 0x5d0480
    "F4",
    // STRING: BIONICLE 0x5d047c
    "F5",
    // STRING: BIONICLE 0x5d0478
    "F6",
    // STRING: BIONICLE 0x5d0474
    "F7",
    // STRING: BIONICLE 0x5d0470
    "F8",
    // STRING: BIONICLE 0x5d046c
    "F9",
    // STRING: BIONICLE 0x5d0468
    "F10",
    // STRING: BIONICLE 0x5d0460
    "NUMLOCK",
    // STRING: BIONICLE 0x5d0454
    "SCROLL LOCK",
    // STRING: BIONICLE 0x5d044c
    "NUM 7",
    // STRING: BIONICLE 0x5d0444
    "NUM 8",
    // STRING: BIONICLE 0x5d043c
    "NUM 9",
    // STRING: BIONICLE 0x5d0430
    "NUM MINUS",
    // STRING: BIONICLE 0x5d0428
    "NUM 4",
    // STRING: BIONICLE 0x5d0420
    "NUM 5",
    // STRING: BIONICLE 0x5d0418
    "NUM 6",
    // STRING: BIONICLE 0x5d0410
    "NUM ADD",
    // STRING: BIONICLE 0x5d0408
    "NUM 1",
    // STRING: BIONICLE 0x5d0400
    "NUM 2",
    // STRING: BIONICLE 0x5d03f8
    "NUM 3",
    // STRING: BIONICLE 0x5d03f0
    "NUM 0",
    // STRING: BIONICLE 0x5d03e4
    "NUM POINT",
    "",
    "",
    // STRING: BIONICLE 0x5d03d8
    "BACKSLASH",
    // STRING: BIONICLE 0x5d03d4
    "F11",
    // STRING: BIONICLE 0x5d03d0
    "F12",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5d03cc
    "F13",
    // STRING: BIONICLE 0x5d03c8
    "F14",
    // STRING: BIONICLE 0x5d03c4
    "F15",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5d03bc
    "KANA",
    "",
    "",
    // STRING: BIONICLE 0x5d03b4
    "ABNT_C1",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5d03ac
    "CONVERT",
    "",
    // STRING: BIONICLE 0x5d03a0
    "NOCONVERT",
    "",
    // STRING: BIONICLE 0x5d039c
    "YEN",
    // STRING: BIONICLE 0x5d0394
    "ABNT_C2",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5d0388
    "NUM EQUAL",
    "",
    "",
    // STRING: BIONICLE 0x5d037c
    "PREVTRACK",
    // STRING: BIONICLE 0x5d0378
    "AT",
    // STRING: BIONICLE 0x5d0370
    "COLON",
    // STRING: BIONICLE 0x5d0364
    "UNDERLINE",
    // STRING: BIONICLE 0x5d035c
    "KANJI",
    "STOP",
    // STRING: BIONICLE 0x5d0358
    "AX",
    // STRING: BIONICLE 0x5d034c
    "UNLABELED",
    "",
    // STRING: BIONICLE 0x5d0340
    "NEXTTRACK",
    "",
    "",
    // STRING: BIONICLE 0x5d0338
    "NUM ENT",
    // STRING: BIONICLE 0x5d032c
    "RGT CTRL",
    "",
    "",
    // STRING: BIONICLE 0x5d0324
    "MUTE",
    // STRING: BIONICLE 0x5d031c
    "CALC",
    // STRING: BIONICLE 0x5d0314
    "PLAY",
    "",
    // STRING: BIONICLE 0x5d0308
    "MEDIASTOP",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5d0300
    "VOLDOWN",
    "",
    // STRING: BIONICLE 0x5d02f8
    "VOLUP",
    "",
    // STRING: BIONICLE 0x5d02f0
    "WEBHOME",
    // STRING: BIONICLE 0x5d02e4
    "NUM COMMA",
    "",
    // STRING: BIONICLE 0x5d02dc
    "NUM DIV",
    "",
    // STRING: BIONICLE 0x5d02d4
    "SYSRQ",
    // STRING: BIONICLE 0x5d02cc
    "RGT ALT",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5d02c4
    "PAUSE",
    "",
    // STRING: BIONICLE 0x5d02bc
    "HOME",
    // STRING: BIONICLE 0x5d02b0
    "UP ARROW",
    // STRING: BIONICLE 0x5d02a8
    "PG UP",
    "",
    // STRING: BIONICLE 0x5d029c
    "LEFT ARROW",
    "",
    // STRING: BIONICLE 0x5d0290
    "RIGHT ARROW",
    "",
    "END",
    // STRING: BIONICLE 0x5d0284
    "DOWN ARROW",
    // STRING: BIONICLE 0x5d027c
    "PG DOWN",
    // STRING: BIONICLE 0x5d0274
    "INSERT",
    // STRING: BIONICLE 0x5d026c
    "DELETE",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5d0264
    "LT WIN",
    // STRING: BIONICLE 0x5d025c
    "RT WIN",
    // STRING: BIONICLE 0x5d0254
    "APPS",
    // STRING: BIONICLE 0x5d024c
    "POWER",
    // STRING: BIONICLE 0x5d0244
    "SLEEP",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5d023c
    "WAKE",
    "",
    // STRING: BIONICLE 0x5d0230
    "WEBSEARCH",
    // STRING: BIONICLE 0x5d0220
    "WEBFAVORITES",
    // STRING: BIONICLE 0x5d0214
    "WEBREFRESH",
    // STRING: BIONICLE 0x5d020c
    "WEBSTOP",
    // STRING: BIONICLE 0x5d0200
    "WEBFORWARD",
    // STRING: BIONICLE 0x5d01f8
    "WEBBACK",
    // STRING: BIONICLE 0x5d01ec
    "MYCOMPUTER",
    // STRING: BIONICLE 0x5d01e4
    "MAIL",
    // STRING: BIONICLE 0x5d01d8
    "MEDIASELECT",
    // STRING: BIONICLE 0x5d01d0
    "J1 LEFT",
    // STRING: BIONICLE 0x5d01c4
    "J1 RIGHT",
    // STRING: BIONICLE 0x5d01bc
    "J1 UP",
    // STRING: BIONICLE 0x5d01b4
    "J1 DOWN",
    // STRING: BIONICLE 0x5d01ac
    "J1 Z UP",
    // STRING: BIONICLE 0x5d01a0
    "J1 Z DOWN",
    // STRING: BIONICLE 0x5d0194
    "J1 Z LEFT",
    // STRING: BIONICLE 0x5d0188
    "J1 Z RIGHT",
    // STRING: BIONICLE 0x5d017c
    "J1 HAT LEFT",
    // STRING: BIONICLE 0x5d016c
    "J1 HAT RIGHT",
    // STRING: BIONICLE 0x5d0160
    "J1 HAT UP",
    // STRING: BIONICLE 0x5d0154
    "J1 HAT DOWN",
    // STRING: BIONICLE 0x5d0144
    "J1 Slider   1",
    // STRING: BIONICLE 0x5d0134
    "J1 Slider   2",
    // STRING: BIONICLE 0x5d0124
    "J1 Slider   3",
    // STRING: BIONICLE 0x5d0114
    "J1 Slider   4",
    // STRING: BIONICLE 0x5d0108
    "J1 Button 1",
    // STRING: BIONICLE 0x5d00fc
    "J1 Button 2",
    // STRING: BIONICLE 0x5d00f0
    "J1 Button 3",
    // STRING: BIONICLE 0x5d00e4
    "J1 Button 4",
    // STRING: BIONICLE 0x5d00d8
    "J1 Button 5",
    // STRING: BIONICLE 0x5d00cc
    "J1 Button 6",
    // STRING: BIONICLE 0x5d00c0
    "J1 Button 7",
    // STRING: BIONICLE 0x5d00b4
    "J1 Button 8",
    // STRING: BIONICLE 0x5d00a8
    "J1 Button 9",
    // STRING: BIONICLE 0x5d0098
    "J1 Button 10",
    // STRING: BIONICLE 0x5d0088
    "J1 Button 11",
    // STRING: BIONICLE 0x5d0078
    "J1 Button 12",
    // STRING: BIONICLE 0x5d0068
    "J1 Button 13",
    // STRING: BIONICLE 0x5d0058
    "J1 Button 14",
    // STRING: BIONICLE 0x5d0048
    "J1 Button 15",
    // STRING: BIONICLE 0x5d0038
    "J1 Button 16",
    // STRING: BIONICLE 0x5d0030
    "J2 LEFT",
    // STRING: BIONICLE 0x5d0024
    "J2 RIGHT",
    // STRING: BIONICLE 0x5d001c
    "J2 UP",
    // STRING: BIONICLE 0x5d0014
    "J2 DOWN",
    // STRING: BIONICLE 0x5d000c
    "J2 Z UP",
    // STRING: BIONICLE 0x5d0000
    "J2 Z DOWN",
    // STRING: BIONICLE 0x5cfff4
    "J2 Z LEFT",
    // STRING: BIONICLE 0x5cffe8
    "J2 Z RIGHT",
    // STRING: BIONICLE 0x5cffdc
    "J2 HAT LEFT",
    // STRING: BIONICLE 0x5cffcc
    "J2 HAT RIGHT",
    // STRING: BIONICLE 0x5cffc0
    "J2 HAT UP",
    // STRING: BIONICLE 0x5cffb4
    "J2 HAT DOWN",
    // STRING: BIONICLE 0x5cffa4
    "J2 Slider   1",
    // STRING: BIONICLE 0x5cff94
    "J2 Slider   2",
    // STRING: BIONICLE 0x5cff84
    "J2 Slider   3",
    // STRING: BIONICLE 0x5cff74
    "J2 Slider   4",
    // STRING: BIONICLE 0x5cff68
    "J2 Button 1",
    // STRING: BIONICLE 0x5cff5c
    "J2 Button 2",
    // STRING: BIONICLE 0x5cff50
    "J2 Button 3",
    // STRING: BIONICLE 0x5cff44
    "J2 Button 4",
    // STRING: BIONICLE 0x5cff38
    "J2 Button 5",
    // STRING: BIONICLE 0x5cff2c
    "J2 Button 6",
    // STRING: BIONICLE 0x5cff20
    "J2 Button 7",
    // STRING: BIONICLE 0x5cff14
    "J2 Button 8",
    // STRING: BIONICLE 0x5cff08
    "J2 Button 9",
    // STRING: BIONICLE 0x5cfef8
    "J2 Button 10",
    // STRING: BIONICLE 0x5cfee8
    "J2 Button 11",
    // STRING: BIONICLE 0x5cfed8
    "J2 Button 12",
    // STRING: BIONICLE 0x5cfec8
    "J2 Button 13",
    // STRING: BIONICLE 0x5cfeb8
    "J2 Button 14",
    // STRING: BIONICLE 0x5cfea8
    "J2 Button 15",
    // STRING: BIONICLE 0x5cfe98
    "J2 Button 16",
    // STRING: BIONICLE 0x5cfe90
    "SANS",
    // STRING: BIONICLE 0x5cfe84
    "JOUEUR 1",
    // STRING: BIONICLE 0x5cfe78
    "JOUEUR 2",
    // STRING: BIONICLE 0x5cfe70
    "AVEC",
    "SANS",
    // STRING: BIONICLE 0x5cfe60
    "ANTIALIASING",
    // STRING: BIONICLE 0x5cfe20
    "Appuyez sur ENTREE pour changer les param\303\250tres de contr\303\264le",
    // STRING: BIONICLE 0x5cfe08
    "Garder ces param\303\250tres",
    // STRING: BIONICLE 0x5cfde8
    "R\303\251tablir anciens param\303\250tres",
    // STRING: BIONICLE 0x5cfddc
    "SOURIS X",
    // STRING: BIONICLE 0x5cfdd0
    "SOURIS Y",
    // STRING: BIONICLE 0x5cfdc4
    "SOURIS Z",
    // STRING: BIONICLE 0x5cfdb4
    "SOURIS GAUCHE",
    // STRING: BIONICLE 0x5cfda4
    "SOURIS DROITE",
    // STRING: BIONICLE 0x5cfd94
    "SOURIS CENTRE",
    // STRING: BIONICLE 0x5cfd8c
    "souris",
    // STRING: BIONICLE 0x5cfd84
    "Retour",
    // STRING: BIONICLE 0x5cfd78
    "Accepter",
    "(empty)",
    // STRING: BIONICLE 0x5cfd70
    "ECHAP",
    "1",
    "2",
    "3",
    "4",
    "5",
    "6",
    "7",
    "8",
    "9",
    "0",
    ")",
    // STRING: BIONICLE 0x5cfd64
    "EGAL",
    // STRING: BIONICLE 0x5cfd5c
    "RET.ARR",
    "TAB",
    "A",
    "Z",
    "E",
    "R",
    "T",
    "Y",
    "U",
    "I",
    "O",
    "P",
    // STRING: BIONICLE 0x5cfd58
    "^",
    // STRING: BIONICLE 0x5cfd54
    "$",
    // STRING: BIONICLE 0x5cfd4c
    "ENTREE",
    // STRING: BIONICLE 0x5cfd44
    "CTRL G",
    "Q",
    "S",
    "D",
    "F",
    "G",
    "H",
    "J",
    "K",
    "L",
    "M",
    // STRING: BIONICLE 0x5cfd40
    "\303\271",
    // STRING: BIONICLE 0x5cfd3c
    "\302\262",
    // STRING: BIONICLE 0x5cfd30
    "MAJ GAUCHE",
    "*",
    "W",
    "X",
    "C",
    "V",
    "B",
    "N",
    // STRING: BIONICLE 0x5cfd24
    "VIRGULE",
    // STRING: BIONICLE 0x5cfd14
    "POINT VIRGULE",
    // STRING: BIONICLE 0x5cfd08
    "DEUX POINTS",
    // STRING: BIONICLE 0x5cfcf4
    "POINT D'EXCLAMATION",
    // STRING: BIONICLE 0x5cfcec
    "MAJ D",
    // STRING: BIONICLE 0x5cfce4
    "FOIS",
    // STRING: BIONICLE 0x5cfcdc
    "ALT G",
    // STRING: BIONICLE 0x5cfcd4
    "ESPACE",
    // STRING: BIONICLE 0x5cfcc8
    "VERR MAJ",
    "F1",
    "F2",
    "F3",
    "F4",
    "F5",
    "F6",
    "F7",
    "F8",
    "F9",
    "F10",
    // STRING: BIONICLE 0x5cfcbc
    "VERR NUM",
    // STRING: BIONICLE 0x5cfcb0
    "ARRET DEFIL",
    // STRING: BIONICLE 0x5cfca8
    "7 NUM",
    // STRING: BIONICLE 0x5cfca0
    "8 NUM",
    // STRING: BIONICLE 0x5cfc98
    "9 NUM",
    // STRING: BIONICLE 0x5cfc8c
    "MOINS NUM",
    // STRING: BIONICLE 0x5cfc84
    "4 NUM",
    // STRING: BIONICLE 0x5cfc7c
    "5 NUM",
    // STRING: BIONICLE 0x5cfc74
    "6 NUM",
    // STRING: BIONICLE 0x5cfc68
    "PLUS NUM",
    // STRING: BIONICLE 0x5cfc60
    "1 NUM",
    // STRING: BIONICLE 0x5cfc58
    "2 NUM",
    // STRING: BIONICLE 0x5cfc50
    "3 NUM",
    // STRING: BIONICLE 0x5cfc48
    "0 NUM",
    // STRING: BIONICLE 0x5cfc3c
    "POINT NUM",
    "",
    "",
    "<",
    "F11",
    "F12",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "F13",
    "F14",
    "F15",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "KANA",
    "",
    "",
    "ABNT_C1",
    "",
    "",
    "",
    "",
    "",
    "CONVERT",
    "",
    "NOCONVERT",
    "",
    "YEN",
    "ABNT_C2",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5cfc2c
    "EGAL NUM",
    "",
    "",
    "PREVTRACK",
    "%",
    "M",
    // STRING: BIONICLE 0x5cfc24
    "\302\260",
    "KANJI",
    "STOP",
    "AX",
    "UNLABELED",
    "",
    "NEXTTRACK",
    "",
    "",
    // STRING: BIONICLE 0x5cfc18
    "ENTR NUM",
    // STRING: BIONICLE 0x5cfc10
    "CTRL D",
    "",
    "",
    "MUTE",
    "CALC",
    "PLAY",
    "",
    "MEDIASTOP",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "VOLDOWN",
    "",
    "VOLUP",
    "",
    // STRING: BIONICLE 0x5cfc0c
    "www",
    "POINT NUM",
    "",
    // STRING: BIONICLE 0x5cfc04
    "DIV NUM",
    "",
    // STRING: BIONICLE 0x5cfbf8
    "IMPR SYST",
    // STRING: BIONICLE 0x5cfbf0
    "ALTGR",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5cfbe4
    "PAUSE ATTN",
    "",
    // STRING: BIONICLE 0x5cfbdc
    "ORIG",
    // STRING: BIONICLE 0x5cfbd4
    "HAUT",
    // STRING: BIONICLE 0x5cfbcc
    "PG HT",
    "",
    // STRING: BIONICLE 0x5cfbc4
    "GAUCHE",
    "",
    // STRING: BIONICLE 0x5cfbbc
    "DROITE",
    "",
    // STRING: BIONICLE 0x5cfbb8
    "FIN",
    // STRING: BIONICLE 0x5cfbb4
    "BAS",
    // STRING: BIONICLE 0x5cfbac
    "PG BAS",
    // STRING: BIONICLE 0x5cfba4
    "INSER",
    // STRING: BIONICLE 0x5cfb9c
    "SUPPR",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5cfb90
    "WINDOWS G",
    // STRING: BIONICLE 0x5cfb84
    "WINDOWS D",
    "APPS",
    "POWER",
    "SLEEP",
    "",
    "",
    "",
    "WAKE",
    "",
    "WEBSEARCH",
    "WEBFAVORITES",
    "WEBREFRESH",
    "WEBSTOP",
    "WEBFORWARD",
    "WEBBACK",
    "MYCOMPUTER",
    "MAIL",
    "MEDIASELECT",
    // STRING: BIONICLE 0x5cfb78
    "J1 GAUCHE",
    // STRING: BIONICLE 0x5cfb6c
    "J1 DROITE",
    // STRING: BIONICLE 0x5cfb64
    "J1 HAUT",
    // STRING: BIONICLE 0x5cfb5c
    "J1 BAS",
    // STRING: BIONICLE 0x5cfb50
    "J1 Z HAUT",
    // STRING: BIONICLE 0x5cfb44
    "J1 Z BAS",
    // STRING: BIONICLE 0x5cfb38
    "J1 Z GAUCHE",
    // STRING: BIONICLE 0x5cfb2c
    "J1 Z DROITE",
    // STRING: BIONICLE 0x5cfb20
    "J1 HAT G",
    // STRING: BIONICLE 0x5cfb14
    "J1 HAT D",
    // STRING: BIONICLE 0x5cfb08
    "J1 HAT HAUT",
    // STRING: BIONICLE 0x5cfafc
    "J1 HAT BAS",
    // STRING: BIONICLE 0x5cfaf0
    "J1 S1 HAUT",
    // STRING: BIONICLE 0x5cfae4
    "J1 S1 BAS",
    // STRING: BIONICLE 0x5cfad8
    "J1 S2 HAUT",
    // STRING: BIONICLE 0x5cfacc
    "J1 S2 BAS",
    // STRING: BIONICLE 0x5cfac0
    "J1 BOUT1",
    // STRING: BIONICLE 0x5cfab4
    "J1 BOUT2",
    // STRING: BIONICLE 0x5cfaa8
    "J1 BOUT3",
    // STRING: BIONICLE 0x5cfa9c
    "J1 BOUT4",
    // STRING: BIONICLE 0x5cfa90
    "J1 BOUT5",
    // STRING: BIONICLE 0x5cfa84
    "J1 BOUT6",
    // STRING: BIONICLE 0x5cfa78
    "J1 BOUT7",
    // STRING: BIONICLE 0x5cfa6c
    "J1 BOUT8",
    // STRING: BIONICLE 0x5cfa60
    "J1 BOUT9",
    // STRING: BIONICLE 0x5cfa54
    "J1 BOUT10",
    // STRING: BIONICLE 0x5cfa48
    "J1 BOUT11",
    // STRING: BIONICLE 0x5cfa3c
    "J1 BOUT12",
    // STRING: BIONICLE 0x5cfa30
    "J1 BOUT13",
    // STRING: BIONICLE 0x5cfa24
    "J1 BOUT14",
    // STRING: BIONICLE 0x5cfa18
    "J1 BOUT15",
    // STRING: BIONICLE 0x5cfa0c
    "J1 BOUT16",
    // STRING: BIONICLE 0x5cfa00
    "J2 GAUCHE",
    // STRING: BIONICLE 0x5cf9f4
    "J2 DROITE",
    // STRING: BIONICLE 0x5cf9ec
    "J2 HAUT",
    // STRING: BIONICLE 0x5cf9e4
    "J2 BAS",
    // STRING: BIONICLE 0x5cf9d8
    "J2 Z HAUT",
    // STRING: BIONICLE 0x5cf9cc
    "J2 Z BAS",
    // STRING: BIONICLE 0x5cf9c0
    "J2 Z GAUCHE",
    // STRING: BIONICLE 0x5cf9b4
    "J2 Z DROITE",
    // STRING: BIONICLE 0x5cf9a8
    "J2 HAT G",
    // STRING: BIONICLE 0x5cf99c
    "J2 HAT D",
    // STRING: BIONICLE 0x5cf990
    "J2 HAT HAUT",
    // STRING: BIONICLE 0x5cf984
    "J2 HAT BAS",
    // STRING: BIONICLE 0x5cf978
    "J2 S1 HAUT",
    // STRING: BIONICLE 0x5cf96c
    "J2 S1 BAS",
    // STRING: BIONICLE 0x5cf960
    "J2 S2 HAUT",
    // STRING: BIONICLE 0x5cf954
    "J2 S2 BAS",
    // STRING: BIONICLE 0x5cf948
    "J2 BOUT1",
    // STRING: BIONICLE 0x5cf93c
    "J2 BOUT2",
    // STRING: BIONICLE 0x5cf930
    "J2 BOUT3",
    // STRING: BIONICLE 0x5cf924
    "J2 BOUT4",
    // STRING: BIONICLE 0x5cf918
    "J2 BOUT5",
    // STRING: BIONICLE 0x5cf90c
    "J2 BOUT6",
    // STRING: BIONICLE 0x5cf900
    "J2 BOUT7",
    // STRING: BIONICLE 0x5cf8f4
    "J2 BOUT8",
    // STRING: BIONICLE 0x5cf8e8
    "J2 BOUT9",
    // STRING: BIONICLE 0x5cf8dc
    "J2 BOUT10",
    // STRING: BIONICLE 0x5cf8d0
    "J2 BOUT11",
    // STRING: BIONICLE 0x5cf8c4
    "J2 BOUT12",
    // STRING: BIONICLE 0x5cf8b8
    "J2 BOUT13",
    // STRING: BIONICLE 0x5cf8ac
    "J2 BOUT14",
    // STRING: BIONICLE 0x5cf8a0
    "J2 BOUT15",
    // STRING: BIONICLE 0x5cf894
    "J2 BOUT16",
    // STRING: BIONICLE 0x5cf890
    "S\303\254",
    "No",
    // STRING: BIONICLE 0x5cf87c
    "DISABILITATO",
    // STRING: BIONICLE 0x5cf870
    "GIOCATORE 1",
    // STRING: BIONICLE 0x5cf864
    "GIOCATORE 2",
    "MOUSE X",
    "MOUSE Y",
    "MOUSE Z",
    // STRING: BIONICLE 0x5cf854
    "SINISTRO MOUSE",
    // STRING: BIONICLE 0x5cf844
    "DESTRO MOUSE",
    // STRING: BIONICLE 0x5cf834
    "CENTRALE MOUSE",
    "ANTIALIAS",
    // STRING: BIONICLE 0x5cf7fc
    "Premi INVIO per cambiare le impostazioni dei comandi",
    "mouse",
    // STRING: BIONICLE 0x5cf7f0
    "Indietro",
    // STRING: BIONICLE 0x5cf7e8
    "Accetta",
    // STRING: BIONICLE 0x5cf7cc
    "Mantieni impostazioni video",
    // STRING: BIONICLE 0x5cf7ac
    "Ripristina impostazioni video",
    // STRING: BIONICLE 0x5cf7a4
    "(EMPTY)",
    "ESC",
    "1",
    "2",
    "3",
    "4",
    "5",
    "6",
    "7",
    "8",
    "9",
    "0",
    // STRING: BIONICLE 0x5cf7a0
    "'",
    // STRING: BIONICLE 0x5cf79c
    "\303\254",
    // STRING: BIONICLE 0x5cf790
    "INDIETRO",
    "TAB",
    "Q",
    "W",
    "E",
    "R",
    "T",
    "Y",
    "U",
    "I",
    "O",
    "P",
    // STRING: BIONICLE 0x5cf78c
    "\303\250",
    "+",
    // STRING: BIONICLE 0x5cf784
    "INVIO",
    // STRING: BIONICLE 0x5cf77c
    "CTRL SX",
    "A",
    "S",
    "D",
    "F",
    "G",
    "H",
    "J",
    "K",
    "L",
    // STRING: BIONICLE 0x5cf778
    "\303\262",
    // STRING: BIONICLE 0x5cf774
    "\303\240",
    "\\",
    "<",
    "\303\271",
    "Z",
    "X",
    "C",
    "V",
    "B",
    "N",
    "M",
    ",",
    ".",
    "-",
    // STRING: BIONICLE 0x5cf75c
    "MAIUSC DX",
    // STRING: BIONICLE 0x5cf754
    "ASTER.",
    // STRING: BIONICLE 0x5cf74c
    "ALT SX",
    // STRING: BIONICLE 0x5cf744
    "SPAZIO",
    // STRING: BIONICLE 0x5cf738
    "BLOC MAIUSC",
    "F1",
    "F2",
    "F3",
    "F4",
    "F5",
    "F6",
    "F7",
    "F8",
    "F9",
    "F10",
    // STRING: BIONICLE 0x5cf72c
    "BLOC NUM",
    // STRING: BIONICLE 0x5cf720
    "BLOC SCORR",
    // STRING: BIONICLE 0x5cf714
    "TASTNUM 7",
    // STRING: BIONICLE 0x5cf708
    "TASTNUM 8",
    // STRING: BIONICLE 0x5cf6fc
    "TASTNUM 9",
    // STRING: BIONICLE 0x5cf6f0
    "TASTNUM -",
    // STRING: BIONICLE 0x5cf6e4
    "TASTNUM 4",
    // STRING: BIONICLE 0x5cf6d8
    "TASTNUM 5",
    // STRING: BIONICLE 0x5cf6cc
    "TASTNUM 6",
    // STRING: BIONICLE 0x5cf6c0
    "TASTNUM +",
    // STRING: BIONICLE 0x5cf6b4
    "TASTNUM 1",
    // STRING: BIONICLE 0x5cf6a8
    "TASTNUM 2",
    // STRING: BIONICLE 0x5cf69c
    "TASTNUM 3",
    // STRING: BIONICLE 0x5cf690
    "TASTNUM 0",
    // STRING: BIONICLE 0x5cf684
    "TASTNUM .",
    "",
    "",
    "<",
    "F11",
    "F12",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "F13",
    "F14",
    "F15",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "KANA",
    "",
    "",
    "ABNT_C1",
    "",
    "",
    "",
    "",
    "",
    "CONVERT",
    "",
    "NOCONVERT",
    "",
    "YEN",
    "ABNT_C2",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5cf678
    "TASTNUM =",
    "",
    "",
    "PREVTRACK",
    "AT",
    ":",
    "_",
    "KANJI",
    "STOP",
    "AX",
    "UNLABELED",
    "",
    "NEXTTRACK",
    "",
    "",
    // STRING: BIONICLE 0x5cf660
    "TASTNUM INVIO",
    // STRING: BIONICLE 0x5cf658
    "CTRL DX",
    "",
    "",
    "MUTE",
    "CALC",
    "PLAY",
    "",
    "MEDIASTOP",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5cf64c
    "VOL GI\303\231",
    "",
    // STRING: BIONICLE 0x5cf644
    "VOL SU",
    "",
    "WEBHOME",
    // STRING: BIONICLE 0x5cf638
    "TASTNUM ,",
    "",
    // STRING: BIONICLE 0x5cf62c
    "TASTNUM /",
    "",
    // STRING: BIONICLE 0x5cf624
    "RSIST",
    // STRING: BIONICLE 0x5cf61c
    "ALT DX",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5cf614
    "PAUSA",
    "",
    "HOME",
    // STRING: BIONICLE 0x5cf608
    "FRECCIA SU",
    // STRING: BIONICLE 0x5cf600
    "PAGSU",
    "",
    // STRING: BIONICLE 0x5cf5f4
    "FRECCIA SX",
    "",
    // STRING: BIONICLE 0x5cf5e8
    "FRECCIA DX",
    "",
    // STRING: BIONICLE 0x5cf5e0
    "FINE",
    // STRING: BIONICLE 0x5cf5d0
    "FRECCIA GI\303\231",
    // STRING: BIONICLE 0x5cf5c8
    "PAGGI\303\231",
    // STRING: BIONICLE 0x5cf5c4
    "INS",
    // STRING: BIONICLE 0x5cf5bc
    "CANC",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5cf5ac
    "TASTO WIN SX",
    // STRING: BIONICLE 0x5cf59c
    "TASTO WIN DX",
    "APPS",
    "POWER",
    "SLEEP",
    "",
    "",
    "",
    "WAKE",
    "",
    "WEBSEARCH",
    "WEBFAVORITES",
    "WEBREFRESH",
    "WEBSTOP",
    "WEBFORWARD",
    "WEBBACK",
    "MYCOMPUTER",
    "MAIL",
    "MEDIASELECT",
    // STRING: BIONICLE 0x5cf590
    "J1 SINISTRA",
    // STRING: BIONICLE 0x5cf584
    "J1 DESTRA",
    // STRING: BIONICLE 0x5cf57c
    "J1 SU",
    // STRING: BIONICLE 0x5cf574
    "J1 GI\303\231",
    // STRING: BIONICLE 0x5cf56c
    "J1 Z SU",
    // STRING: BIONICLE 0x5cf560
    "J1 Z GI\303\231",
    // STRING: BIONICLE 0x5cf550
    "J1 Z SINISTRA",
    // STRING: BIONICLE 0x5cf544
    "J1 Z DESTRA",
    // STRING: BIONICLE 0x5cf534
    "J1 HAT SINISTRA",
    // STRING: BIONICLE 0x5cf524
    "J1 HAT DESTRA",
    // STRING: BIONICLE 0x5cf518
    "J1 HAT SU",
    // STRING: BIONICLE 0x5cf50c
    "J1 HAT GI\303\231",
    // STRING: BIONICLE 0x5cf500
    "J1 S1 SU",
    // STRING: BIONICLE 0x5cf4f4
    "J1 S1 GI\303\231",
    // STRING: BIONICLE 0x5cf4e8
    "J1 S2 SU",
    // STRING: BIONICLE 0x5cf4dc
    "J1 S2 GI\303\231",
    // STRING: BIONICLE 0x5cf4d0
    "J1 PULS1",
    // STRING: BIONICLE 0x5cf4c4
    "J1 PULS2",
    // STRING: BIONICLE 0x5cf4b8
    "J1 PULS3",
    // STRING: BIONICLE 0x5cf4ac
    "J1 PULS4",
    // STRING: BIONICLE 0x5cf4a0
    "J1 PULS5",
    // STRING: BIONICLE 0x5cf494
    "J1 PULS6",
    // STRING: BIONICLE 0x5cf488
    "J1 PULS7",
    // STRING: BIONICLE 0x5cf47c
    "J1 PULS8",
    // STRING: BIONICLE 0x5cf470
    "J1 PULS9",
    // STRING: BIONICLE 0x5cf464
    "J1 PULS10",
    // STRING: BIONICLE 0x5cf458
    "J1 PULS11",
    // STRING: BIONICLE 0x5cf44c
    "J1 PULS12",
    // STRING: BIONICLE 0x5cf440
    "J1 PULS13",
    // STRING: BIONICLE 0x5cf434
    "J1 PULS14",
    // STRING: BIONICLE 0x5cf428
    "J1 PULS15",
    // STRING: BIONICLE 0x5cf41c
    "J1 PULS16",
    // STRING: BIONICLE 0x5cf410
    "J2 SINISTRA",
    // STRING: BIONICLE 0x5cf404
    "J2 DESTRA",
    // STRING: BIONICLE 0x5cf3fc
    "J2 SU",
    // STRING: BIONICLE 0x5cf3f4
    "J2 GI\303\231",
    // STRING: BIONICLE 0x5cf3ec
    "J2 Z SU",
    // STRING: BIONICLE 0x5cf3e0
    "J2 Z GI\303\231",
    // STRING: BIONICLE 0x5cf3d0
    "J2 Z SINISTRA",
    // STRING: BIONICLE 0x5cf3c4
    "J2 Z DESTRA",
    // STRING: BIONICLE 0x5cf3b4
    "J2 HAT SINISTRA",
    // STRING: BIONICLE 0x5cf3a4
    "J2 HAT DESTRA",
    // STRING: BIONICLE 0x5cf398
    "J2 HAT SU",
    // STRING: BIONICLE 0x5cf38c
    "J2 H\006T GI\303\231",
    // STRING: BIONICLE 0x5cf380
    "J2 S1 SU",
    // STRING: BIONICLE 0x5cf374
    "J2 S1 GI\303\231",
    // STRING: BIONICLE 0x5cf368
    "J2 S2 SU",
    // STRING: BIONICLE 0x5cf35c
    "J2 S2 GI\303\231",
    // STRING: BIONICLE 0x5cf350
    "J2 PULS1",
    // STRING: BIONICLE 0x5cf344
    "J2 PULS2",
    // STRING: BIONICLE 0x5cf338
    "J2 PULS3",
    // STRING: BIONICLE 0x5cf32c
    "J2 PULS4",
    // STRING: BIONICLE 0x5cf320
    "J2 PULS5",
    // STRING: BIONICLE 0x5cf314
    "J2 PULS6",
    // STRING: BIONICLE 0x5cf308
    "J2 PULS7",
    // STRING: BIONICLE 0x5cf2fc
    "J2 PULS8",
    // STRING: BIONICLE 0x5cf2f0
    "J2 PULS9",
    // STRING: BIONICLE 0x5cf2e4
    "J2 PULS10",
    // STRING: BIONICLE 0x5cf2d8
    "J2 PULS11",
    // STRING: BIONICLE 0x5cf2cc
    "J2 PULS12",
    // STRING: BIONICLE 0x5cf2c0
    "J2 PULS13",
    // STRING: BIONICLE 0x5cf2b4
    "J2 PULS14",
    // STRING: BIONICLE 0x5cf2a8
    "J2 PULS15",
    // STRING: BIONICLE 0x5cf29c
    "J2 PULS16",
    // STRING: BIONICLE 0x5cf298
    "Ein",
    // STRING: BIONICLE 0x5cf294
    "Aus",
    // STRING: BIONICLE 0x5cf288
    "DEAKTIVIERT",
    // STRING: BIONICLE 0x5cf27c
    "SPIELER 1",
    // STRING: BIONICLE 0x5cf270
    "SPIELER 2",
    // STRING: BIONICLE 0x5cf268
    "MAUS X",
    // STRING: BIONICLE 0x5cf260
    "MAUS Y",
    // STRING: BIONICLE 0x5cf258
    "MAUS Z",
    // STRING: BIONICLE 0x5cf24c
    "L MAUSTASTE",
    // STRING: BIONICLE 0x5cf240
    "R MAUSTASTE",
    // STRING: BIONICLE 0x5cf234
    "M MAUSTASTE",
    // STRING: BIONICLE 0x5cf22c
    "maus",
    // STRING: BIONICLE 0x5cf224
    "Zur\303\274ck",
    // STRING: BIONICLE 0x5cf218
    "Annehmen",
    // STRING: BIONICLE 0x5cf1f8
    "Diese Einstellung beibehalten",
    "Diese Einstellung beibehalten",
    "ANTIALIAS",
    // STRING: BIONICLE 0x5cf1c4
    "Dr\303\274cke ENTER, um Kontrollereinstellungen zu \303\244nder",
    // STRING: BIONICLE 0x5cf1bc
    "(LEER)",
    "ESC",
    "1",
    "2",
    "3",
    "4",
    "5",
    "6",
    "7",
    "8",
    "9",
    "0",
    // STRING: BIONICLE 0x5cf1b8
    "\303\237",
    "+",
    // STRING: BIONICLE 0x5cf1ac
    "R\303\234CKTASTE",
    "TAB",
    "Q",
    "W",
    "E",
    "R",
    "T",
    "Z",
    "U",
    "I",
    "O",
    "P",
    // STRING: BIONICLE 0x5cf1a8
    "\303\234",
    "+",
    // STRING: BIONICLE 0x5cf1a0
    "EINGABE",
    // STRING: BIONICLE 0x5cf194
    "STRG LINKS",
    "A",
    "S",
    "D",
    "F",
    "G",
    "H",
    "J",
    "K",
    "L",
    // STRING: BIONICLE 0x5cf190
    "\303\226",
    // STRING: BIONICLE 0x5cf18c
    "\303\204",
    "^",
    // STRING: BIONICLE 0x5cf180
    "UMSCH LINKS",
    "#",
    "Y",
    "X",
    "C",
    "V",
    "B",
    "N",
    "M",
    ",",
    ".",
    "-",
    // STRING: BIONICLE 0x5cf170
    "UMSCH RECHTS",
    // STRING: BIONICLE 0x5cf168
    "NUM *",
    // STRING: BIONICLE 0x5cf15c
    "ALT LINKS",
    // STRING: BIONICLE 0x5cf150
    "LEERTASTE",
    // STRING: BIONICLE 0x5cf140
    "FESTSTELLTASTE",
    "F1",
    "F2",
    "F3",
    "F4",
    "F5",
    "F6",
    "F7",
    "F8",
    "F9",
    "F10",
    // STRING: BIONICLE 0x5cf13c
    "NUM",
    // STRING: BIONICLE 0x5cf134
    "ROLLEN",
    "NUM 7",
    "NUM 8",
    "NUM 9",
    // STRING: BIONICLE 0x5cf12c
    "NUM -",
    "NUM 4",
    "NUM 5",
    "NUM 6",
    // STRING: BIONICLE 0x5cf124
    "NUM +",
    "NUM 1",
    "NUM 2",
    "NUM 3",
    "NUM 0",
    // STRING: BIONICLE 0x5cf11c
    "NUM ,",
    "",
    "",
    "<",
    "F11",
    "F12",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "F13",
    "F14",
    "F15",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "KANA",
    "",
    "",
    "ABNT_C1",
    "",
    "",
    "",
    "",
    "",
    "CONVERT",
    "",
    "NOCONVERT",
    "",
    "YEN",
    "ABNT_C2",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "NUM EQUAL",
    "",
    "",
    "PREVTRACK",
    // STRING: BIONICLE 0x5cf118
    "\303\244",
    // STRING: BIONICLE 0x5cf114
    "\303\266",
    "\077",
    "KANJI",
    "STOP",
    "AX",
    // STRING: BIONICLE 0x5cf104
    "UNBENANNT",
    "",
    "NEXTTRACK",
    "",
    "",
    // STRING: BIONICLE 0x5cf0f8
    "NUM EINGABE",
    // STRING: BIONICLE 0x5cf0ec
    "STRG RECHTS",
    "",
    "",
    "MUTE",
    "CALC",
    "PLAY",
    "",
    "MEDIASTOP",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "VOLDOWN",
    "",
    "VOLUP",
    "",
    "WEBHOME",
    "NUM ,",
    "",
    // STRING: BIONICLE 0x5cf0e4
    "NUM /",
    "",
    "SYSRQ",
    // STRING: BIONICLE 0x5cf0d8
    "ALT RECHTS",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "PAUSE",
    "",
    // STRING: BIONICLE 0x5cf0d0
    "Pos1",
    // STRING: BIONICLE 0x5cf0c4
    "PFEIL OBEN",
    // STRING: BIONICLE 0x5cf0b8
    "BILD AUF",
    "",
    // STRING: BIONICLE 0x5cf0ac
    "PFEIL LINKS",
    "",
    // STRING: BIONICLE 0x5cf09c
    "PFEIL RECHTS",
    "",
    // STRING: BIONICLE 0x5cf094
    "ENDE",
    // STRING: BIONICLE 0x5cf088
    "PFEIL UNTEN",
    // STRING: BIONICLE 0x5cf080
    "BILD AB",
    // STRING: BIONICLE 0x5cf078
    "EINFG",
    // STRING: BIONICLE 0x5cf070
    "ENTF",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5cf060
    "WIN-TASTE LINKS",
    // STRING: BIONICLE 0x5cf04c
    "WIN-TASTE RECHTS",
    "APPS",
    "POWER",
    "SLEEP",
    "",
    "",
    "",
    "WAKE",
    "",
    "WEBSEARCH",
    "WEBFAVORITES",
    "WEBREFRESH",
    "WEBSTOP",
    "WEBFORWARD",
    "WEBBACK",
    "MYCOMPUTER",
    "MAIL",
    "MEDIASELECT",
    // STRING: BIONICLE 0x5cf040
    "J1 LINKS",
    // STRING: BIONICLE 0x5cf034
    "J1 RECHTS",
    // STRING: BIONICLE 0x5cf02c
    "J1 HOCH",
    // STRING: BIONICLE 0x5cf020
    "J1 RUNTER",
    // STRING: BIONICLE 0x5cf010
    "J1 Z-Achse HOCH",
    // STRING: BIONICLE 0x5ceffc
    "J1 Z-Achse RUNTER",
    // STRING: BIONICLE 0x5cefe8
    "J1 Z-Achse LINKS",
    // STRING: BIONICLE 0x5cefd4
    "J1 Z-Achse RECHTS",
    // STRING: BIONICLE 0x5cefc4
    "J1 HAT LINKS",
    // STRING: BIONICLE 0x5cefb4
    "J1 HAT RECHTS",
    // STRING: BIONICLE 0x5cefa8
    "J1 HAT HOCH",
    // STRING: BIONICLE 0x5cef98
    "J1 HAT RUNTER",
    // STRING: BIONICLE 0x5cef8c
    "J1 S1 HOCH",
    // STRING: BIONICLE 0x5cef7c
    "J1 S1 RUNTER",
    // STRING: BIONICLE 0x5cef70
    "J1 S2 HOCH",
    // STRING: BIONICLE 0x5cef60
    "J1 S2 RUNTER",
    // STRING: BIONICLE 0x5cef54
    "J1 TASTE 1",
    // STRING: BIONICLE 0x5cef48
    "J1 TASTE 2",
    // STRING: BIONICLE 0x5cef3c
    "J1 TASTE 3",
    // STRING: BIONICLE 0x5cef30
    "J1 TASTE 4",
    // STRING: BIONICLE 0x5cef24
    "J1 TASTE 5",
    // STRING: BIONICLE 0x5cef18
    "J1 TASTE 6",
    // STRING: BIONICLE 0x5cef0c
    "J1 TASTE 7",
    // STRING: BIONICLE 0x5cef00
    "J1 TASTE 8",
    // STRING: BIONICLE 0x5ceef4
    "J1 TASTE 9",
    // STRING: BIONICLE 0x5ceee8
    "J1 TASTE 10",
    // STRING: BIONICLE 0x5ceedc
    "J1 TASTE 11",
    // STRING: BIONICLE 0x5ceed0
    "J1 TASTE 12",
    // STRING: BIONICLE 0x5ceec4
    "J1 TASTE 13",
    // STRING: BIONICLE 0x5ceeb8
    "J1 TASTE 14",
    // STRING: BIONICLE 0x5ceeac
    "J1 TASTE 15",
    // STRING: BIONICLE 0x5ceea0
    "J1 TASTE 16",
    // STRING: BIONICLE 0x5cee94
    "J2 LINKS",
    // STRING: BIONICLE 0x5cee88
    "J2 RECHTS",
    // STRING: BIONICLE 0x5cee80
    "J2 HOCH",
    // STRING: BIONICLE 0x5cee74
    "J2 RUNTER",
    // STRING: BIONICLE 0x5cee64
    "J2 Z-Achse HOCH",
    // STRING: BIONICLE 0x5cee50
    "J2 Z-Achse RUNTER",
    // STRING: BIONICLE 0x5cee3c
    "J2 Z-Achse LINKS",
    // STRING: BIONICLE 0x5cee28
    "J2 Z-Achse RECHTS",
    // STRING: BIONICLE 0x5cee18
    "J2 HAT LINKS",
    // STRING: BIONICLE 0x5cee08
    "J2 HAT RECHTS",
    // STRING: BIONICLE 0x5cedfc
    "J2 HAT HOCH",
    // STRING: BIONICLE 0x5cedec
    "J2 HAT RUNTER",
    // STRING: BIONICLE 0x5cede0
    "J2 S1 HOCH",
    // STRING: BIONICLE 0x5cedd0
    "J2 S1 RUNTER",
    // STRING: BIONICLE 0x5cedc4
    "J2 S2 HOCH",
    // STRING: BIONICLE 0x5cedb4
    "J2 S2 RUNTER",
    // STRING: BIONICLE 0x5ceda8
    "J2 TASTE 1",
    // STRING: BIONICLE 0x5ced9c
    "J2 TASTE 2",
    // STRING: BIONICLE 0x5ced90
    "J2 TASTE 3",
    // STRING: BIONICLE 0x5ced84
    "J2 TASTE 4",
    // STRING: BIONICLE 0x5ced78
    "J2 TASTE 5",
    // STRING: BIONICLE 0x5ced6c
    "J2 TASTE 6",
    // STRING: BIONICLE 0x5ced60
    "J2 TASTE 7",
    // STRING: BIONICLE 0x5ced54
    "J2 TASTE 8",
    // STRING: BIONICLE 0x5ced48
    "J2 TASTE 9",
    // STRING: BIONICLE 0x5ced3c
    "J2 TASTE 10",
    // STRING: BIONICLE 0x5ced30
    "J2 TASTE 11",
    // STRING: BIONICLE 0x5ced24
    "J2 TASTE 12",
    // STRING: BIONICLE 0x5ced18
    "J2 TASTE 13",
    // STRING: BIONICLE 0x5ced0c
    "J2 TASTE 14",
    // STRING: BIONICLE 0x5ced00
    "J2 TASTE 15",
    // STRING: BIONICLE 0x5cecf4
    "J2 TASTE 16",
    // STRING: BIONICLE 0x5cece8
    "DESACTIVADO",
    // STRING: BIONICLE 0x5cecdc
    "JUGADOR 1",
    // STRING: BIONICLE 0x5cecd0
    "JUGADOR 2",
    // STRING: BIONICLE 0x5cecc4
    "RAT\303\223N X",
    // STRING: BIONICLE 0x5cecb8
    "RAT\303\223N Y",
    // STRING: BIONICLE 0x5cecac
    "RAT\303\223N Z",
    // STRING: BIONICLE 0x5ceca0
    "RAT\303\223N IZDO",
    // STRING: BIONICLE 0x5cec94
    "RAT\303\223N DCHO",
    // STRING: BIONICLE 0x5cec88
    "RAT\303\223N CENT",
    // STRING: BIONICLE 0x5cec80
    "rat\303\263n",
    // STRING: BIONICLE 0x5cec78
    "Atr\303\241s",
    // STRING: BIONICLE 0x5cec70
    "Aceptar",
    // STRING: BIONICLE 0x5cec50
    "Mantener esta visualizaci\303\263n",
    // STRING: BIONICLE 0x5cec2c
    "Restablecer visualizaci\303\263n anterior",
    "ANTIALIAS",
    // STRING: BIONICLE 0x5cebf0
    "Pulsa INTRO para cambiar la configuraci\303\263n de los controles",
    // STRING: BIONICLE 0x5cebec
    "S\303\215",
    "NO",
    // STRING: BIONICLE 0x5cebdc
    "(VAC\303\215O)",
    "ESC",
    "1",
    "2",
    "3",
    "4",
    "5",
    "6",
    "7",
    "8",
    "9",
    "0",
    "'",
    // STRING: BIONICLE 0x5cebd8
    "\302\241",
    // STRING: BIONICLE 0x5cebd0
    "RETRO.",
    "TAB",
    "Q",
    "W",
    "E",
    "R",
    "T",
    "Y",
    "U",
    "I",
    "O",
    "P",
    // STRING: BIONICLE 0x5cebcc
    "`",
    "+",
    "INTRO",
    // STRING: BIONICLE 0x5cebb4
    "CONTROL IZQ.",
    "A",
    "S",
    "D",
    "F",
    "G",
    "H",
    "J",
    "K",
    "L",
    // STRING: BIONICLE 0x5cebb0
    "\303\261",
    // STRING: BIONICLE 0x5cebac
    "\302\264",
    // STRING: BIONICLE 0x5ceba8
    "\302\272",
    // STRING: BIONICLE 0x5ceb9c
    "MAY\303\232S IZQ.",
    // STRING: BIONICLE 0x5ceb98
    "\303\247",
    "Z",
    "X",
    "C",
    "V",
    "B",
    "N",
    "M",
    // STRING: BIONICLE 0x5ceb90
    "COMA",
    // STRING: BIONICLE 0x5ceb88
    "PUNTO",
    "-",
    // STRING: BIONICLE 0x5ceb7c
    "MAY\303\232S DER.",
    "MULT",
    // STRING: BIONICLE 0x5ceb70
    "ALT IZQ.",
    // STRING: BIONICLE 0x5ceb68
    "ESPACIO",
    // STRING: BIONICLE 0x5ceb5c
    "BLOQ MAY\303\232S",
    "F1",
    "F2",
    "F3",
    "F4",
    "F5",
    "F6",
    "F7",
    "F8",
    "F9",
    "F10",
    // STRING: BIONICLE 0x5ceb50
    "BLOQ N\303\232M",
    // STRING: BIONICLE 0x5ceb44
    "BLOQ DESPL",
    // STRING: BIONICLE 0x5ceb3c
    "N\303\232M 7",
    // STRING: BIONICLE 0x5ceb34
    "N\303\232M 8",
    // STRING: BIONICLE 0x5ceb2c
    "N\303\232M 9",
    // STRING: BIONICLE 0x5ceb20
    "N\303\232M MENOS",
    // STRING: BIONICLE 0x5ceb18
    "N\303\232M 4",
    // STRING: BIONICLE 0x5ceb10
    "N\303\232M 5",
    // STRING: BIONICLE 0x5ceb08
    "N\303\232M 6",
    // STRING: BIONICLE 0x5ceafc
    "N\303\232M M\303\201S",
    // STRING: BIONICLE 0x5ceaf4
    "N\303\232M 1",
    // STRING: BIONICLE 0x5ceaec
    "N\303\232M 2",
    // STRING: BIONICLE 0x5ceae4
    "N\303\232M 3",
    // STRING: BIONICLE 0x5ceadc
    "N\303\232M 0",
    // STRING: BIONICLE 0x5cead0
    "N\303\232M PUNTO",
    "",
    "",
    "<",
    "F11",
    "F12",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "F13",
    "F14",
    "F15",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "KANA",
    "",
    "",
    "ABNT_C1",
    "",
    "",
    "",
    "",
    "",
    "CONVERT",
    "",
    "NOCONVERT",
    "",
    "YEN",
    "ABNT_C2",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5ceac4
    "N\303\232M IGUAL",
    "",
    "",
    // STRING: BIONICLE 0x5ceab8
    "PISTA ANT",
    // STRING: BIONICLE 0x5ceab0
    "ARROBA",
    // STRING: BIONICLE 0x5ceaa4
    "DOS PUNTOS",
    // STRING: BIONICLE 0x5cea98
    "SUBRAYAR",
    "KANJI",
    // STRING: BIONICLE 0x5cea90
    "DETENER",
    "AX",
    "UNLABELED",
    "",
    // STRING: BIONICLE 0x5cea84
    "PISTA SIG",
    "",
    "",
    // STRING: BIONICLE 0x5cea78
    "N\303\232M INT",
    // STRING: BIONICLE 0x5cea6c
    "CTRL DCHA",
    "",
    "",
    // STRING: BIONICLE 0x5cea60
    "SILENCIO",
    "CALC",
    // STRING: BIONICLE 0x5cea58
    "REPROD",
    "",
    "DETENER",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5cea4c
    "VOL ABAJ",
    "",
    // STRING: BIONICLE 0x5cea40
    "VOL ARRI",
    "",
    // STRING: BIONICLE 0x5cea34
    "INICIOWEB",
    // STRING: BIONICLE 0x5cea28
    "N\303\232M COMA",
    "",
    // STRING: BIONICLE 0x5cea1c
    "N\303\232M DIV",
    "",
    // STRING: BIONICLE 0x5cea14
    "PETSIS",
    // STRING: BIONICLE 0x5cea08
    "ALT DCHA",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "PAUSA",
    "",
    // STRING: BIONICLE 0x5cea00
    "INICIO",
    // STRING: BIONICLE 0x5ce9f4
    "FLECHA ARR",
    // STRING: BIONICLE 0x5ce9ec
    "RE P\303\201G",
    "",
    // STRING: BIONICLE 0x5ce9e0
    "FLECHA IZDA",
    "",
    // STRING: BIONICLE 0x5ce9d4
    "FLECHA DCHA",
    "",
    "FIN",
    // STRING: BIONICLE 0x5ce9c4
    "FLECHA ABAJO",
    // STRING: BIONICLE 0x5ce9bc
    "AV P\303\201G",
    "INSERT",
    // STRING: BIONICLE 0x5ce9b4
    "SUPR",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5ce9ac
    "WIN ID",
    "RT WIN",
    "APPS",
    "POWER",
    "SLEEP",
    "",
    "",
    "",
    "WAKE",
    "",
    "WEBSEARCH",
    "WEBFAVORITES",
    "WEBREFRESH",
    "WEBSTOP",
    "WEBFORWARD",
    "WEBBACK",
    "MYCOMPUTER",
    "MAIL",
    "MEDIASELECT",
    // STRING: BIONICLE 0x5ce9a4
    "J1 IZDA",
    // STRING: BIONICLE 0x5ce99c
    "J1 DCHA",
    // STRING: BIONICLE 0x5ce994
    "J1 ARR",
    // STRING: BIONICLE 0x5ce988
    "J1 ABAJO",
    // STRING: BIONICLE 0x5ce97c
    "J1 Z ARR",
    // STRING: BIONICLE 0x5ce970
    "J1 Z ABJ",
    // STRING: BIONICLE 0x5ce964
    "J1 Z IZDA",
    // STRING: BIONICLE 0x5ce958
    "J1 Z DCHA",
    // STRING: BIONICLE 0x5ce948
    "J1 MOV. IZDA",
    // STRING: BIONICLE 0x5ce938
    "J1 MOV. DCHA",
    // STRING: BIONICLE 0x5ce92c
    "J1 MOV. ARR",
    // STRING: BIONICLE 0x5ce920
    "J1 MOV. ABJ",
    // STRING: BIONICLE 0x5ce910
    "J1 S1 ARRIBA",
    // STRING: BIONICLE 0x5ce904
    "J1 S1 ABJ",
    // STRING: BIONICLE 0x5ce8f4
    "J1 S2 ARRIBA",
    // STRING: BIONICLE 0x5ce8e8
    "J1 S2 ABJ",
    // STRING: BIONICLE 0x5ce8e0
    "J1 BOT1",
    // STRING: BIONICLE 0x5ce8d8
    "J1 BOT2",
    // STRING: BIONICLE 0x5ce8d0
    "J1 BOT3",
    // STRING: BIONICLE 0x5ce8c8
    "J1 BOT4",
    // STRING: BIONICLE 0x5ce8c0
    "J1 BOT5",
    // STRING: BIONICLE 0x5ce8b8
    "J1 BOT6",
    // STRING: BIONICLE 0x5ce8b0
    "J1 BOT7",
    // STRING: BIONICLE 0x5ce8a8
    "J1 BOT8",
    // STRING: BIONICLE 0x5ce8a0
    "J1 BOT9",
    // STRING: BIONICLE 0x5ce894
    "J1 BOT10",
    // STRING: BIONICLE 0x5ce888
    "J1 BOT11",
    // STRING: BIONICLE 0x5ce87c
    "J1 BOT12",
    // STRING: BIONICLE 0x5ce870
    "J1 BOT13",
    // STRING: BIONICLE 0x5ce864
    "J1 BOT14",
    // STRING: BIONICLE 0x5ce858
    "J1 BOT15",
    // STRING: BIONICLE 0x5ce84c
    "J1 BOT16",
    // STRING: BIONICLE 0x5ce844
    "J2 IZDA",
    // STRING: BIONICLE 0x5ce83c
    "J2 DCHA",
    // STRING: BIONICLE 0x5ce830
    "J2 ARRIBA",
    // STRING: BIONICLE 0x5ce824
    "J2 ABAJO",
    // STRING: BIONICLE 0x5ce818
    "J2 Z ARRIBA",
    // STRING: BIONICLE 0x5ce80c
    "J2 Z ABAJO",
    // STRING: BIONICLE 0x5ce800
    "J2 Z IZDA",
    // STRING: BIONICLE 0x5ce7f4
    "J2 Z DCHA",
    // STRING: BIONICLE 0x5ce7e4
    "J2 MOV. IZDA",
    // STRING: BIONICLE 0x5ce7d4
    "J2 MOV. DCHA",
    // STRING: BIONICLE 0x5ce7c8
    "J2 MOV. ARR",
    // STRING: BIONICLE 0x5ce7bc
    "J2 MOV. ABJ",
    // STRING: BIONICLE 0x5ce7ac
    "J2 S1 ARRIBA",
    // STRING: BIONICLE 0x5ce7a0
    "J2 S1 ABAJO",
    // STRING: BIONICLE 0x5ce790
    "J2 S2 ARRIBA",
    // STRING: BIONICLE 0x5ce784
    "J2 S2 ABAJO",
    // STRING: BIONICLE 0x5ce77c
    "J2 BOT1",
    // STRING: BIONICLE 0x5ce774
    "J2 BOT2",
    // STRING: BIONICLE 0x5ce76c
    "J2 BOT3",
    // STRING: BIONICLE 0x5ce764
    "J2 BOT4",
    // STRING: BIONICLE 0x5ce75c
    "J2 BOT5",
    // STRING: BIONICLE 0x5ce754
    "J2 BOT6",
    // STRING: BIONICLE 0x5ce74c
    "J2 BOT7",
    // STRING: BIONICLE 0x5ce744
    "J2 BOT8",
    // STRING: BIONICLE 0x5ce73c
    "J2 BOT9",
    // STRING: BIONICLE 0x5ce730
    "J2 BOT10",
    // STRING: BIONICLE 0x5ce724
    "J2 BOT11",
    // STRING: BIONICLE 0x5ce718
    "J2 BOT12",
    // STRING: BIONICLE 0x5ce70c
    "J2 BOT13",
    // STRING: BIONICLE 0x5ce700
    "J2 BOT14",
    // STRING: BIONICLE 0x5ce6f4
    "J2 BOT15",
    // STRING: BIONICLE 0x5ce6e8
    "J2 BOT16",
    "ANTIALIAS",
    // STRING: BIONICLE 0x5ce6b8
    "Tryk RETUR for at \303\246ndre kontrolindstillinger",
    // STRING: BIONICLE 0x5ce6b0
    "(TOM)",
    "ESC",
    "1",
    "2",
    "3",
    "4",
    "5",
    "6",
    "7",
    "8",
    "9",
    "0",
    // STRING: BIONICLE 0x5ce6a8
    "PLUS",
    // STRING: BIONICLE 0x5ce6a0
    "ACCENT",
    // STRING: BIONICLE 0x5ce698
    "TILBAGE",
    "TAB",
    "Q",
    "W",
    "E",
    "R",
    "T",
    "Y",
    "U",
    "I",
    "O",
    "P",
    // STRING: BIONICLE 0x5ce694
    "\303\205",
    // STRING: BIONICLE 0x5ce68c
    "TREMA",
    "ENTER",
    // STRING: BIONICLE 0x5ce684
    "V CTRL",
    "A",
    "S",
    "D",
    "F",
    "G",
    "H",
    "J",
    "K",
    "L",
    // STRING: BIONICLE 0x5ce680
    "\303\206",
    // STRING: BIONICLE 0x5ce67c
    "\303\230",
    // STRING: BIONICLE 0x5ce678
    "\302\275",
    // STRING: BIONICLE 0x5ce670
    "V SHIFT",
    "'",
    "Z",
    "X",
    "C",
    "V",
    "B",
    "N",
    "M",
    ",",
    ".",
    "-",
    // STRING: BIONICLE 0x5ce668
    "H SHIFT",
    // STRING: BIONICLE 0x5ce660
    "GANGE",
    // STRING: BIONICLE 0x5ce658
    "V ALT",
    // STRING: BIONICLE 0x5ce648
    "MELLEMRUMSTAST",
    // STRING: BIONICLE 0x5ce63c
    "CAPSLOCK",
    "F1",
    "F2",
    "F3",
    "F4",
    "F5",
    "F6",
    "F7",
    "F8",
    "F9",
    "F10",
    "NUMLOCK",
    "SCROLL LOCK",
    "NUM 7",
    "NUM 8",
    "NUM 9",
    "NUM MINUS",
    "NUM 4",
    "NUM 5",
    "NUM 6",
    // STRING: BIONICLE 0x5ce630
    "NUM PLUS",
    "NUM 1",
    "NUM 2",
    "NUM 3",
    "NUM 0",
    // STRING: BIONICLE 0x5ce624
    "NUM KOMMA",
    "",
    "",
    "<",
    "F11",
    "F12",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "F13",
    "F14",
    "F15",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "KANA",
    "",
    "",
    "ABNT_C1",
    "",
    "",
    "",
    "",
    "",
    "CONVERT",
    "",
    "NOCONVERT",
    "",
    "YEN",
    "ABNT_C2",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5ce618
    "NUM LIG MED",
    "",
    "",
    "PREVTRACK",
    // STRING: BIONICLE 0x5ce608
    "ANF\303\230RSELSTEGN",
    // STRING: BIONICLE 0x5ce5fc
    "STORT \303\206",
    // STRING: BIONICLE 0x5ce5e8
    "SP\303\230RGSM\303\205LSTEGN",
    "KANJI",
    "STOP",
    "AX",
    // STRING: BIONICLE 0x5ce5d8
    "UDEN ANGIVELSE",
    "",
    // STRING: BIONICLE 0x5ce5cc
    "N\303\206STESPOR",
    "",
    "",
    "NUM ENT",
    // STRING: BIONICLE 0x5ce5c0
    "HJR CTRL",
    "",
    "",
    "MUTE",
    // STRING: BIONICLE 0x5ce5b8
    "REGN",
    "PLAY",
    "",
    "MEDIASTOP",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5ce5b0
    "VOLNED",
    "",
    // STRING: BIONICLE 0x5ce5a8
    "VOLOP",
    "",
    "WEBHOME",
    "NUM KOMMA",
    "",
    "NUM DIV",
    "",
    "SYSRQ",
    // STRING: BIONICLE 0x5ce5a0
    "HJR ALT",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "PAUSE",
    "",
    "HOME",
    // STRING: BIONICLE 0x5ce598
    "PIL OP",
    "PG UP",
    "",
    // STRING: BIONICLE 0x5ce58c
    "PIL VENSTRE",
    "",
    // STRING: BIONICLE 0x5ce580
    "PIL H\303\230JRE",
    "",
    "END",
    // STRING: BIONICLE 0x5ce578
    "PIL NED",
    // STRING: BIONICLE 0x5ce570
    "PG DN",
    "INSERT",
    "DELETE",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5ce568
    "VN WIN",
    // STRING: BIONICLE 0x5ce560
    "HJR WIN",
    "APPS",
    "POWER",
    "SLEEP",
    "",
    "",
    "",
    "WAKE",
    "",
    "WEBSEARCH",
    "WEBFAVORITES",
    "WEBREFRESH",
    "WEBSTOP",
    "WEBFORWARD",
    "WEBBACK",
    "MYCOMPUTER",
    "MAIL",
    "MEDIASELECT",
    // STRING: BIONICLE 0x5ce554
    "J1 VENSTRE",
    // STRING: BIONICLE 0x5ce548
    "J1 H\303\230JRE",
    // STRING: BIONICLE 0x5ce540
    "J1 OP",
    // STRING: BIONICLE 0x5ce538
    "J1 NED",
    // STRING: BIONICLE 0x5ce530
    "J1 Z OP",
    // STRING: BIONICLE 0x5ce524
    "J1 Z NED",
    // STRING: BIONICLE 0x5ce518
    "J1 Z VENSTR",
    // STRING: BIONICLE 0x5ce50c
    "J1 Z H\303\230JRE",
    // STRING: BIONICLE 0x5ce500
    "J1 HAT VN",
    // STRING: BIONICLE 0x5ce4f4
    "J1 HAT HR",
    // STRING: BIONICLE 0x5ce4e8
    "J1 HAT OP",
    // STRING: BIONICLE 0x5ce4dc
    "J1 HAT ND",
    // STRING: BIONICLE 0x5ce4d0
    "J1 S1 OP",
    // STRING: BIONICLE 0x5ce4c4
    "J1 S1 NED",
    // STRING: BIONICLE 0x5ce4b8
    "J1 S2 OP",
    // STRING: BIONICLE 0x5ce4ac
    "J1 S2 NED",
    // STRING: BIONICLE 0x5ce4a4
    "J1 KNP1",
    // STRING: BIONICLE 0x5ce49c
    "J1 KNP2",
    // STRING: BIONICLE 0x5ce494
    "J1 KNP3",
    // STRING: BIONICLE 0x5ce48c
    "J1 KNP4",
    // STRING: BIONICLE 0x5ce484
    "J1 KNP5",
    // STRING: BIONICLE 0x5ce47c
    "J1 KNP6",
    // STRING: BIONICLE 0x5ce474
    "J1 KNP7",
    // STRING: BIONICLE 0x5ce46c
    "J1 KNP8",
    // STRING: BIONICLE 0x5ce464
    "J1 KNP9",
    // STRING: BIONICLE 0x5ce458
    "J1 KNP10",
    // STRING: BIONICLE 0x5ce44c
    "J1 KNP11",
    // STRING: BIONICLE 0x5ce440
    "J1 KNP12",
    // STRING: BIONICLE 0x5ce434
    "J1 KNP13",
    // STRING: BIONICLE 0x5ce428
    "J1 KNP14",
    // STRING: BIONICLE 0x5ce41c
    "J1 KNP15",
    // STRING: BIONICLE 0x5ce410
    "J1 KNP16",
    // STRING: BIONICLE 0x5ce404
    "J2 VENSTRE",
    // STRING: BIONICLE 0x5ce3f8
    "J2 H\303\230JRE",
    // STRING: BIONICLE 0x5ce3f0
    "J2 OP",
    // STRING: BIONICLE 0x5ce3e8
    "J2 NED",
    // STRING: BIONICLE 0x5ce3e0
    "J2 Z OP",
    // STRING: BIONICLE 0x5ce3d4
    "J2 Z NED",
    // STRING: BIONICLE 0x5ce3c8
    "J2 Z VENSTR",
    // STRING: BIONICLE 0x5ce3bc
    "J2 Z H\303\230JRE",
    // STRING: BIONICLE 0x5ce3b0
    "J2 HAT VN",
    // STRING: BIONICLE 0x5ce3a4
    "J2 HAT HR",
    // STRING: BIONICLE 0x5ce398
    "J2 HAT OP",
    // STRING: BIONICLE 0x5ce38c
    "J2 HAT ND",
    // STRING: BIONICLE 0x5ce380
    "J2 S1 OP",
    // STRING: BIONICLE 0x5ce374
    "J2 S1 NED",
    // STRING: BIONICLE 0x5ce368
    "J2 S2 OP",
    // STRING: BIONICLE 0x5ce35c
    "J2 S2 NED",
    // STRING: BIONICLE 0x5ce354
    "J2 KNP1",
    // STRING: BIONICLE 0x5ce34c
    "J2 KNP2",
    // STRING: BIONICLE 0x5ce344
    "J2 KNP3",
    // STRING: BIONICLE 0x5ce33c
    "J2 KNP4",
    // STRING: BIONICLE 0x5ce334
    "J2 KNP5",
    // STRING: BIONICLE 0x5ce32c
    "J2 KNP6",
    // STRING: BIONICLE 0x5ce324
    "J2 KNP7",
    // STRING: BIONICLE 0x5ce31c
    "J2 KNP8",
    // STRING: BIONICLE 0x5ce314
    "J2 KNP9",
    // STRING: BIONICLE 0x5ce308
    "J2 KNP10",
    // STRING: BIONICLE 0x5ce2fc
    "J2 KNP11",
    // STRING: BIONICLE 0x5ce2f0
    "J2 KNP12",
    // STRING: BIONICLE 0x5ce2e4
    "J2 KNP13",
    // STRING: BIONICLE 0x5ce2d8
    "J2 KNP14",
    // STRING: BIONICLE 0x5ce2cc
    "J2 KNP15",
    // STRING: BIONICLE 0x5ce2c0
    "J2 KNP16",
    // STRING: BIONICLE 0x5ce2bc
    "mus",
    // STRING: BIONICLE 0x5ce2b4
    "Tilbage",
    // STRING: BIONICLE 0x5ce2a8
    "Accept\303\251r",
    // STRING: BIONICLE 0x5ce29c
    "DEAKTIVERET",
    // STRING: BIONICLE 0x5ce290
    "SPILLER 1",
    // STRING: BIONICLE 0x5ce284
    "SPILLER 2",
    // STRING: BIONICLE 0x5ce27c
    "MUS X",
    // STRING: BIONICLE 0x5ce274
    "MUS Y",
    // STRING: BIONICLE 0x5ce26c
    "MUS Z",
    // STRING: BIONICLE 0x5ce260
    "V MUSETAST",
    // STRING: BIONICLE 0x5ce254
    "H MUSETAST",
    // STRING: BIONICLE 0x5ce244
    "MIDT. MUSETAST",
    // STRING: BIONICLE 0x5ce240
    "TIL",
    // STRING: BIONICLE 0x5ce23c
    "FRA",
    "(empty)",
    "ESC",
    "1",
    "2",
    "3",
    "4",
    "5",
    "6",
    "7",
    "8",
    "9",
    "0",
    "-",
    "=",
    "BACK",
    "TAB",
    // STRING: BIONICLE 0x5ce234
    "\320\271",
    // STRING: BIONICLE 0x5ce230
    "\321\206",
    // STRING: BIONICLE 0x5ce22c
    "\321\203",
    // STRING: BIONICLE 0x5ce228
    "\320\272",
    // STRING: BIONICLE 0x5ce224
    "\320\265",
    // STRING: BIONICLE 0x5ce220
    "\320\275",
    // STRING: BIONICLE 0x5ce21c
    "\320\263",
    // STRING: BIONICLE 0x5ce218
    "\321\210",
    // STRING: BIONICLE 0x5ce214
    "\321\211",
    // STRING: BIONICLE 0x5ce210
    "\320\267",
    // STRING: BIONICLE 0x5ce20c
    "\321\205",
    // STRING: BIONICLE 0x5ce208
    "\321\212",
    "ENTER",
    // STRING: BIONICLE 0x5ce1f8
    "\320\233\320\225\320\222. CTRL",
    // STRING: BIONICLE 0x5ce1f4
    "\320\244",
    // STRING: BIONICLE 0x5ce1f0
    "\320\253",
    // STRING: BIONICLE 0x5ce1ec
    "\320\222",
    // STRING: BIONICLE 0x5ce1e8
    "\320\220",
    // STRING: BIONICLE 0x5ce1e4
    "\320\237",
    // STRING: BIONICLE 0x5ce1e0
    "\320\240",
    // STRING: BIONICLE 0x5ce1dc
    "\320\236",
    // STRING: BIONICLE 0x5ce1d8
    "\320\233",
    // STRING: BIONICLE 0x5ce1d4
    "\320\224",
    // STRING: BIONICLE 0x5ce1d0
    "\320\226",
    // STRING: BIONICLE 0x5ce1cc
    "\320\255",
    // STRING: BIONICLE 0x5ce1c8
    "\320\201",
    // STRING: BIONICLE 0x5ce1b8
    "\320\233\320\225\320\222. SHIFT",
    "\\",
    // STRING: BIONICLE 0x5ce1b4
    "\320\257",
    // STRING: BIONICLE 0x5ce1b0
    "\320\247",
    // STRING: BIONICLE 0x5ce1ac
    "\320\241",
    // STRING: BIONICLE 0x5ce1a8
    "\320\234",
    // STRING: BIONICLE 0x5ce1a4
    "\320\230",
    // STRING: BIONICLE 0x5ce1a0
    "\320\242",
    // STRING: BIONICLE 0x5ce19c
    "\320\254",
    // STRING: BIONICLE 0x5ce198
    "\320\221",
    // STRING: BIONICLE 0x5ce194
    "\320\256",
    ".",
    // STRING: BIONICLE 0x5ce184
    "\320\237\320\240\320\220\320\222. SHIFT",
    "*",
    // STRING: BIONICLE 0x5ce178
    "\320\233\320\225\320\222. ALT",
    // STRING: BIONICLE 0x5ce168
    "\320\237\320\240\320\236\320\221\320\225\320\233",
    "CAPLOCK",
    "F1",
    "F2",
    "F3",
    "F4",
    "F5",
    "F6",
    "F7",
    "F8",
    "F9",
    "F10",
    "NUMLOCK",
    "SCROLL LOCK",
    // STRING: BIONICLE 0x5ce15c
    "7 \320\246\320\230\320\244\320\240.",
    // STRING: BIONICLE 0x5ce150
    "8 \320\246\320\230\320\244\320\240.",
    // STRING: BIONICLE 0x5ce144
    "9 \320\246\320\230\320\244\320\240.",
    // STRING: BIONICLE 0x5ce138
    "- \320\246\320\230\320\244\320\240.",
    // STRING: BIONICLE 0x5ce12c
    "4 \320\246\320\230\320\244\320\240.",
    // STRING: BIONICLE 0x5ce120
    "5 \320\246\320\230\320\244\320\240.",
    // STRING: BIONICLE 0x5ce114
    "6 \320\246\320\230\320\244\320\240.",
    // STRING: BIONICLE 0x5ce108
    "+ \320\246\320\230\320\244\320\240.",
    // STRING: BIONICLE 0x5ce0fc
    "1 \320\246\320\230\320\244\320\240.",
    // STRING: BIONICLE 0x5ce0f0
    "2 \320\246\320\230\320\244\320\240.",
    // STRING: BIONICLE 0x5ce0e4
    "3 \320\246\320\230\320\244\320\240.",
    // STRING: BIONICLE 0x5ce0d8
    "0 \320\246\320\230\320\244\320\240.",
    // STRING: BIONICLE 0x5ce0cc
    ". \320\246\320\230\320\244\320\240.",
    "",
    "",
    "\\",
    "F11",
    "F12",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "F13",
    "F14",
    "F15",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "KANA",
    "",
    "",
    "ABNT_C1",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5ce0b0
    "\320\237\320\240\320\225\320\236\320\221\320\240\320\220\320\227\320\236\320\222\320\220\320\242\320\254",
    "",
    // STRING: BIONICLE 0x5ce08c
    "\320\235\320\225 \320\237\320\240\320\225\320\236\320\221\320\240\320\220\320\227\320\236\320\222\320\253\320\222\320\220\320\242\320\254",
    "",
    "YEN",
    "ABNT_C2",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "NUM EQUAL",
    "",
    "",
    "PREVTRACK",
    "AT",
    ":",
    "_",
    "KANJI",
    ".",
    "AX",
    // STRING: BIONICLE 0x5ce078
    "\320\221\320\225\320\227 \320\234\320\225\320\242\320\232\320\230",
    "",
    "NEXTTRACK",
    "",
    "",
    // STRING: BIONICLE 0x5ce068
    "ENTER \320\246\320\230\320\244\320\240.",
    // STRING: BIONICLE 0x5ce058
    "\320\237\320\240\320\220\320\222. CTRL",
    "",
    "",
    // STRING: BIONICLE 0x5ce040
    "\320\237\320\240\320\230\320\223\320\233\320\243\320\250\320\230\320\242\320\254",
    "CALC",
    "PLAY",
    "",
    "MEDIASTOP",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5ce034
    "\320\242\320\230\320\250\320\225",
    "",
    // STRING: BIONICLE 0x5ce024
    "\320\223\320\240\320\236\320\234\320\247\320\225",
    "",
    "WEBHOME",
    // STRING: BIONICLE 0x5ce018
    ", \320\246\320\230\320\244\320\240.",
    "",
    // STRING: BIONICLE 0x5ce00c
    "/ \320\246\320\230\320\244\320\240.",
    "",
    // STRING: BIONICLE 0x5ce004
    "PRT SCR",
    // STRING: BIONICLE 0x5cdff4
    "\320\237\320\240\320\220\320\222. ALT",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5cdfe8
    "\320\237\320\220\320\243\320\227\320\220",
    "",
    "HOME",
    // STRING: BIONICLE 0x5cdfdc
    "\320\222\320\222\320\225\320\240\320\245",
    "PG UP",
    "",
    // STRING: BIONICLE 0x5cdfd0
    "\320\222\320\233\320\225\320\222\320\236",
    "",
    // STRING: BIONICLE 0x5cdfc0
    "\320\222\320\237\320\240\320\220\320\222\320\236",
    "",
    "END",
    // STRING: BIONICLE 0x5cdfb4
    "\320\222\320\235\320\230\320\227",
    "PG DOWN",
    "INSERT",
    "DELETE",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5cdfa8
    "\320\233\320\225\320\222. WIN",
    // STRING: BIONICLE 0x5cdf98
    "\320\237\320\240\320\220\320\222. WIN",
    "APPS",
    "POWER",
    "SLEEP",
    "",
    "",
    "",
    "WAKE",
    "",
    "WEBSEARCH",
    "WEBFAVORITES",
    "WEBREFRESH",
    "WEBSTOP",
    "WEBFORWARD",
    "WEBBACK",
    "MYCOMPUTER",
    "MAIL",
    "MEDIASELECT",
    "(empty)",
    "ESC",
    "1",
    "2",
    "3",
    "4",
    "5",
    "6",
    "7",
    "8",
    "9",
    "0",
    "MINUS",
    // STRING: BIONICLE 0x5cdf88
    "ZNAK R\303\223WNO\305\232CI",
    // STRING: BIONICLE 0x5cdf7c
    "BACKSPACE",
    "TAB",
    "Q",
    "W",
    "E",
    "R",
    "T",
    "Y",
    "U",
    "I",
    "O",
    "P",
    // STRING: BIONICLE 0x5cdf70
    "LEWY NAWIAS",
    // STRING: BIONICLE 0x5cdf60
    "PRAWY NAWIAS",
    "ENTER",
    "L CTRL",
    "A",
    "S",
    "D",
    "F",
    "G",
    "H",
    "J",
    "K",
    "L",
    // STRING: BIONICLE 0x5cdf54
    "\305\232REDNIK",
    // STRING: BIONICLE 0x5cdf48
    "APOSTROF",
    // STRING: BIONICLE 0x5cdf40
    "GRAVIS",
    "L SHIFT",
    "BACKSLASH",
    "Z",
    "X",
    "C",
    "V",
    "B",
    "N",
    "M",
    // STRING: BIONICLE 0x5cdf38
    "KROPKA",
    "STOP",
    "FORE SLASH",
    // STRING: BIONICLE 0x5cdf30
    "P SHIFT",
    "MULT",
    "L ALT",
    // STRING: BIONICLE 0x5cdf28
    "SPACJA",
    "CAPLOCK",
    "F1",
    "F2",
    "F3",
    "F4",
    "F5",
    "F6",
    "F7",
    "F8",
    "F9",
    "F10",
    "NUMLOCK",
    "SCROLL LOCK",
    "NUM 7",
    "NUM 8",
    "NUM 9",
    "NUM MINUS",
    "NUM 4",
    "NUM 5",
    "NUM 6",
    "NUM ADD",
    "NUM 1",
    "NUM 2",
    "NUM 3",
    "NUM 0",
    // STRING: BIONICLE 0x5cdf1c
    "NUM KROPKA",
    "",
    "",
    // STRING: BIONICLE 0x5cdf14
    "OEM_102",
    "F11",
    "F12",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "F13",
    "F14",
    "F15",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "KANA",
    "",
    "",
    "ABNT_C1",
    "",
    "",
    "",
    "",
    "",
    "CONVERT",
    "",
    "NOCONVERT",
    "",
    // STRING: BIONICLE 0x5cdf10
    "JEN",
    "ABNT_C2",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5cdefc
    "NUM ZNAK R\303\223WNO\305\232CI",
    "",
    "",
    // STRING: BIONICLE 0x5cdee4
    "POPRZEDNIA \305\232CIE\305\273KA",
    // STRING: BIONICLE 0x5cdee0
    "@",
    // STRING: BIONICLE 0x5cded4
    "DWUKROPEK",
    // STRING: BIONICLE 0x5cdec4
    "PODKRE\305\232LENIE",
    "KANJI",
    "STOP",
    "AX",
    // STRING: BIONICLE 0x5cdeb4
    "NIE OZNACZONE",
    "",
    // STRING: BIONICLE 0x5cdea0
    "NAST\304\230PNA \305\232CIE\305\273KA",
    "",
    "",
    "NUM ENT",
    // STRING: BIONICLE 0x5cde98
    "PR CTRL",
    "",
    "",
    // STRING: BIONICLE 0x5cde8c
    "WYCISZENIE",
    // STRING: BIONICLE 0x5cde84
    "KALK",
    "PLAY",
    "",
    // STRING: BIONICLE 0x5cde70
    "MEDIA ZATRZYMANIE",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // STRING: BIONICLE 0x5cde54
    "ZMNIEJSZENIE G\305\201O\305\232NO\305\232CI",
    "",
    // STRING: BIONICLE 0x5cde38
    "ZWI\304\230KSZENIE G\305\201O\305\232NO\305\232CI",
    "",
    // STRING: BIONICLE 0x5cde2c
    "INTERNET",
    // STRING: BIONICLE 0x5cde1c
    "NUM PRZECINEK",
    "",
    // STRING: BIONICLE 0x5cde08
    "NUM ZNAK DZIELENIA",
    "",
    "SYSRQ",
    // STRING: BIONICLE 0x5cde00
    "PR ALT",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "PAUSE",
    "",
    "HOME",
    // STRING: BIONICLE 0x5cddf8
    "G\303\223RA",
    "PG UP",
    "",
    // STRING: BIONICLE 0x5cddf0
    "LEWO",
    "",
    // STRING: BIONICLE 0x5cdde8
    "PRAWO",
    "",
    "END",
    // STRING: BIONICLE 0x5cdde0
    "D\303\223\305\201",
    "PG DOWN",
    "INSERT",
    "DELETE",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "LT WIN",
    // STRING: BIONICLE 0x5cddd8
    "PR WIN",
    // STRING: BIONICLE 0x5cddd0
    "APLIK",
    "POWER",
    "SLEEP",
    "",
    "",
    "",
    "WAKE",
    "",
    "WEBSEARCH",
    "WEBFAVORITES",
    "WEBREFRESH",
    "WEBSTOP",
    "WEBFORWARD",
    "WEBBACK",
    "MYCOMPUTER",
    "MAIL",
    "MEDIASELECT",
    // STRING: BIONICLE 0x5cddb8
    "Behold denne visning",
    // STRING: BIONICLE 0x5cdd9c
    "Gendan tidligere visning",
    // STRING: BIONICLE 0x5cdd88
    "FROM CONTROL PANEL",
    // STRING: BIONICLE 0x5cdd6c
    "Depuis Panneau Contr\303\264le",
    // STRING: BIONICLE 0x5cdd50
    "DAL PANNELLO DI CONTROLLO",
    // STRING: BIONICLE 0x5cdd3c
    "IN SYSTEMSTEUERUNG",
    // STRING: BIONICLE 0x5cdd28
    "DESDE PANEL CONTROL",
    // STRING: BIONICLE 0x5cdd14
    "FRA KONTROLPANEL",
};

/* The number of controls (24) until the controls screen's init counts those in use. */
// GLOBAL: BIONICLE 0x60eae8
int PcCtlCount = 24;

// GLOBAL: BIONICLE 0x60eaec
char PcCtlBlank1[36] = "                                ";

/* The back and apply texts of the current language. */
// GLOBAL: BIONICLE 0x60eb34
char *PcCtlBackText = "";

// GLOBAL: BIONICLE 0x60eb38
char *PcCtlApplyText = "";

/* The controls' names: the default table, then two (the first and second player's
 * movement and the other actions) for each language. */
// GLOBAL: BIONICLE 0x60eb40
char *PcActionNames[312] = {
    "left",
    "right",
    // STRING: BIONICLE 0x5de538
    "up",
    // STRING: BIONICLE 0x5de530
    "down",
    // STRING: BIONICLE 0x5de528
    "r left",
    // STRING: BIONICLE 0x5de520
    "r right",
    // STRING: BIONICLE 0x5de518
    "r up",
    // STRING: BIONICLE 0x5de510
    "r down",
    // STRING: BIONICLE 0x5de504
    "triangle",
    "circle",
    // STRING: BIONICLE 0x5de4fc
    "cross",
    // STRING: BIONICLE 0x5de4f4
    "square",
    // STRING: BIONICLE 0x5de4e8
    "pad left",
    // STRING: BIONICLE 0x5de4dc
    "pad right",
    // STRING: BIONICLE 0x5de4d4
    "pad up",
    // STRING: BIONICLE 0x5de4c8
    "pad down",
    "L1",
    "L2",
    "R1",
    "R2",
    "START",
    "SELECT",
    // STRING: BIONICLE 0x5de4c0
    "l stick",
    // STRING: BIONICLE 0x5de4b8
    "r stick",
    // STRING: BIONICLE 0x5de4ac
    "Move Left",
    // STRING: BIONICLE 0x5de4a0
    "Move Right",
    // STRING: BIONICLE 0x5de498
    "Move Up",
    // STRING: BIONICLE 0x5de48c
    "Move Down",
    NULL,
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de488
    "Tag",
    // STRING: BIONICLE 0x5da138
    "Special",
    "Jump",
    "Action",
    NULL,
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de474
    "Character toggle up",
    NULL,
    // STRING: BIONICLE 0x5de45c
    "Character toggle down",
    NULL,
    // STRING: BIONICLE 0x5de450
    "Start/pause",
    NULL,
    NULL,
    NULL,
    "Run",
    "Walk",
    "Move Up",
    "Move Down",
    NULL,
    NULL,
    NULL,
    NULL,
    "Tag",
    "Special",
    "Jump",
    "Action",
    NULL,
    NULL,
    NULL,
    NULL,
    "Character toggle up",
    NULL,
    "Character toggle down",
    NULL,
    "Start/pause",
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de440
    "aller \303\240 gauche",
    // STRING: BIONICLE 0x5de430
    "aller \303\240 droite",
    // STRING: BIONICLE 0x5de420
    "aller en haut",
    // STRING: BIONICLE 0x5de410
    "aller en bas",
    NULL,
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de3f8
    "changer de personnage",
    // STRING: BIONICLE 0x5de3ec
    "sp\303\251cial",
    // STRING: BIONICLE 0x5de3e4
    "saut",
    "action",
    NULL,
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de3c8
    "parcourir personnage haut",
    NULL,
    // STRING: BIONICLE 0x5de3ac
    "parcourir personnage bas",
    NULL,
    // STRING: BIONICLE 0x5de39c
    "commencer/pause",
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de394
    "courir",
    // STRING: BIONICLE 0x5de38c
    "marcher",
    "aller en haut",
    "aller en bas",
    NULL,
    NULL,
    NULL,
    NULL,
    "changer de personnage",
    "sp\303\251cial",
    "saut",
    "action",
    NULL,
    NULL,
    NULL,
    NULL,
    "parcourir personnage haut",
    NULL,
    "parcourir personnage bas",
    NULL,
    "commencer/pause",
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de378
    "muovi a sinistra",
    // STRING: BIONICLE 0x5de368
    "muovi a destra",
    // STRING: BIONICLE 0x5de35c
    "muovi in su",
    // STRING: BIONICLE 0x5de34c
    "muovi in gi\303\271",
    NULL,
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de340
    "selezione",
    // STRING: BIONICLE 0x5de334
    "speciale",
    // STRING: BIONICLE 0x5de32c
    "salto",
    // STRING: BIONICLE 0x5de324
    "azione",
    NULL,
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de30c
    "personaggio successivo",
    NULL,
    // STRING: BIONICLE 0x5de2f4
    "personaggio precedente",
    NULL,
    // STRING: BIONICLE 0x5de2e4
    "inizio/pausa",
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de2dc
    "corri",
    // STRING: BIONICLE 0x5de2d4
    "cammina",
    "muovi in su",
    "muovi in gi\303\271",
    NULL,
    NULL,
    NULL,
    NULL,
    "selezione",
    "speciale",
    "salto",
    "azione",
    NULL,
    NULL,
    NULL,
    NULL,
    "personaggio successivo",
    NULL,
    "personaggio precedente",
    NULL,
    "inizio/pausa",
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de2c8
    "nach links",
    // STRING: BIONICLE 0x5de2bc
    "nach rechts",
    // STRING: BIONICLE 0x5de2b0
    "nach oben",
    // STRING: BIONICLE 0x5de2a4
    "nach unten",
    NULL,
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de298
    "abklatschen",
    // STRING: BIONICLE 0x5de290
    "spezial",
    // STRING: BIONICLE 0x5de284
    "springen",
    // STRING: BIONICLE 0x5de27c
    "aktion",
    NULL,
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de260
    "charaktere durchschalten",
    NULL,
    "charaktere durchschalten",
    NULL,
    // STRING: BIONICLE 0x5de254
    "start/pause",
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de24c
    "rennen",
    // STRING: BIONICLE 0x5de244
    "gehen",
    "nach oben",
    "nach unten",
    NULL,
    NULL,
    NULL,
    NULL,
    "abklatschen",
    "spezial",
    "springen",
    "aktion",
    NULL,
    NULL,
    NULL,
    NULL,
    "charaktere durchschalten",
    NULL,
    "charaktere durchschalten",
    NULL,
    "start/pause",
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de22c
    "moverse a la izquierda",
    // STRING: BIONICLE 0x5de214
    "moverse a la derecha",
    // STRING: BIONICLE 0x5de1fc
    "moverse hacia arriba",
    // STRING: BIONICLE 0x5de1e8
    "moverse hacia abajo",
    NULL,
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de1e0
    "relevo",
    // STRING: BIONICLE 0x5de1d4
    "especial",
    // STRING: BIONICLE 0x5de1cc
    "saltar",
    // STRING: BIONICLE 0x5de1c4
    "acci\303\263n",
    NULL,
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de1a8
    "alternar personaje arriba",
    NULL,
    // STRING: BIONICLE 0x5de18c
    "alternar personaje abajo",
    NULL,
    // STRING: BIONICLE 0x5de17c
    "inicio/pausa",
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de174
    "correr",
    // STRING: BIONICLE 0x5de16c
    "andar",
    "moverse hacia arriba",
    "moverse hacia abajo",
    NULL,
    NULL,
    NULL,
    NULL,
    "relevo",
    "especial",
    "saltar",
    "acci\303\263n",
    NULL,
    NULL,
    NULL,
    NULL,
    "alternar personaje arriba",
    NULL,
    "alternar personaje abajo",
    NULL,
    "inicio/pausa",
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de158
    "bev\303\246g til venstre",
    // STRING: BIONICLE 0x5de144
    "bev\303\246g til h\303\270jre",
    // STRING: BIONICLE 0x5de138
    "bev\303\246g op",
    // STRING: BIONICLE 0x5de12c
    "bev\303\246g ned",
    NULL,
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de124
    "mark\303\251r",
    // STRING: BIONICLE 0x5de11c
    "s\303\246rlig",
    // STRING: BIONICLE 0x5de118
    "hop",
    "action",
    NULL,
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de108
    "skift figur op",
    NULL,
    // STRING: BIONICLE 0x5de0f8
    "skift figur ned",
    NULL,
    "start/pause",
    NULL,
    NULL,
    NULL,
    // STRING: BIONICLE 0x5de0f0
    "l\303\270b",
    // STRING: BIONICLE 0x5de0ec
    "g\303\245",
    "bev\303\246g op",
    "bev\303\246g ned",
    NULL,
    NULL,
    NULL,
    NULL,
    "mark\303\251r",
    "s\303\246rlig",
    "hop",
    "action",
    NULL,
    NULL,
    NULL,
    NULL,
    "skift figur op",
    NULL,
    "skift figur ned",
    NULL,
    "start/pause",
    NULL,
    NULL,
    NULL,
};
