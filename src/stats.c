/*
 * Stats for Writers (DESIGN.md: Stats for Writers; the principle "how we
 * respect the people who write with it").
 *
 * Totals that only grow: new words, time writing, days written on,
 * documents made, Focus goals met, cuts kept, and the longest sitting.
 * Nothing is lost by a day missed: there are no streaks. The totals live
 * in the preferences; each writing also keeps its own (words, time, days)
 * in an invisible "Writing Stats" file in its folder, so they travel with
 * it. Changes are held in memory and written now and then (at a save, at
 * most every two minutes, and when the document changes or the app quits),
 * so a floppy isn't written on every pause.
 *
 * MILESTONES
 *   One table, kMilestones: what it counts, the number to reach, a short
 *   title (said in the celebration and listed in the blade) and an
 *   optional longer note (shown at the top of the blade until it's been
 *   read). When one is reached it plays a celebration at the next pause
 *   and puts a dot on the drawer's "Stats for Writers" row until the blade
 *   is opened.
 *
 * ADDING A MILESTONE
 *   Add a line to kMilestones. 'what' is one of:
 *     'w' new words         'h' hours writing    'd' days written on
 *     'n' documents made    'g' goals met        'c' cuts kept
 *     's' words in one sitting  'y' years since the first word
 *     'f' footnotes added
 *   Keep the table at 32 lines or fewer (one bit each in the preferences),
 *   and add new lines at the end: a milestone's place in the table is its
 *   identity, so moving lines would mix up what was already reached.
 *   To count something new, add a field to Prefs (files.h, at the end), a
 *   Stats_Note... function that adds to it, a letter here, and a case in
 *   Value().
 */
#include "stats.h"
#include "files.h"
#include "document.h"
#include "editor.h"
#include "celebrate.h"
#include <Files.h>
#include <OSUtils.h>
#include <Memory.h>
#include <TextUtils.h>
#include <string.h>

typedef struct {
    char        what;
    long        at;
    const char *title;
    const char *note;                    /* or NULL */
} Milestone;

static const Milestone kMilestones[] = {
    { 'w',   1000L, "1,000 words",
      "Congratulations! You've typed 1,000 words using Mac MD Write. If so "
      "inclined, please give us feedback on what works and doesn't for you, "
      "and what features you feel are important to add. Scan the code in "
      "About or Help to reach us. We are grateful for the critique!" },
    { 'w',  10000L, "10,000 words", NULL },
    { 'w',  50000L, "50,000 words", "The length of a novel's first draft." },
    { 'w', 100000L, "100,000 words", NULL },
    { 'w', 250000L, "250,000 words", NULL },
    { 'h',     10L, "10 hours writing", NULL },
    { 'h',     50L, "50 hours writing", NULL },
    { 'h',    100L, "100 hours writing", NULL },
    { 'h',    500L, "500 hours writing", NULL },
    { 'd',      7L, "Written on 7 days", NULL },
    { 'd',     30L, "Written on 30 days", NULL },
    { 'd',    100L, "Written on 100 days", NULL },
    { 'd',    365L, "Written on 365 days", NULL },
    { 'n',      1L, "Your first document", NULL },
    { 'n',     10L, "10 documents", NULL },
    { 'n',     50L, "50 documents", NULL },
    { 'g',      1L, "Your first goal met", NULL },
    { 'g',     10L, "10 goals met", NULL },
    { 'g',     50L, "50 goals met", NULL },
    { 'g',    100L, "100 goals met", NULL },
    { 'c',      1L, "Your first cut", "Kill your darlings: it's kept in Cuts, just in case." },
    { 'c',    100L, "100 cuts kept", NULL },
    { 's',   1000L, "1,000 words in one sitting", NULL },
    { 'y',      1L, "A year of writing here", "One year since your first word in Mac MD Write." },
    { 'f',      1L, "Your first footnote", NULL },
};
#define kMilestoneN ((short)(sizeof kMilestones / sizeof kMilestones[0]))

#define kSitPause   (10L * 60 * 60)      /* a sitting ends after 10 min idle (ticks) */
#define kFlushTicks (2L * 60 * 60)       /* write at most every two minutes */

static Prefs gP;                         /* the totals, in memory */
static Boolean gLoaded, gDirty;
static unsigned long gLastFlush, gTickFrom;
static long  gSitWords, gSitSecsT;       /* this sitting (secs in ticks) */
static short gPending = -1;              /* a milestone to celebrate at a pause */

/* this writing's share, waiting to be written to its Writing Stats file */
static short gWVol;
static long  gWDir, gWWords, gWTicks;
static Boolean gWDay;

typedef struct { long words, secs, days; unsigned long lastDay; } WStats;
#define kWStatsName "\pWriting Stats"

static void Load(void)
{
    if (gLoaded) return;
    Prefs_Load(&gP);
    gLoaded = true;
}

static unsigned long Today(void)
{
    unsigned long s;
    GetDateTime(&s);
    return s / 86400UL;
}

static long Value(char what)
{
    switch (what) {
    case 'w': return gP.stWords;
    case 'h': return gP.stSecs / 3600;
    case 'd': return gP.stDays;
    case 'n': return gP.stDocs;
    case 'g': return gP.stGoals;
    case 'c': return gP.stCuts;
    case 's': return gP.stBestWords;
    case 'y': return gP.stFirstDay ? (long)((Today() - gP.stFirstDay) / 365) : 0;
    case 'f': return gP.stFootnotes;
    }
    return 0;
}

static void Check(void)
{
    short i;
    for (i = 0; i < kMilestoneN; i++) {
        unsigned long bit = 1UL << i;
        if (gP.stReached & bit) continue;
        if (Value(kMilestones[i].what) >= kMilestones[i].at) {
            unsigned long now;
            GetDateTime(&now);
            gP.stReached |= bit;
            gP.stUnseen |= bit;
            gP.stWhen[i] = now;
            gDirty = true;
            if (gPending < 0) gPending = i;   /* one show at a time */
        }
    }
}

/* ---- the writing's own file --------------------------------------------- */

static Boolean ReadW(short vol, long dir, WStats *w)
{
    short ref;
    long n = sizeof *w;
    memset(w, 0, sizeof *w);
    if (HOpen(vol, dir, (ConstStr255Param)kWStatsName, fsRdPerm, &ref) != noErr) return false;
    FSRead(ref, &n, (Ptr)w);
    FSClose(ref);
    return true;
}

static void WriteW(short vol, long dir, const WStats *w)
{
    short ref;
    long n = sizeof *w;
    HParamBlockRec pb;
    OSErr err = HCreate(vol, dir, (ConstStr255Param)kWStatsName, 'MMDW', 'STAT');
    if (err != noErr && err != dupFNErr) return;
    if (HOpen(vol, dir, (ConstStr255Param)kWStatsName, fsWrPerm, &ref) != noErr) return;
    FSWrite(ref, &n, (Ptr)w);
    FSClose(ref);
    if (err == noErr) {                  /* new: invisible, not a document */
        pb.fileParam.ioCompletion = NULL;
        pb.fileParam.ioNamePtr = (StringPtr)kWStatsName;
        pb.fileParam.ioVRefNum = vol;
        pb.fileParam.ioFDirIndex = 0;
        pb.fileParam.ioDirID = dir;
        if (PBHGetFInfoSync(&pb) == noErr) {
            pb.fileParam.ioFlFndrInfo.fdFlags |= 0x4000;
            pb.fileParam.ioDirID = dir;
            PBHSetFInfoSync(&pb);
        }
    }
}

Boolean Stats_ForWriting(short vol, long dir, long *words, long *secs, long *days)
{
    WStats w;
    Boolean ok = ReadW(vol, dir, &w);
    if (vol == gWVol && dir == gWDir) {  /* what isn't written yet */
        w.words += gWWords;
        w.secs += gWTicks / 60;
        if (gWDay) w.days++;
    }
    *words = w.words; *secs = w.secs; *days = w.days;
    return ok || (vol == gWVol && dir == gWDir);
}

/* Which writing the open document is in (its folder in My Writings). */
static Boolean CurrentWriting(short *vol, long *dir)
{
    long d, proj;
    short v;
    if (!Doc_Location(&v, &d)) return false;
    if (!Files_ProjectOf(v, d, &proj)) return false;
    *vol = v; *dir = proj;
    return true;
}

/* Pending changes now belong to the writing they were made in. Looked up
   once per document (a file-system call): a page that isn't in a writing
   yet isn't asked again on every idle. */
static Boolean gWAsked;

static void Attribute(void)
{
    short v;
    long d;
    if (gWDir || gWAsked) return;
    gWAsked = true;
    if (CurrentWriting(&v, &d)) { gWVol = v; gWDir = d; }
}

void Stats_Flush(Boolean force)
{
    unsigned long now = TickCount();
    if (!gLoaded || (!gDirty && !gWWords && !gWTicks && !gWDay)) return;
    if (!force && now - gLastFlush < kFlushTicks) return;
    if (gWDir && (gWWords || gWTicks || gWDay)) {
        WStats w;
        unsigned long today = Today();
        ReadW(gWVol, gWDir, &w);
        w.words += gWWords;
        w.secs += gWTicks / 60;
        if (gWDay && w.lastDay != today) { w.days++; w.lastDay = today; }
        WriteW(gWVol, gWDir, &w);
    }
    gWWords = 0; gWTicks %= 60; gWDay = false; gWDir = 0;
    gWAsked = false;                     /* the next change asks again */
    if (gDirty) {                        /* merge: others may have saved Prefs */
        static Prefs p;                  /* (large: not on the stack) */
        Prefs_Load(&p);
        BlockMove(&gP.stWords, &p.stWords,
                  sizeof(Prefs) - ((char *)&gP.stWords - (char *)&gP));
        Prefs_Save(&p);
        gDirty = false;
    }
    gLastFlush = now;
}

/* ---- what the app tells us ---------------------------------------------- */

static void Day(void)
{
    unsigned long t = Today();
    if (gP.stLastDay != t) {
        gP.stLastDay = t;
        gP.stDays++;
        if (!gP.stFirstDay) gP.stFirstDay = t;
        gWDay = true;
        gDirty = true;
    }
}

static Boolean gHeld;

void Stats_NoteWords(long added)
{
    if (added <= 0 || Ed_Viewing() || gHeld) return;
    Load();
    Attribute();
    Day();
    gP.stWords += added;
    gSitWords += added;
    gWWords += added;
    if (gSitWords > gP.stBestWords) gP.stBestWords = gSitWords;
    gDirty = true;
    Check();
}

void Stats_Tick(unsigned long lastKey)   /* every idle: time while writing */
{
    static long carry;                   /* ticks not yet a whole second */
    unsigned long now = TickCount();
    Load();
    if (now - lastKey > kSitPause) {     /* a long pause ends the sitting */
        gSitWords = 0;
        gSitSecsT = 0;
    }
    if (gTickFrom && now - lastKey < 60L * 60) {   /* typed in the last minute */
        long d = (long)(now - gTickFrom);
        if (d > 0 && d < 600) {
            Attribute();
            gSitSecsT += d;
            gWTicks += d;
            carry += d;
            if (carry >= 60) { gP.stSecs += carry / 60; carry %= 60; gDirty = true; }
            if (gSitSecsT / 60 > gP.stBestSecs) { gP.stBestSecs = gSitSecsT / 60; gDirty = true; }
            Check();
        }
    }
    gTickFrom = now;
}

/* Documents the app makes itself (the Product Guide on first launch)
   aren't the writer's: counting stops while they're made. */
void Stats_Hold(Boolean held) { gHeld = held; }

void Stats_DocMade(void)   { if (gHeld) return; Load(); gP.stDocs++;  gDirty = true; Check(); }
void Stats_GoalMet(void)   { Load(); gP.stGoals++; gDirty = true; Check(); }
void Stats_CutKept(void)   { Load(); gP.stCuts++;  gDirty = true; Check(); }
void Stats_FootnoteAdded(void) { Load(); gP.stFootnotes++; gDirty = true; Check(); }

/* At a pause: celebrate a milestone reached while typing, and write the
   totals now and then. */
void Stats_Pause(void)
{
    if (gPending >= 0) {
        unsigned char t[64];
        const char *c = kMilestones[gPending].title;
        t[0] = 0;
        while (*c && t[0] < 60) t[++t[0]] = (unsigned char)*c++;
        gPending = -1;
        Cel_Milestone(t);
        Check();                         /* another one waiting? next pause */
    }
    Stats_Flush(false);
    Cel_Flush();                         /* the celebration decks, likewise */
}

void Stats_DocumentChanging(void)        /* another document is opening */
{
    Stats_Flush(true);
    gWAsked = false;
}

/* ---- for the blade ------------------------------------------------------- */

const Prefs *Stats_Totals(void) { Load(); return &gP; }
Boolean Stats_HasUnseen(void) { Load(); return gP.stUnseen != 0; }
short Stats_MilestoneCount(void) { return kMilestoneN; }
Boolean Stats_Milestone(short i, const char **title, const char **note,
                        unsigned long *when, Boolean *unseen)
{
    Load();
    if (i < 0 || i >= kMilestoneN || !(gP.stReached & (1UL << i))) return false;
    *title = kMilestones[i].title;
    *note = kMilestones[i].note;
    *when = gP.stWhen[i];
    *unseen = (gP.stUnseen & (1UL << i)) != 0;
    return true;
}

void Stats_MarkSeen(void)
{
    Load();
    if (!gP.stUnseen) return;
    gP.stUnseen = 0;
    gDirty = true;
    Stats_Flush(true);
}
