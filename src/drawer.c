#include "drawer.h"
#include "journal.h"
#include "editor.h"
#include "chrome.h"
#include "document.h"
#include "files.h"
#include "library.h"
#include "markdown.h"
#include "textbuf.h"
#include "app.h"
#include "commands.h"
#include "tk.h"
#include "export.h"
#include "findbar.h"
#include "about.h"
#include "celebrate.h"
#include "stats.h"

#include <Files.h>
#include <Quickdraw.h>
#include <Fonts.h>
#include <Memory.h>
#include <TextUtils.h>
#include <string.h>

#define PSTR(s) ((ConstStr255Param)(s))

/* geometry (DESIGN.md / drawer mockups) */
#define kPanelW   180
#define kStep     14                     /* each blade sits 14 px further right */
#define kHeadH    20
#define kRowsTop  24
#define kRowH     16
#define kFootH    14
#define kGeneva   3
#define kInset    6                      /* a blade floats this far from top and bottom */

static short gY;                         /* top of the panel being drawn: 0, or kInset */
#define PanelBottom() (gWin->portRect.bottom - gY)

enum { kRoot, kProject, kFolder, kSections, kSettings, kHistory, kFocus, kStats, kGallery, kExport };
enum { aNone, aPush, aOpenDoc, aJump, aLibrary, aQuit,
       aFont, aSize, aMarks, aWords, aClock, aNewDoc, aMoveLib, aBackup, aNewFolder,
       aVersion, aGoal, aGoalOther, aGoalOff, aHead, aFind, aFindVersions, aHelp, aAbout, aCelQuiet, aCelPlay, aSmart, aExport,
       aInfo };                          /* shown, not greyed, does nothing */

typedef struct {
    short kind;
    long  dir;                           /* project / folder blades */
    short sel, top;                      /* keyboard row, first row shown */
} Blade;

typedef struct {
    Str31   text;
    Str31   value;                       /* right side: "Cmd-O", "MDW Mono", ... */
    Str31   file;                        /* documents: the file's real name */
    short   act;
    long    arg;                         /* folder dirID / text position */
    char    arrow, check, checked, current, indent, sep;
    char    icon;                        /* 'f' folder, 'd' document, 0 none */
    char    tk;                          /* a document still holding a TK: a dot */
    char    title;                       /* a section heading: bold, not grey */
    char    dot;                         /* something new behind this row: a dot */
} Row;

#define kMaxDepth 3                      /* drawer -> project -> one folder */
#define kMaxRows  128                    /* a writing shown whole: a long book fits */

static WindowPtr gWin;
static Boolean   gOpen;
static Boolean   gByHover, gTouched;     /* opened by hovering; used since */
static unsigned long gHoverOpened;      /* when the hover opened it */
static Point     gLastPt;                /* the pointer, to see it move */
static Blade     gStack[kMaxDepth];
static short     gDepth = 1;             /* blades in the stack; [0] is the drawer */
static Row       gRows[kMaxRows];
static short     gRowN;
static Str63     gBladeTitle;
static Boolean   gGalleryBack;           /* reopen the gallery when it ends */
static short     gGallerySel, gGalleryTop;
static Boolean   gWords = true, gClock = true;   /* mirrors the Settings */

/* ---- helpers ------------------------------------------------------------ */

static void CStr(const char *c, unsigned char *p)
{
    short n = 0;
    while (c[n] && n < 31) { p[n + 1] = (unsigned char)c[n]; n++; }
    p[0] = (unsigned char)n;
}

static void CStrCat(unsigned char *p, const char *c)
{
    while (*c && p[0] < 31) p[++p[0]] = (unsigned char)*c++;
}

static void CopyP(const unsigned char *s, unsigned char *d, short max)
{
    short i, n = s[0] > max ? max : s[0];
    for (i = 1; i <= n; i++) d[i] = s[i];
    d[0] = (unsigned char)n;
}

static void NoMd(unsigned char *p)       /* "Day Two.md" -> "Day Two" */
{
    short n = p[0];
    if (n > 3 && p[n - 2] == '.' && (p[n - 1] | 0x20) == 'm' && (p[n] | 0x20) == 'd')
        p[0] -= 3;
}

static Boolean SameName(const unsigned char *a, const unsigned char *b)
{
    short i;
    if (a[0] != b[0]) return false;
    for (i = 1; i <= a[0]; i++) {
        unsigned char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return false;
    }
    return true;
}

static Row *AddRow(const char *text, short act, long arg)
{
    Row *r;
    if (gRowN >= kMaxRows) return NULL;
    r = &gRows[gRowN++];
    CStr(text, r->text);
    r->value[0] = 0;
    r->file[0] = 0;
    r->act = act;
    r->arg = arg;
    r->arrow = r->check = r->checked = r->current = r->indent = r->sep = 0;
    r->icon = 0;
    r->title = 0;
    r->tk = r->dot = 0;                  /* (a reused row kept its dot: the
                                            Goals met splotch, build 170) */
    return r;
}

static Boolean ProjectOfDoc(short *vol, long *dir, long *project)
{
    return Doc_HasFile() && Doc_Location(vol, dir) && Files_ProjectOf(*vol, *dir, project);
}

/* ---- rows of each blade -------------------------------------------------- */

/* A folder's documents, indented under its row: the writing's list shows
   the whole writing, so where you are always shows (Notes > Research). */
static void BuildOpenFolder(long dir)
{
    static DirItem sub[kMaxItems];
    short vol, n, i;
    long proj;
    Row *r;
    unsigned char name[40];
    Files_ProjectsDir(&vol, &proj);
    n = Files_List(vol, dir, sub, kMaxItems);
    for (i = 0; i < n; i++) {
        if (sub[i].isFolder) continue;   /* folders go one level deep */
        r = AddRow("", aOpenDoc, dir);
        if (!r) return;
        CopyP(sub[i].name, name, 31);
        NoMd(name);
        CopyP(name, r->text, 31);
        CopyP(sub[i].name, r->file, 31);
        r->icon = 'd';
        r->indent = 1;
        if (SameName(sub[i].name, Doc_Name())) r->current = 1;
    }
}

static void BuildFolderRows(long dir, Boolean allowFolders)
{
    static DirItem items[kMaxItems];
    short vol, dvol, n, i;
    long ddir, proj;
    Row *r;
    Files_ProjectsDir(&vol, &proj);
    n = Files_List(vol, dir, items, kMaxItems);
    Doc_Location(&dvol, &ddir);
    for (i = 0; i < n; i++) {
        unsigned char name[40];
        CopyP(items[i].name, name, 31);
        NoMd(name);
        r = AddRow("", items[i].isFolder ? aPush : aOpenDoc, items[i].isFolder ? items[i].dirID : dir);
        if (!r) break;
        CopyP(name, r->text, 31);
        CopyP(items[i].name, r->file, 31);
        r->icon = items[i].isFolder ? 'f' : 'd';
        if (items[i].isFolder && allowFolders) {
            r->act = aHead;              /* the writing shown whole: a folder */
            r->arg = 0;                  /* heads its documents, shown under it */
            BuildOpenFolder(items[i].dirID);
        } else if (items[i].isFolder) {
            r->arrow = 1;
            r->act = aNone;                          /* three levels at most */
        } else if (Doc_HasFile() && dvol == vol && ddir == dir
                   && SameName(items[i].name, Doc_Name()))
            r->current = 1;                          /* the open document */
    }
    if (n == 0) AddRow("(empty)", aNone, 0);
}

static void BuildSections(void)
{
    long len = TB_Len(), p = 0, pe, q;
    short level, k;
    const unsigned char *sty;
    Row *r;
    while (p < len || (p == 0 && len == 0)) {
        if (len == 0) break;
        pe = MD_ParaEnd(p);
        sty = MD_Parse(p, pe, false, &level);
        if (level > 0) {
            r = AddRow("", aJump, p);
            if (!r) break;
            for (q = p, k = 0; q < pe && k < 31; q++)
                if (!sty || !(sty[q - p] & MD_HIDDEN))
                    r->text[++k] = TB_Char(q);
            r->text[0] = (unsigned char)k;
            r->indent = (char)(level - 1);
        }
        p = pe + 1;
    }
    if (gRowN == 0) AddRow("No headings yet", aNone, 0);
}

/* History: this document's past versions, newest first (one per sitting,
   and every named moment). Picking one opens it as a new document beside
   this one; this one is never changed. */
#define kMaxVersions 60
static JRVersion gVers[kMaxVersions];

static void BuildHistory(void)
{
    short n = JR_Versions(gVers, kMaxVersions), i, k;
    Row *r;
    if (n == 0) { AddRow("No history yet", aNone, 0); return; }
    r = AddRow("Find in Versions\311", aFindVersions, 0);   /* the latest, searching */
    for (i = n - 1; i >= 0; i--) {
        r = AddRow("", aVersion, i);
        if (!r) break;
        Doc_VersionStamp(gVers[i].time, r->text);
        for (k = 1; k <= r->text[0]; k++)
            if (r->text[k] == '.') r->text[k] = ':';   /* "Nov 27 16:24" */
        if (i == n - 1) CStr("Latest", r->value);
        else CopyP(gVers[i].label, r->value, 31);
    }
}

/* The goal now set, for the right side of its row: "25 min", "500 words". */
static void GoalValue(unsigned char *v)
{
    long t = Chrome_GoalTarget();
    v[0] = 0;
    if (!Chrome_GoalKind()) return;
    NumToString(t, v);
    if (Chrome_GoalKind() == 'm') CStrCat(v, " min");
    else CStrCat(v, " words");
}

/* Which documents still hold a TK. The open one is read from memory;
   others from disk, in small pieces, remembered by their modified date
   so opening the drawer again reads nothing that hasn't changed. */
#define kTKCache 64
static struct { long dir; unsigned long mod; Str31 name; char tk; } gTKC[kTKCache];
static short gTKCN, gTKCNext;

static Boolean DocHasTK(short vol, long dir, const unsigned char *name)
{
    HParamBlockRec pb;
    short i, j;
    Boolean tk;
    pb.fileParam.ioCompletion = NULL;
    pb.fileParam.ioNamePtr = (StringPtr)name;
    pb.fileParam.ioVRefNum = vol;
    pb.fileParam.ioFDirIndex = 0;
    pb.fileParam.ioDirID = dir;
    if (PBHGetFInfoSync(&pb) != noErr) return false;
    for (i = 0; i < gTKCN; i++) {
        if (gTKC[i].dir != dir || gTKC[i].name[0] != name[0]) continue;
        for (j = 1; j <= name[0] && gTKC[i].name[j] == name[j]; j++) ;
        if (j <= name[0]) continue;
        if (gTKC[i].mod == pb.fileParam.ioFlMdDat) return gTKC[i].tk;
        break;                           /* changed since: read again */
    }
    tk = TK_InFile(vol, dir, name);
    if (i == gTKCN) {                    /* a new entry (oldest replaced when full) */
        if (gTKCN < kTKCache) i = gTKCN++;
        else { i = gTKCNext; gTKCNext = (gTKCNext + 1) % kTKCache; }
    }
    gTKC[i].dir = dir;
    gTKC[i].mod = pb.fileParam.ioFlMdDat;
    CopyP(name, gTKC[i].name, 31);
    gTKC[i].tk = tk;
    return tk;
}

static void MarkTKs(void)
{
    short i, vol;
    long proj;
    Files_ProjectsDir(&vol, &proj);
    for (i = 0; i < gRowN; i++) {
        Row *r = &gRows[i];
        r->tk = 0;
        if (r->act != aOpenDoc || !r->file[0]) continue;
        r->tk = r->current ? Ed_HasTK() : DocHasTK(vol, r->arg, r->file);
    }
}

/* ---- Stats for Writers ------------------------------------------------ */

static void UIFont(short font, short size, short face);

static unsigned long gStatsShow;         /* milestones new when the blade opened */

static void Commas(long v, unsigned char *s)
{
    Str31 n;
    short i, len, k = 0;
    NumToString(v, n);
    len = n[0];
    s[0] = 0;
    for (i = 1; i <= len; i++) {
        s[++s[0]] = n[i];
        k = len - i;
        if (k > 0 && k % 3 == 0 && n[1] != '-') s[++s[0]] = ',';
    }
}

static void TimeText(long secs, unsigned char *s)
{
    Str31 n;
    s[0] = 0;
    if (secs >= 3600) {
        NumToString(secs / 3600, n); CopyP(n, s, 31); CStrCat(s, " h ");
    }
    NumToString((secs / 60) % 60, n);
    { short i; for (i = 1; i <= n[0]; i++) s[++s[0]] = n[i]; }
    CStrCat(s, " min");
}

static void StatRow(const char *label, long v, Boolean time)
{
    Row *r = AddRow(label, aInfo, 0);    /* a value row, not a heading */
    if (!r) return;
    if (time) TimeText(v, r->value); else Commas(v, r->value);
}

/* A long note, wrapped into rows the blade's width. */
static void Note(const char *t)
{
    unsigned char line[40];
    short n = (short)strlen(t), start = 0;
    UIFont(kGeneva, 10, 0);
    while (start < n) {
        short end = start, lastSpace = -1, w = 0;
        while (end < n && end - start < 38) {
            w += CharWidth(t[end]);
            if (w > kPanelW - 24) break;
            if (t[end] == ' ') lastSpace = end;
            end++;
        }
        if (end < n && lastSpace > start) end = lastSpace;
        line[0] = 0;
        while (start < end && line[0] < 38) line[++line[0]] = (unsigned char)t[start++];
        { Row *r = AddRow("", aInfo, 0); if (r) CopyP(line, r->text, 31); }
        while (start < n && t[start] == ' ') start++;
    }
}

/* A section heading: a blank line before it (not a rule: nothing should
   look tied to the section above), the name in bold. */
static void Heading(const char *t)
{
    Row *r;
    if (gRowN > 0) AddRow("", aNone, 0);
    r = AddRow(t, aNone, 0);
    if (r) r->title = 1;
}

static void BuildStats(void)
{
    const Prefs *p = Stats_Totals();
    short i, n, vol;
    long proj;
    const char *title, *note;
    unsigned long when;
    Boolean unseen;
    Row *r;
    DirItem *items;
    for (i = 0; i < Stats_MilestoneCount(); i++)   /* news first */
        if ((gStatsShow & (1UL << i)) && Stats_Milestone(i, &title, &note, &when, &unseen) && note) {
            Note(note);
            r = AddRow("", aNone, 0); if (r) r->sep = 1;
        }
    Heading("All writing");
    StatRow("New words", p->stWords, false);
    StatRow("Time writing", p->stSecs, true);
    StatRow("Days written on", p->stDays, false);
    StatRow("Documents made", p->stDocs, false);
    StatRow("Goals met", p->stGoals, false);
    StatRow("Cuts kept", p->stCuts, false);
    StatRow("Most words in a sitting", p->stBestWords, false);
    StatRow("Longest sitting", p->stBestSecs, true);
    Heading("Milestones reached");     /* each, with the day it was reached */
    for (i = 0, n = 0; i < Stats_MilestoneCount(); i++)
        if (Stats_Milestone(i, &title, &note, &when, &unseen)) {
            unsigned char d[32];
            short k, sp = 0;
            r = AddRow(title, aInfo, 0);
            if (!r) break;
            d[0] = 0;
            Doc_VersionStamp(when, d);   /* "Nov 28 19.40": keep "Nov 28" */
            for (k = 1; k <= d[0]; k++) if (d[k] == ' ' && ++sp == 2) { d[0] = (unsigned char)(k - 1); break; }
            CopyP(d, r->value, 31);
            /* plain, like the rows above (Robert): the drawer's dot and the
               note at the top already say a milestone is new */
            n++;
        }
    if (!n) AddRow("None yet: keep writing", aInfo, 0);
    Heading("Your writings");
    items = (DirItem *)NewPtr(sizeof(DirItem) * kMaxItems);
    if (!items) return;
    Files_ProjectsDir(&vol, &proj);
    n = Files_List(vol, proj, items, kMaxItems);
    for (i = 0; i < n; i++) {
        long w, secs, days;
        unsigned char v[32], t[32];
        if (!items[i].isFolder) continue;
        if (!Stats_ForWriting(vol, items[i].dirID, &w, &secs, &days) || (!w && !secs)) continue;
        r = AddRow("", aInfo, 0);        /* two lines (the comp): the name, */
        if (!r) break;
        CopyP(items[i].name, r->text, 31);
        Commas(w, v);
        TimeText(secs, t);
        CStrCat(v, w == 1 ? " word \245 " : " words \245 ");   /* (\245: a bullet) */
        { short k; for (k = 1; k <= t[0] && v[0] < 30; k++) v[++v[0]] = t[k]; }
        r = AddRow("", aInfo, 0);        /* then its words and time, indented */
        if (!r) break;
        CopyP(v, r->text, 31);
        r->indent = 1;
    }
    DisposePtr((Ptr)items);
}

static void BuildRows(void)
{
    Blade *b = &gStack[gDepth - 1];
    short vol;
    long dir, proj;
    Row *r;
    unsigned char name[40];
    gRowN = 0;
    switch (b->kind) {
    case kRoot:
        CopyP(Chrome_Title(), gBladeTitle, 63);
        if (ProjectOfDoc(&vol, &dir, &proj) && Files_FolderName(vol, proj, name)) {
            r = AddRow("", aPush, proj);
            CopyP(name, r->text, 31);
            r->arrow = 1;
            r->icon = 'f';                   /* the writing this document is in */
        }
        r = AddRow("Sections", Ed_HasHeadings() ? aPush : aNone, -kSections);
        r->arrow = 1;                        /* greyed until there are headings */
        r = AddRow("Focus", aPush, -kFocus); r->arrow = 1;
        GoalValue(r->value);                 /* "25 min" while one is set */
        r = AddRow("Find\311", aFind, 0); CStr("Cmd-F", r->value);
        r = AddRow("History", Doc_HasFile() ? aPush : aNone, -kHistory);
        r->arrow = 1;                        /* greyed until it has a file */
        r = AddRow("Export", aPush, -kExport); r->arrow = 1;
        r = AddRow("Stats for Writers", aPush, -kStats); r->arrow = 1;
        r->dot = Stats_HasUnseen();          /* a milestone not yet seen */
        r = AddRow("Settings", aPush, -kSettings); r->arrow = 1;
        r = AddRow("", aNone, 0); r->sep = 1;
        r = AddRow("Library\311", aLibrary, 0); CStr("Cmd-O", r->value);
        r = AddRow("Help", aHelp, 0); CStr("Cmd-?", r->value);
        r = AddRow("About\311", aAbout, 0);
        r = AddRow("Quit", aQuit, 0); CStr("Cmd-Q", r->value);
        break;
    case kProject:
    case kFolder:
        Files_ProjectsDir(&vol, &proj);
        if (!Files_FolderName(vol, b->dir, gBladeTitle)) gBladeTitle[0] = 0;
        BuildFolderRows(b->dir, b->kind == kProject && gDepth < kMaxDepth);
        r = AddRow("", aNone, 0); if (r) r->sep = 1;
        r = AddRow("New Document", aNewDoc, b->dir);     /* the writing grows */
        if (b->kind == kProject && gDepth < kMaxDepth)   /* one level of folders */
            AddRow("New Folder\311", aNewFolder, b->dir);
        break;
    case kSections:
        CStr("Sections", gBladeTitle);
        BuildSections();
        break;
    case kFocus:
        CStr("Focus", gBladeTitle);
        AddRow("Minutes", aNone, 0);
        AddRow("10 minutes", aGoal, 10);
        AddRow("15 minutes", aGoal, 15);
        AddRow("25 minutes", aGoal, 25);
        AddRow("45 minutes", aGoal, 45);
        AddRow("60 minutes", aGoal, 60);
        AddRow("Custom\311", aGoalOther, 'm');
        r = AddRow("", aNone, 0); r->sep = 1;
        AddRow("New words", aNone, 0);
        AddRow("250 words", aGoal, -250);
        AddRow("500 words", aGoal, -500);
        AddRow("1,000 words", aGoal, -1000);
        AddRow("Custom\311", aGoalOther, 'w');
        if (Chrome_GoalKind()) {
            r = AddRow("", aNone, 0); r->sep = 1;
            r = AddRow("Stop This Goal", aGoalOff, 0);
            GoalValue(r->value);
        }
        break;
    case kHistory:
        CStr("History", gBladeTitle);
        BuildHistory();
        break;
    case kExport:                        /* the comp: docs/sketches, Export */
        CStr("Export", gBladeTitle);
        AddRow("A copy of this document as", aNone, 0);
        AddRow("Plain Text\311", aExport, kExPlain);
        AddRow("Markdown\311", aExport, kExMarkdown);
        AddRow("Rich Text (RTF)\311", aExport, kExRTF);
        if (Export_IsScript()) AddRow("Fountain\311", aExport, kExFountain);
        if (ProjectOfDoc(&vol, &dir, &proj)) {
            r = AddRow("", aNone, 0); r->sep = 1;
            AddRow("The whole writing as", aNone, 0);
            AddRow("One Markdown File\311", aExport, kExWriting);
        }
        break;
    case kStats:
        CStr("Stats for Writers", gBladeTitle);
        BuildStats();
        break;
    case kGallery:
        CStr("Celebration Gallery", gBladeTitle);
        {
            short i;
            AddRow("Test builds only", aNone, 0);
            r = AddRow("", aNone, 0);    /* what the bell last did */
            Cel_BellNote(r->text);
            AddRow("Bell only", aCelPlay, -1);   /* the sound, alone */
            for (i = 0; i < Cel_Count(); i++) {
                r = AddRow("", aCelPlay, i);
                CStr(Cel_Name(i), r->text);
            }
        }
        break;
    case kSettings:
        CStr("Settings", gBladeTitle);
        /* three groups under grey headings: the app, the library, this
           document (shortcuts at the right, as for Library and Quit) */
        AddRow("App", aNone, 0);
        r = AddRow("Font", aFont, 0);  App_FontName(r->value);
        r = AddRow("Size", aSize, 0);  NumToString(Ed_BodySize(), r->value);
        r = AddRow("Word count", aWords, 0);    r->check = 1; r->checked = gWords;
        r = AddRow("Session clock", aClock, 0); r->check = 1; r->checked = gClock;
        r = AddRow("Celebrations", aCelQuiet, 0); r->check = 1; r->checked = !Cel_Quiet();
        r = AddRow("Smart quotes and dashes", aSmart, 0); r->check = 1; r->checked = Ed_Smart();
        r = AddRow("", aNone, 0); r->sep = 1;
        AddRow("Library", aNone, 0);
        r = AddRow("Move Library\311", aMoveLib, 0);
        if (!Files_LibraryPlace(r->value)) r->value[0] = 0;   /* the folder it's in */
        AddRow("Back Up Library\311", aBackup, 0);
        r = AddRow("", aNone, 0); r->sep = 1;
        AddRow("This document", aNone, 0);
        r = AddRow("Show Markdown", aMarks, 0); r->check = 1; r->checked = Ed_ShowMarks();
        CStr("Cmd-M", r->value);
        break;
    }
    if (b->sel >= gRowN) b->sel = gRowN - 1;
    if (b->sel < 0) b->sel = 0;
    while (b->sel < gRowN - 1 && (gRows[b->sel].sep || gRows[b->sel].act == aNone)
           && gRows[b->sel].text[0] == 0)
        b->sel++;
    if (b->kind == kHistory && b->sel == 0 && gRowN > 1)
        b->sel = 1;                      /* past the note: the latest version */
    if (b->kind == kProject || b->kind == kFolder) {   /* start on the open doc */
        short i;
        for (i = 0; i < gRowN; i++)
            if (gRows[i].current && b->top == 0 && b->sel == 0) b->sel = i;
    }
    MarkTKs();
}

/* ---- drawing ------------------------------------------------------------- */

static short VisibleRows(void)
{
    return (gWin->portRect.bottom - 2 * kInset - kRowsTop - kFootH) / kRowH;
}

static void UIFont(short font, short size, short face)
{
    TextFont(font);
    TextSize(size);
    TextFace(face);
}

static void FitTo(unsigned char *s, short w)
{
    if (StringWidth(s) <= w) return;
    while (s[0] > 1 && StringWidth(s) + CharWidth('\311') > w) s[0]--;
    s[++s[0]] = '\311';
}

static void DrawFrame(short x)
{
    Rect r;
    SetRect(&r, x, 0, x + kPanelW, gWin->portRect.bottom);
    EraseRect(&r);
    MoveTo(x + kPanelW - 1, 0);          /* edge + 2 px shadow */
    LineTo(x + kPanelW - 1, gWin->portRect.bottom);
    SetRect(&r, x + kPanelW, 0, x + kPanelW + 2, gWin->portRect.bottom);
    PaintRect(&r);
    MoveTo(x, kHeadH - 1);
    LineTo(x + kPanelW - 1, kHeadH - 1);
}

/* A panel lower in the stack: a clean white strip with its edge (14 px of
   a panel's text can't be read anyway); the top blade's edge and shadow
   show it lies over. A click on the strip goes back to it. */
static void DrawUnder(short level)
{
    short x = level * kStep;
    Rect r;
    SetRect(&r, x, 0, x + kPanelW + 2, gWin->portRect.bottom);
    FillRect(&r, &qd.gray);              /* the panel underneath is dimmed away:
                                            the blade is the only thing open */
}

static void DrawHeader(short x, Boolean root)
{
    Rect r;
    unsigned char t[64];
    short i;
    SetRect(&r, x + 6, gY + 2, x + 22, gY + 18);
    if (root) {                          /* the hamburger, as in the strip */
        for (i = 0; i < 3; i++) {
            Rect bar;
            SetRect(&bar, x + 8, gY + 5 + i * 4, x + 20, gY + 7 + i * 4);
            PaintRect(&bar);
        }
    } else {                             /* back: a plain chevron, as in the Library */
        UIFont(systemFont, 12, 0);
        MoveTo(x + 8, gY + 15);
        DrawString(PSTR("\p\307"));      /* << (MacRoman) */
    }
    UIFont(systemFont, 12, 0);
    CopyP(gBladeTitle, t, 63);
    FitTo(t, kPanelW - 34);
    MoveTo(x + 28, gY + 15);
    DrawString(t);
}

static void DrawRow(short i, short x, short y, Boolean sel)
{
    Row *r = &gRows[i];
    Rect box;
    unsigned char t[40];
    short tx = x + 10 + r->indent * 8, vw;
    SetRect(&box, x + 1, y, x + kPanelW - 2, y + kRowH);
    EraseRect(&box);
    if (r->sep) {
        MoveTo(x + 10, y + kRowH / 2);
        LineTo(x + kPanelW - 12, y + kRowH / 2);
        return;
    }
    UIFont(kGeneva, 10, 0);
    if (r->icon) {                       /* small folder or page, as in the
                                            Finder's list views */
        if (r->icon == 'f') {            /* same top (y+3) and bottom (y+13)
                                            as the page beside it */
            MoveTo(tx - 1, y + 4); LineTo(tx + 3, y + 4); LineTo(tx + 4, y + 3);
            LineTo(tx + 6, y + 3); LineTo(tx + 7, y + 4); LineTo(tx + 11, y + 4);
            LineTo(tx + 11, y + 13); LineTo(tx - 1, y + 13); LineTo(tx - 1, y + 4);   /* 2 px wider */
        } else {
            MoveTo(tx + 1, y + 3); LineTo(tx + 6, y + 3); LineTo(tx + 9, y + 6);
            LineTo(tx + 9, y + 13); LineTo(tx + 1, y + 13); LineTo(tx + 1, y + 3);
            MoveTo(tx + 6, y + 3); LineTo(tx + 6, y + 6); LineTo(tx + 9, y + 6);
        }
        tx += 15;
    }
    if (r->check) {
        Rect c;
        SetRect(&c, tx, y + 4, tx + 9, y + 13);
        FrameRect(&c);
        if (r->checked) { InsetRect(&c, 2, 2); PaintRect(&c); }
        tx += 15;
    }
    vw = r->value[0] ? StringWidth(r->value) + 8 : 0;
    if (r->tk || r->dot) {               /* a TK still to fill, or news: a dot */
        Rect d;
        short dx = x + kPanelW - 16 - (r->arrow ? 12 : 0);   /* clear of the › */
        SetRect(&d, dx, y + 6, dx + 5, y + 11);
        PaintOval(&d);
        vw += 10;
    }
    CopyP(r->text, t, 39);
    if (r->current || r->title) TextFace(bold);   /* a heading; the open document, wherever the
                                            selection is (a Window menu's ✓) */
    FitTo(t, x + kPanelW - 14 - vw - (r->arrow ? 10 : 0) - tx);
    MoveTo(tx, y + 12);
    DrawString(t);
    TextFace(0);
    if (r->value[0]) {
        UIFont(kGeneva, 9, 0);
        MoveTo(x + kPanelW - 12 - StringWidth(r->value) - (r->arrow ? 10 : 0), y + 12);
        DrawString(r->value);
        UIFont(kGeneva, 10, 0);
    }
    if (r->arrow) {
        MoveTo(x + kPanelW - 16, y + 12);
        DrawString(PSTR("\p\310"));      /* >> (MacRoman) stands in for › */
    }
    if (r->act == aNone && !r->check && !r->title && r->text[0]) {   /* inactive: grey it */
        PenPat(&qd.gray);
        PenMode(patBic);
        PaintRect(&box);
        PenNormal();
    }
    if (sel)                             /* one highlight: the selection */
        InvertRect(&box);
}

static void DrawTop(void)
{
    Blade *b = &gStack[gDepth - 1];
    short x = (gDepth - 1) * kStep, i, y, vis = VisibleRows();
    if (b->sel < b->top) b->top = b->sel;
    if (b->sel >= b->top + vis) b->top = b->sel - vis + 1;
    if (gDepth > 1) {                    /* a blade floats: inset card, 1 px
                                            frame, classic 1 px drop shadow */
        Rect c;
        gY = kInset;
        SetRect(&c, x, gY, x + kPanelW, PanelBottom());
        EraseRect(&c);
        FrameRect(&c);
        MoveTo(c.left + 1, c.bottom);    /* shadow: bottom and right */
        LineTo(c.right, c.bottom);
        LineTo(c.right, c.top + 1);
        MoveTo(x, gY + kHeadH - 1);
        LineTo(x + kPanelW - 1, gY + kHeadH - 1);
    } else {
        gY = 0;
        DrawFrame(x);
    }
    DrawHeader(x, gDepth == 1);
    for (i = b->top, y = gY + kRowsTop; i < gRowN && i < b->top + vis; i++, y += kRowH)
        DrawRow(i, x, y, i == b->sel);
    UIFont(kGeneva, 9, 0);
    MoveTo(x + 10, PanelBottom() - 5);
    if (gDepth == 1) DrawString(PSTR("\pCmd-\\ closes"));
    else DrawString(PSTR("\pArrows move \245 Esc back"));
}

static void DimPage(void)
{
    PenPat(&qd.gray);                    /* 50% dither over the page */
    PenMode(patOr);
    PaintRect(&gWin->portRect);
    PenNormal();
}

/* The drawer over the page. repaint: draw the page first (an update);
   opening from the writing view, the page is already there, so the dither
   goes straight over it, with no blank-and-redraw flash. */
static void DrawOver(Boolean repaint)
{
    short i;
    if (!gOpen) return;
    SetPort(gWin);
    if (repaint) {
        Ed_Hold(false);                  /* the page under the dither */
        Chrome_Hold(false);
        Ed_DrawAll();
        Chrome_Draw();
        Bar_Draw();                      /* the find bar, if open */
    }
    Ed_Hold(true);
    Chrome_Hold(true);
    DimPage();
    for (i = 0; i < gDepth - 1; i++)
        DrawUnder(i);
    BuildRows();
    DrawTop();
}

void Drawer_Draw(void) { DrawOver(true); }

/* ---- navigation ---------------------------------------------------------- */

static void Push(short kind, long dir)
{
    if (gDepth >= kMaxDepth) return;
    gStack[gDepth].kind = kind;
    gStack[gDepth].dir = dir;
    gStack[gDepth].sel = gStack[gDepth].top = 0;
    gDepth++;
    DrawUnder(gDepth - 2);               /* the panel it covers dims */
    BuildRows();
    DrawTop();
}

/* Back a blade: only what the closed blade uncovers changes. Left of the
   blade beneath's right edge it was the same gray as the dimmed panels
   under it; right of that, the dimmed page shows again. So the page is
   drawn and dimmed in that strip alone (clipped), then the blade beneath
   is drawn whole: no repaint of the page, no flash. */
static void Pop(void)
{
    short right, left;
    Rect strip;
    if (gDepth <= 1) { Drawer_Close(); return; }
    right = (gDepth - 1) * kStep + kPanelW + 2;          /* closing blade's edge */
    gDepth--;
    left = gDepth > 1 ? (gDepth - 2) * kStep + kPanelW + 2   /* gray under it */
                      : kPanelW + 2;                        /* the root frame */
    SetPort(gWin);
    SetRect(&strip, left, 0, right + 1, gWin->portRect.bottom);
    ClipRect(&strip);
    Ed_Hold(false);
    Chrome_Hold(false);
    Ed_DrawAll();
    Chrome_Draw();
    Bar_Draw();                          /* the find bar, if open */
    Ed_Hold(true);
    Chrome_Hold(true);
    DimPage();
    ClipRect(&gWin->portRect);
    BuildRows();
    DrawTop();
}

/* ---- from a blade to the companion window (0.07, Robert's pick: A) ---- */

/* Where row i sits on the screen now. */
static void RowRect(short i, Rect *r)
{
    short x = (gDepth - 1) * kStep;
    short y = gY + kRowsTop + (i - gStack[gDepth - 1].top) * kRowH;
    SetRect(r, x + 1, y, x + kPanelW - 2, y + kRowH);
}

/* The Finder's zoom: twelve dotted outlines from one rectangle to
   another (a row picked to the screen's edge, and back on closing), one a
   tick, each drawn and taken away in XOR, so nothing is left behind and
   it costs a Mac Plus almost nothing. */
void Drawer_Zoom(const Rect *from, const Rect *to)
{
    Rect r;
    short k;
    unsigned long start;
    SetPort(gWin);
    PenPat(&qd.gray);
    PenMode(patXor);
    start = TickCount();   /* on a clock, not a tick per step: */
    for (k = 1; k <= 12; k++) {          /* the whole zoom takes 10 ticks
                                            (a sixth of a second), and a slow
                                            step doesn't add to it */
        r.left   = from->left   + (short)((long)(to->left   - from->left)   * k / 12);
        r.top    = from->top    + (short)((long)(to->top    - from->top)    * k / 12);
        r.right  = from->right  + (short)((long)(to->right  - from->right)  * k / 12);
        r.bottom = from->bottom + (short)((long)(to->bottom - from->bottom) * k / 12);
        FrameRect(&r);
        while (TickCount() - start < (unsigned long)(k * 10 / 12)) ;
        FrameRect(&r);                   /* (XOR: gone again) */
    }
    PenNormal();
}

/* From a row to the companion window: the drawer goes without redrawing
   the page (the window draws it once, whole, when it opens), then the
   zoom from the row. Already open: the plain close redraws it. */
static void ToWindow(short i)
{
    Rect from;
    RowRect(i, &from);
    if (Bar_IsOpen()) { Drawer_Close(); Bar_SetOrigin(&from); return; }
    gByHover = false;
    gOpen = false;
    Ed_Hold(false);
    Chrome_Hold(false);
    Drawer_Zoom(&from, &gWin->portRect);
    Bar_SetOrigin(&from);
}

static void Activate(short i)
{
    Row *r;
    Blade *b = &gStack[gDepth - 1];
    if (i < 0 || i >= gRowN) return;
    r = &gRows[i];
    b->sel = i;
    switch (r->act) {
    case aPush:
        if (r->arg == -kSections) Push(kSections, 0);
        else if (r->arg == -kSettings) Push(kSettings, 0);
        else if (r->arg == -kExport) Push(kExport, 0);
        else if (r->arg == -kFocus) Push(kFocus, 0);
        else if (r->arg == -kStats) {
            gStatsShow = Stats_Totals()->stUnseen;   /* shown while it's open */
            Stats_MarkSeen();
            Push(kStats, 0);
        }
        else if (r->arg == -kHistory) {
            Doc_Suspend();               /* what's on the page is the latest */
            Push(kHistory, 0);
        }
        else Push(gDepth == 1 ? kProject : kFolder, r->arg);
        break;
    case aOpenDoc: {
        short wd, vol;
        long proj;
        if (r->current) {                /* the page you're on: back to it */
            Drawer_Close();
            break;
        }
        Files_ProjectsDir(&vol, &proj);
        if (Files_WDFor(vol, r->arg, &wd) && Doc_OpenAt(r->file, wd))
            Drawer_Close();              /* the document shows; drawer goes */
        else
            SysBeep(1);
        break;
    }
    case aJump:
        Drawer_Close();
        Ed_SetCaret(r->arg);
        break;
    case aLibrary:
        Drawer_Close();
        Lib_Open();
        break;
    case aQuit:
        Drawer_Close();
        App_Quit();
        break;
    case aFont:
        App_CycleFont();
        BuildRows();
        DrawTop();
        break;
    case aSize:
        App_StepSize(1);
        BuildRows();
        DrawTop();
        break;
    case aWords:
    case aClock:
        if (r->act == aWords) gWords = !gWords; else gClock = !gClock;
        App_SetStatusParts(gWords, gClock);
        BuildRows();
        DrawTop();
        break;
    case aMarks:
        Doc_ToggleMarks();
        BuildRows();
        DrawTop();
        break;
    case aNewDoc: {                      /* a new page in this writing */
        short wd, vol;
        long proj;
        Files_ProjectsDir(&vol, &proj);
        if (!Files_WDFor(vol, r->arg, &wd)) { SysBeep(1); break; }
        Drawer_Close();
        Doc_SetNewFolder(wd);
        Doc_New();
        break;
    }
    case aNewFolder: {                   /* inside a writing: chapters, say */
        unsigned char name[40];
        short vol;
        long proj, nd;
        Boolean ok = Lib_AskFolderName(name);
        Files_ProjectsDir(&vol, &proj);
        if (ok && !Files_NewFolder(vol, r->arg, name, &nd))
            SysBeep(1);                  /* the name is taken */
        Drawer_Draw();                   /* the dialog drew over the drawer */
        break;
    }
    case aGoal:                          /* minutes > 0, words < 0 */
        Drawer_Close();
        Chrome_SetGoal(r->arg > 0 ? 'm' : 'w', r->arg > 0 ? r->arg : -r->arg);
        break;
    case aGoalOther:
        Drawer_Close();
        Cmd_Run(r->arg == 'm' ? cFocusMinutes : cFocusWords);
        break;
    case aGoalOff:
        Drawer_Close();
        Chrome_SetGoal(0, 0);
        break;
    case aHead:                          /* a folder heading its documents */
        break;
    case aVersion:                       /* shown in place, read only; Cmd-< and
                                            Cmd-> step, Esc is now, Cmd-K opens
                                            it as a copy */
        ToWindow(i);
        Bar_View((short)r->arg);
        break;
    case aFindVersions:                  /* the latest version, Find ready */
        ToWindow(i);
        if (Bar_View(-1)) Bar_OpenFind();
        break;
    case aFind:
        ToWindow(i);
        Bar_OpenFind();
        break;
    case aHelp:
        ToWindow(i);
        Bar_Help();
        break;
    case aExport:                        /* the Save dialog, over the page */
        Drawer_Close();
        Export_Run((char)r->arg);
        break;
    case aSmart:                         /* curly quotes, em dashes: as typed */
        {   static Prefs p;
            Ed_SetSmart(!Ed_Smart());
            Prefs_Load(&p);
            p.smartType = Ed_Smart() ? 1 : 0;
            Prefs_Save(&p);
        }
        r->checked = Ed_Smart();
        Drawer_Draw();
        break;
    case aCelQuiet:
        Cel_SetQuiet(!Cel_Quiet());
        r->checked = !Cel_Quiet();
        Drawer_Draw();
        break;
    case aCelPlay:                       /* the gallery: play it on the page, */
        gGallerySel = gStack[gDepth - 1].sel;   /* then come back to this row */
        gGalleryTop = gStack[gDepth - 1].top;
        Drawer_Close();
        Cel_Play((short)r->arg);
        gGalleryBack = true;
        break;
    case aAbout:
        Drawer_Close();
        About_Open();
        break;
    case aMoveLib:
        Drawer_Close();
        App_MoveLibrary();
        break;
    case aBackup:
        Drawer_Close();
        App_BackupLibrary();
        break;
    }
}

/* ---- open / close / input ------------------------------------------------- */

void Drawer_Init(WindowPtr w)
{
    Prefs p;
    gWin = w;
    gStack[0].kind = kRoot;
    gStack[0].sel = gStack[0].top = 0;
    Prefs_Load(&p);
    gWords = !(p.hide & 1);
    gClock = !(p.hide & 2);
}

void Drawer_Open(void)
{
    short vol;
    long dir, proj;
    Cel_Stop();                          /* a card covers the page: no square */
    if (gOpen) { Drawer_Close(); return; }   /* Cmd-\ toggles */
    /* reopen to the project/folder blade last used (switching files stays
       one click), if it's still this document's project; otherwise the
       main panel (Settings and Sections open fresh) */
    if (gDepth > 1 && !(gStack[1].kind == kProject
                        && ProjectOfDoc(&vol, &dir, &proj) && proj == gStack[1].dir))
        gDepth = 1;
    if (gDepth > 2)                      /* never a folder's own blade: the */
        gDepth = 2;                      /* writing's list, all its folders,
                                            the open one shown open in it */
    if (gDepth == 2)
        gStack[1].sel = gStack[1].top = 0;   /* (it starts on the open document) */
    {
        Prefs p;                         /* the palette may have changed them */
        Prefs_Load(&p);
        gWords = !(p.hide & 1);
        gClock = !(p.hide & 2);
    }
    gOpen = true;
    GetMouse(&gLastPt);                  /* only a move takes the highlight */
    Ed_HideCaret();                      /* no cursor left under the dither */
    DrawOver(false);
}

/* Straight to a blade: 's' Sections, 't' Settings (the palette). */
void Drawer_OpenBlade(char which)
{
    if (gOpen) Drawer_Close();
    gDepth = 1;
    Drawer_Open();
    if (which == 'h') {
        if (!Doc_HasFile()) { SysBeep(1); return; }
        Doc_Suspend();
        Push(kHistory, 0);
    } else if (which == 'g')
        Push(kGallery, 0);
    else if (which == 'x') {
        gStatsShow = Stats_Totals()->stUnseen;
        Stats_MarkSeen();
        Push(kStats, 0);
    } else
        Push(which == 's' ? kSections : kSettings, 0);
}

void Drawer_Close(void)
{
    gByHover = false;
    if (!gOpen) return;
    gOpen = false;
    Ed_Hold(false);
    Chrome_Hold(false);
    SetPort(gWin);
    {   /* the strip and footer bands: hidden chrome doesn't clear itself */
        Rect r = gWin->portRect;
        r.bottom = kStripH;
        EraseRect(&r);
        r = gWin->portRect;
        r.top = r.bottom - kFooterH;
        EraseRect(&r);
    }
    Ed_DrawAll();                        /* lines replace the dither in place */
    Chrome_Draw();
    Bar_Draw();                          /* the find bar, if open */
}

Boolean Drawer_IsOpen(void) { return gOpen; }

/* The gallery stays put while testing: after a celebration it played ends,
   the gallery opens again on the same row, until Esc. A key or click
   during the animation means the writer moved on: no return. */
void Drawer_GalleryCancel(void) { gGalleryBack = false; }

void Drawer_GalleryIdle(void)
{
    if (!gGalleryBack || gOpen || Cel_Active()) return;
    gGalleryBack = false;
    Drawer_OpenBlade('g');
    gStack[gDepth - 1].sel = gGallerySel;
    gStack[gDepth - 1].top = gGalleryTop;
    DrawTop();
}

static void MoveSel(short d)
{
    Blade *b = &gStack[gDepth - 1];
    short i = b->sel;
    do {
        i += d;
    } while (i >= 0 && i < gRowN && (gRows[i].sep || (gRows[i].act == aNone && !gRows[i].check)));
    if (i < 0 || i >= gRowN) return;
    b->sel = i;
    DrawTop();
}

void Drawer_Key(EventRecord *ev)
{
    unsigned char c = (unsigned char)(ev->message & charCodeMask);
    gTouched = true;
    switch (c) {
    case 0x1E: MoveSel(-1); break;                       /* up */
    case 0x1F: MoveSel(1); break;                        /* down */
    case 0x1D: case '\r': case 0x03:                     /* right, return */
        Activate(gStack[gDepth - 1].sel);
        break;
    case 0x1C: case 0x1B: Pop(); break;                  /* left, esc */
    }
}

/* Opened by hovering: if the pointer leaves the drawer before anything in
   it is touched, it closes again, quietly. */
void Drawer_OpenByHover(void)
{
    if (gOpen) return;
    Drawer_Open();
    gByHover = true;
    gTouched = false;
    gHoverOpened = TickCount();
}

/* The pointer moves the highlight, as down a menu: moving over a row
   picks it (a click then opens it). Keys still move it too; the pointer
   only takes over when it moves. */

static void TrackPointer(Point m)
{
    Blade *b = &gStack[gDepth - 1];
    short x = (gDepth - 1) * kStep, y0, i, old, vis = VisibleRows();
    if (m.h == gLastPt.h && m.v == gLastPt.v) return;
    gLastPt = m;
    gY = gDepth > 1 ? kInset : 0;
    y0 = gY + kRowsTop;
    if (m.h < x || m.h >= x + kPanelW || m.v < y0) return;
    i = b->top + (m.v - y0) / kRowH;
    if (i >= gRowN || i >= b->top + vis || i == b->sel) return;
    if (gRows[i].sep || gRows[i].act == aNone || gRows[i].act == aHead) return;
    old = b->sel;
    b->sel = i;
    SetPort(gWin);
    if (old >= b->top && old < b->top + vis)
        DrawRow(old, x, y0 + (old - b->top) * kRowH, false);
    DrawRow(i, x, y0 + (i - b->top) * kRowH, true);
}

void Drawer_Idle(void)
{
    Point m;
    if (!gOpen) return;
    SetPort(gWin);
    GetMouse(&m);
    TrackPointer(m);
    if (!gByHover || gTouched) return;
    if (m.h > (gDepth - 1) * kStep + kPanelW + 12 || m.v > gWin->portRect.bottom
        || m.h < -4 || m.v < -4)
        Drawer_Close();
}

void Drawer_Click(Point pt, EventRecord *ev)
{
    short x = (gDepth - 1) * kStep, i;
    (void)ev;
    gTouched = true;
    if (pt.h >= x + kPanelW + 2) { Drawer_Close(); return; }   /* the page */
    if (pt.h < x) {                      /* a strip underneath: back to it */
        short level = pt.h / kStep + 1;
        if (level < 1) level = 1;
        gDepth = level;
        Drawer_Draw();
        return;
    }
    gY = gDepth > 1 ? kInset : 0;
    if (pt.v < gY + kHeadH) {
        if (pt.h >= x + 4 && pt.h < x + 24) {            /* hamburger / back */
            if (gDepth == 1 && gByHover && TickCount() - gHoverOpened < 90)
                return;                  /* the click meant open: the hover
                                            beat it there, so it stays open */
            Pop();
        }
        return;
    }
    if (pt.v < gY + kRowsTop) return;
    i = gStack[gDepth - 1].top + (pt.v - gY - kRowsTop) / kRowH;
    if (i < gRowN && !gRows[i].sep && (gRows[i].act != aNone)) {
        if (gRows[i].act == aSize && (ev->modifiers & optionKey)) {
            App_StepSize(-1);            /* Option-click: smaller */
            BuildRows();
            DrawTop();
            return;
        }
        Activate(i);
    }
}
