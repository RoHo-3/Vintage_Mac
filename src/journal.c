#include "journal.h"
#include "textbuf.h"
#include "editor.h"

#include <Files.h>
#include <OSUtils.h>

#define kJournalType  'MDWJ'
#define kCreator      'MMDW'
#define kVersion      1
#define kMaxJournal   (1024L * 1024)      /* bigger journals aren't replayed */
#define kSnapshotEvery 64                 /* checkpoints between snapshots */

static Boolean gAttached;
static Str63   gName;                     /* "<base>.hist" */
static short   gVRef;
static Ptr     gOps;                      /* pending edit ops */
static long    gOpsLen, gOpsCap;
static Boolean gNeedSnapshot = true;
static short   gSinceSnapshot;
static unsigned char gPrefs;              /* per-document settings */
static Boolean gPrefsDirty;
static Boolean gRelinked;                 /* an 'L' since the last checkpoint */
static short   gCacheN = -1;             /* History's index (see JR_Versions) */

/* ---- helpers ------------------------------------------------------------ */

static void Put32(unsigned char *p, unsigned long v)
{
    p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);  p[3] = (unsigned char)v;
}

static unsigned long Get32(const unsigned char *p)
{
    return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16)
         | ((unsigned long)p[2] << 8) | p[3];
}

static unsigned short Sum(const unsigned char *p, long n)
{
    unsigned short s = 0;
    while (n-- > 0) s += *p++;
    return s;
}

unsigned long JR_Hash(void)
{
    long len = TB_Len(), i;
    unsigned long h = 5381;
    const char *p1, *p2;
    long n1, n2;
    TB_Runs(0, len, &p1, &n1, &p2, &n2);
    for (i = 0; i < n1; i++) h = h * 33 + (unsigned char)p1[i];
    for (i = 0; i < n2; i++) h = h * 33 + (unsigned char)p2[i];
    return (h ^ (unsigned long)len) & 0xFFFFFFFFUL;   /* 32-bit everywhere */
}

static unsigned long Now(void)
{
    unsigned long t;
    GetDateTime(&t);
    return t;
}

static Boolean Reserve(long extra)
{
    long cap;
    Ptr p;
    if (gOpsLen + extra <= gOpsCap) return true;
    cap = gOpsCap ? gOpsCap * 2 : 1024;
    while (cap < gOpsLen + extra) cap *= 2;
    p = NewPtr(cap);
    if (!p) return false;
    if (gOps) {
        BlockMove(gOps, p, gOpsLen);
        DisposePtr(gOps);
    }
    gOps = p;
    gOpsCap = cap;
    return true;
}

/* ---- recording ----------------------------------------------------------- */

static void Record(unsigned char *buf, long *n, char type,
                   const unsigned char *head, long headLen,
                   const char *body, long bodyLen, Boolean bodyFromText);

/* Journals are bookkeeping: the Finder's invisible flag keeps them out of
   sight beside their documents (as the system's own files are). */
static void Hide(const unsigned char *name, short vRef)
{
    FInfo fi;
    if (GetFInfo(name, vRef, &fi) == noErr && !(fi.fdFlags & 0x4000)) {
        fi.fdFlags |= 0x4000;            /* fInvisible */
        SetFInfo(name, vRef, &fi);
    }
}

void JR_HistoryName(const unsigned char *md, unsigned char *out)
{
    short n = md[0], i, k = 0;
    if (n > 3 && md[n - 2] == '.' && md[n - 1] == 'm' && md[n] == 'd')
        n -= 3;
    if (n > 26) n = 26;                   /* + ".hist" fits HFS\'s 31 */
    for (i = 1; i <= n; i++) out[++k] = md[i];
    {
        const char *ext = ".hist";
        while (*ext) out[++k] = (unsigned char)*ext++;
    }
    out[0] = (unsigned char)k;
}

/* The .md was renamed: the journal follows it. False if its file couldn't
   be renamed (then nothing changes, so no orphan journal is left). */
Boolean JR_Rename(const unsigned char *newMd)
{
    unsigned char nn[40];
    OSErr err;
    short i;
    if (!gAttached) return true;
    JR_HistoryName(newMd, nn);
    err = Rename(gName, gVRef, nn);
    if (err != noErr && err != fnfErr)   /* fnfErr: no journal written yet */
        return false;
    for (i = 0; i <= nn[0]; i++) gName[i] = nn[i];
    Hide(gName, gVRef);
    return true;
}

void JR_Attach(const unsigned char *md, short vRef)
{
    short n = md[0], i, k = 0;
    if (n > 3 && md[n - 2] == '.' && md[n - 1] == 'm' && md[n] == 'd')
        n -= 3;
    if (n > 26) n = 26;                   /* + ".hist" fits HFS\'s 31 */
    for (i = 1; i <= n; i++) gName[++k] = md[i];
    {
        const char *ext = ".hist";
        while (*ext) gName[++k] = (unsigned char)*ext++;
    }
    gName[0] = (unsigned char)k;
    gVRef = vRef;
    gAttached = true;
    Hide(gName, gVRef);                   /* journals from older builds too */
    gPrefs = 0;                           /* until the journal says otherwise */
    gPrefsDirty = false;
    gCacheN = -1;                         /* History's index is per document */
    gRelinked = false;
}

void JR_Detach(void) { gAttached = false; JR_Reset(); gPrefs = 0; gPrefsDirty = false; }

/* The writer renamed this document by hand: its name stops following the
   first line. Appends an 'F' record to its journal (if it has one), so it
   works for documents that aren't open. */
void JR_MarkRenamed(const unsigned char *md, short vRef)
{
    unsigned char hist[40], rec[8];
    long n = 0, count;
    short ref;
    JR_HistoryName(md, hist);
    if (gAttached && vRef == gVRef && hist[0] == gName[0]) {
        short i;
        for (i = 1; i <= hist[0] && hist[i] == gName[i]; i++)
            ;
        if (i > hist[0]) {               /* the open document */
            gPrefs &= ~kPrefNameFollows;
            gPrefsDirty = true;
            return;
        }
    }
    if (FSOpen(hist, vRef, &ref) != noErr)
        return;
    Record(rec, &n, 'F', NULL, 0, NULL, 0, false);
    count = n;
    if (SetFPos(ref, fsFromLEOF, 0) == noErr)
        FSWrite(ref, &count, rec);
    FSClose(ref);
}

/* Links in this (closed) document were rewritten after a rename: noted
   in its journal, so opening it says so instead of "Edited outside". */
void JR_MarkRelinked(const unsigned char *md, short vRef)
{
    unsigned char hist[40], rec[8];
    long n = 0, count;
    short ref;
    JR_HistoryName(md, hist);
    if (FSOpen(hist, vRef, &ref) != noErr)
        return;                          /* no journal: nothing to say */
    Record(rec, &n, 'L', NULL, 0, NULL, 0, false);
    count = n;
    if (SetFPos(ref, fsFromLEOF, 0) == noErr)
        FSWrite(ref, &count, rec);
    FSClose(ref);
}

Boolean JR_Relinked(void) { return gRelinked; }

void JR_SetPrefs(unsigned char p)
{
    if (p == gPrefs) return;
    gPrefs = p;
    gPrefsDirty = true;                   /* written with the next checkpoint */
}

unsigned char JR_Prefs(void) { return gPrefs; }

void JR_Reset(void)
{
    gOpsLen = 0;
    gNeedSnapshot = true;
}

void JR_Op(long pos, long oldLen, const char *ins, long newLen)
{
    unsigned char *p;
    if (gNeedSnapshot)
        return;                           /* the next snapshot covers it */
    if (!Reserve(12 + newLen)) {
        gNeedSnapshot = true;             /* out of memory: snapshot instead */
        gOpsLen = 0;
        return;
    }
    p = (unsigned char *)gOps + gOpsLen;
    Put32(p, pos); Put32(p + 4, oldLen); Put32(p + 8, newLen);
    if (newLen) BlockMove(ins, p + 12, newLen);
    gOpsLen += 12 + newLen;
}

/* Append one record to buf at *n (buf has room). */
static void Record(unsigned char *buf, long *n, char type,
                   const unsigned char *head, long headLen,
                   const char *body, long bodyLen, Boolean bodyFromText)
{
    unsigned char *p = buf + *n, *payload = p + 5;
    long len = headLen + bodyLen;
    p[0] = (unsigned char)type;
    Put32(p + 1, len);
    if (headLen) BlockMove(head, payload, headLen);
    if (bodyLen) {
        if (bodyFromText) TB_Copy(0, bodyLen, (char *)payload + headLen);
        else BlockMove(body, payload + headLen, bodyLen);
    }
    {
        unsigned short s = Sum(payload, len);
        payload[len] = (unsigned char)(s >> 8);
        payload[len + 1] = (unsigned char)s;
    }
    *n += 5 + len + 2;
}

Boolean JR_Checkpoint(long caret, const char *label)
{
    long size, n = 0, count, labelLen = 0;
    unsigned char head[17], *buf;
    short ref;
    OSErr err;
    Boolean snapshot;

    if (Ed_Viewing()) return false;      /* the buffer holds a past version */

    if (!gAttached) return false;
    if (label) while (label[labelLen] && labelLen < 63) labelLen++;
    snapshot = gNeedSnapshot || gSinceSnapshot >= kSnapshotEvery;

    /* Open the journal first: a new (or empty) one must start with a
       snapshot, and the buffer has to be sized for that. (Sizing it for an
       edit and then writing a whole snapshot into it overran the block: the
       "out of memory" bomb on Import, whose history always starts new.) */
    err = FSOpen(gName, gVRef, &ref);
    if (err == fnfErr) {                  /* first checkpoint: new journal */
        Create(gName, gVRef, kCreator, kJournalType);
        Hide(gName, gVRef);
        err = FSOpen(gName, gVRef, &ref);
        snapshot = true;
    }
    if (err != noErr) return false;
    GetEOF(ref, &count);
    if (count == 0) snapshot = true;

    size = 16 + (snapshot ? 7 + 4 + TB_Len() : 7 + 4 + gOpsLen) + 7 + 17 + labelLen + 8;
    buf = (unsigned char *)NewPtr(size);
    if (!buf) { FSClose(ref); return false; }
    if (count == 0) {
        unsigned char h[6] = { 'M', 'D', 'W', 'J', 0, kVersion };
        Record(buf, &n, 'H', h, 6, 0, 0, false);
    }

    Put32(head, Now());
    if (snapshot)
        Record(buf, &n, 'S', head, 4, 0, TB_Len(), true);
    else if (gOpsLen > 0)
        Record(buf, &n, 'E', head, 4, gOps, gOpsLen, false);
    if (snapshot || gPrefsDirty)          /* every segment carries the settings */
        Record(buf, &n, 'P', &gPrefs, 1, 0, 0, false);
    Put32(head + 4, TB_Len());
    Put32(head + 8, JR_Hash());
    Put32(head + 12, caret);
    head[16] = (unsigned char)labelLen;
    Record(buf, &n, 'C', head, 17, label, labelLen, false);

    count = n;                            /* one append */
    err = SetFPos(ref, fsFromLEOF, 0);
    if (err == noErr) err = FSWrite(ref, &count, buf);
    FSClose(ref);
    FlushVol(NULL, gVRef);
    DisposePtr((Ptr)buf);
    if (err != noErr) return false;

    gOpsLen = 0;
    gNeedSnapshot = false;
    gPrefsDirty = false;
    gSinceSnapshot = snapshot ? 0 : gSinceSnapshot + 1;
    return true;
}

/* ---- recovery ------------------------------------------------------------ */

short JR_Recover(void)
{
    short ref, result = kRecoverNone;
    long size, n, i, len, k;
    unsigned char *buf, *payload;
    unsigned long fileHash, hashes[64];
    short nHashes = 0, h;
    Boolean replayed = false, known = false;
    Ptr fileText;
    long fileLen = TB_Len();

    if (!gAttached) return kRecoverNone;
    if (FSOpen(gName, gVRef, &ref) != noErr) return kRecoverNone;
    GetEOF(ref, &size);
    if (size < 13 || size > kMaxJournal) { FSClose(ref); return kRecoverNone; }
    buf = (unsigned char *)NewPtr(size);
    fileText = NewPtr(fileLen + 1);       /* keep the file's text to restore */
    if (!buf || !fileText) {
        if (buf) DisposePtr((Ptr)buf);
        if (fileText) DisposePtr(fileText);
        FSClose(ref);
        return kRecoverNone;
    }
    n = size;
    FSRead(ref, &n, buf);
    FSClose(ref);
    fileHash = JR_Hash();
    TB_Copy(0, fileLen, fileText);

    /* Pass 1: walk the records' headers to find the last snapshot; the
       small records (prefs, renames, checkpoint hashes) are read here, as
       they matter wherever they are. Pass 2 replays from that snapshot
       only, so opening a long-lived document doesn't redo its whole past. */
    {
        long lastS = -1, end = 0;
        for (i = 0; i + 7 <= n; i += 5 + len + 2) {
            len = (long)Get32(buf + i + 1);
            if (len < 0 || i + 5 + len + 2 > n) break;      /* torn tail */
            payload = buf + i + 5;
            if (buf[i] == 'S') { lastS = i; end = i + 5 + len + 2; continue; }
            if (buf[i] == 'E') { end = i + 5 + len + 2; continue; }
            if (Sum(payload, len) != (unsigned short)((payload[len] << 8) | payload[len + 1]))
                break;                                       /* damaged */
            end = i + 5 + len + 2;
            switch (buf[i]) {
            case 'P':
                if (len >= 1) gPrefs = payload[0];
                break;
            case 'F':                    /* renamed by hand */
                gPrefs &= ~kPrefNameFollows;
                break;
            case 'L':                    /* links rewritten after a rename */
                gRelinked = true;
                break;
            case 'C':
                gRelinked = false;       /* (only one since the last counts) */
                if (len >= 12 && nHashes < 64)
                    hashes[nHashes++] = Get32(payload + 8);
                else if (len >= 12) {
                    BlockMove(&hashes[1], &hashes[0], 63 * sizeof(unsigned long));
                    hashes[63] = Get32(payload + 8);
                }
                break;
            }
        }
        for (i = lastS; i >= 0 && i + 7 <= end; i += 5 + len + 2) {
            len = (long)Get32(buf + i + 1);
            payload = buf + i + 5;
            if (buf[i] != 'S' && buf[i] != 'E') continue;
            if (Sum(payload, len) != (unsigned short)((payload[len] << 8) | payload[len + 1]))
                break;                                       /* damaged */
            if (buf[i] == 'S') {
                if (len >= 4 && TB_Replace(0, TB_Len(), (char *)payload + 4, len - 4))
                    replayed = true;
                continue;
            }
            for (k = 4; replayed && k + 12 <= len; ) {
                long pos = (long)Get32(payload + k), del = (long)Get32(payload + k + 4);
                long ins = (long)Get32(payload + k + 8);
                if (pos < 0 || del < 0 || ins < 0 || pos + del > TB_Len()
                    || k + 12 + ins > len
                    || !TB_Replace(pos, del, (char *)payload + k + 12, ins)) {
                    replayed = false;            /* inconsistent: give up */
                    break;
                }
                k += 12 + ins;
            }
            if (!replayed) break;
        }
    }

    if (replayed && JR_Hash() != fileHash) {
        for (h = 0; h < nHashes; h++)
            if (hashes[h] == fileHash) known = true;
        if (known)
            result = kRecoverJournalNewer;   /* crash before the .md write */
        else
            result = kRecoverEditedElsewhere;
    }
    if (result != kRecoverJournalNewer)      /* keep the file's own text */
        TB_Replace(0, TB_Len(), fileText, fileLen);
    if (result == kRecoverEditedElsewhere)
        gNeedSnapshot = true;                /* new text starts a new segment */
    else
        gNeedSnapshot = !replayed;
    gOpsLen = 0;
    gSinceSnapshot = 0;
    DisposePtr((Ptr)buf);
    DisposePtr(fileText);
    return result;
}

/* ---- history (the drawer's History blade) -------------------------------- */

/* Read the whole journal into a new block (NULL: none, or too big). */
static unsigned char *ReadAll(long *n)
{
    short ref;
    long size;
    unsigned char *buf;
    *n = 0;
    if (!gAttached || FSOpen(gName, gVRef, &ref) != noErr) return NULL;
    GetEOF(ref, &size);
    if (size < 13 || size > kMaxJournal) { FSClose(ref); return NULL; }
    buf = (unsigned char *)NewPtr(size);
    if (buf) {
        *n = size;
        FSRead(ref, n, buf);
    }
    FSClose(ref);
    return buf;
}

static Boolean RecordOK(const unsigned char *buf, long i, long n, long *len)
{
    const unsigned char *payload = buf + i + 5;
    if (i + 7 > n) return false;
    *len = (long)Get32(buf + i + 1);
    if (*len < 0 || i + 5 + *len + 2 > n) return false;      /* torn tail */
    return Sum(payload, *len) == (unsigned short)((payload[*len] << 8) | payload[*len + 1]);
}

/* History's index, kept while this document's journal only grows: the
   History blade and the window it opens both ask, and after a checkpoint
   only the new records are read. Reading and checking a long journal was
   the slow part (Robert, 204: up to six seconds before a version showed).
   gCache holds the versions kept so far; the latest checkpoint waits in
   gPend until a later one shows whether it ends a sitting. */
#define kCacheMax 64
static JRVersion gCache[kCacheMax];
static long      gCacheEOF, gLastSnap;
static Str63     gCacheName;
static short     gCacheVRef;
static JRVersion gPend;
static Boolean   gHavePend;

static Boolean SameDoc(void)
{
    short i;
    if (gCacheN < 0 || gCacheVRef != gVRef || gCacheName[0] != gName[0]) return false;
    for (i = 1; i <= gName[0]; i++)
        if (gCacheName[i] != gName[i]) return false;
    return true;
}

/* A record's length fits in the file (the checksum isn't read). */
static Boolean RecordFits(const unsigned char *buf, long i, long n, long *len)
{
    if (i + 7 > n) return false;
    *len = (long)Get32(buf + i + 1);
    return *len >= 0 && i + 5 + *len + 2 <= n;
}

static long JournalEOF(void)
{
    short ref;
    long size = -1;
    if (!gAttached || FSOpen(gName, gVRef, &ref) != noErr) return -1;
    GetEOF(ref, &size);
    FSClose(ref);
    return size;
}

/* Read [from, to) of the journal into a new block (NULL: can't). */
static unsigned char *ReadPart(long from, long to)
{
    short ref;
    long n = to - from;
    unsigned char *buf;
    if (n <= 0 || !gAttached || FSOpen(gName, gVRef, &ref) != noErr) return NULL;
    buf = (unsigned char *)NewPtr(n);
    if (buf && (SetFPos(ref, fsFromStart, from) != noErr
                || FSRead(ref, &n, buf) != noErr || n != to - from)) {
        DisposePtr((Ptr)buf);
        buf = NULL;
    }
    FSClose(ref);
    return buf;
}

static void Keep(const JRVersion *v)
{
    short k;
    if (gCacheN == kCacheMax) {          /* full: drop the oldest */
        for (k = 1; k < kCacheMax; k++) gCache[k - 1] = gCache[k];
        gCacheN--;
    }
    gCache[gCacheN++] = *v;
}

/* Index records [0, n) of buf, which starts at journal offset base. Only
   checkpoints and the last record have their checksums read; a version's
   own records are checked when it's built. Returns where indexing
   stopped (the end, or a damaged or torn record). */
static long Scan(const unsigned char *buf, long n, long base)
{
    long i, len;
    short k;
    for (i = 0; RecordFits(buf, i, n, &len); i += 5 + len + 2) {
        const unsigned char *p = buf + i + 5;
        if (i + 5 + len + 2 == n && !RecordOK(buf, i, n, &len)) break;   /* torn */
        if (buf[i] == 'S') { gLastSnap = base + i; continue; }
        if (buf[i] != 'C' || len < 17) continue;
        if (!RecordOK(buf, i, n, &len)) break;
        if (gHavePend && (gPend.label[0] > 0 || Get32(p) >= gPend.time + 600))
            Keep(&gPend);
        gPend.time = Get32(p);
        gPend.length = (long)Get32(p + 4);
        gPend.end = base + i + 5 + len + 2;
        gPend.snap = gLastSnap;
        k = p[16];
        if (k > 31 || 17 + k > len) k = 0;
        gPend.label[0] = (unsigned char)k;
        BlockMove(p + 17, gPend.label + 1, k);
        gHavePend = true;
    }
    return base + i;
}

/* The versions worth showing, oldest first: every named checkpoint, the
   last one before a pause of ten minutes or more (the end of a sitting),
   and the newest. At most max, the newest kept. */
short JR_Versions(JRVersion *out, short max)
{
    long eof = JournalEOF(), n;
    unsigned char *buf;
    short count = 0, k, all;
    if (eof < 0) return 0;
    if (!(SameDoc() && eof >= gCacheEOF)) {   /* start over */
        gCacheN = 0;
        gCacheEOF = 0;
        gLastSnap = -1;
        gHavePend = false;
        gCacheVRef = gVRef;
        for (k = 0; k <= gName[0]; k++) gCacheName[k] = gName[k];
    }
    if (eof > gCacheEOF) {               /* what's new since */
        if (gCacheEOF == 0) {
            buf = ReadAll(&n);
            if (buf) { gCacheEOF = Scan(buf, n, 0); DisposePtr((Ptr)buf); }
        } else if ((buf = ReadPart(gCacheEOF, eof)) != NULL) {
            gCacheEOF = Scan(buf, eof - gCacheEOF, gCacheEOF);
            DisposePtr((Ptr)buf);
        }
    }
    all = gCacheN + (gHavePend ? 1 : 0);
    k = all > max ? all - max : 0;       /* the newest max */
    for (; k < gCacheN; k++) out[count++] = gCache[k];
    if (gHavePend && max > 0) out[count++] = gPend;   /* the newest always shows */
    return count;
}

/* The text being rebuilt, as a gap buffer: the gap follows the edits, so
   typing (each keystroke an op, one after another) moves almost nothing,
   where shifting the rest of the text for every op made a long sitting
   slow to replay. Text: [0, gap) and [gap + gapLen, cap). */
typedef struct { Ptr t; long cap, gap, gapLen; } Gap;

static long GapLen(const Gap *g) { return g->cap - g->gapLen; }

static Boolean GapApply(Gap *g, long pos, long del, const unsigned char *ins, long nIns)
{
    long len = GapLen(g);
    if (pos < 0 || del < 0 || nIns < 0 || pos + del > len) return false;
    if (pos < g->gap)                    /* move the gap to pos */
        BlockMove(g->t + pos, g->t + pos + g->gapLen, g->gap - pos);
    else if (pos > g->gap)
        BlockMove(g->t + g->gap + g->gapLen, g->t + g->gap, pos - g->gap);
    g->gap = pos;
    g->gapLen += del;                    /* the deleted text joins the gap */
    if (nIns > g->gapLen) {              /* grow: the tail moves to the end */
        long tail = g->cap - g->gap - g->gapLen;
        long c = g->cap + nIns + g->cap / 4 + 1024;
        Ptr p = NewPtr(c);
        if (!p) return false;
        BlockMove(g->t, p, g->gap);
        BlockMove(g->t + g->gap + g->gapLen, p + c - tail, tail);
        DisposePtr(g->t);
        g->t = p;
        g->gapLen = c - g->gap - tail;
        g->cap = c;
    }
    if (nIns) BlockMove(ins, g->t + g->gap, nIns);
    g->gap += nIns;
    g->gapLen -= nIns;
    return true;
}

/* The document's text as it stood at a version (its end, from
   JR_Versions): the last snapshot before it, then the edits up to it.
   Only that stretch of the journal is read when the index knows where
   the snapshot is. A new block in *text (the caller disposes it); false
   if it can't be rebuilt (damaged, or not enough memory). */
Boolean JR_BuildVersion(long end, Ptr *text, long *textLen)
{
    long n, i, len, k, base = 0, snap = -1, eof = JournalEOF();
    unsigned char *buf = NULL;
    Gap g;
    Boolean ok = true, have = false;
    *text = NULL;
    *textLen = 0;
    g.t = NULL; g.cap = g.gap = g.gapLen = 0;
    if (eof >= 0 && SameDoc() && eof >= gCacheEOF) {
        for (k = 0; k < gCacheN; k++)
            if (gCache[k].end == end) { snap = gCache[k].snap; break; }
        if (snap < 0 && gHavePend && gPend.end == end) snap = gPend.snap;
    }
    if (snap >= 0 && end > snap && end <= eof    /* just the stretch needed */
        && (buf = ReadPart(snap, end)) != NULL) {
        n = end - snap;
        end = n;
    }
    if (!buf) {                          /* no index: the whole journal */
        long lastS = -1;
        buf = ReadAll(&n);
        if (!buf) return false;
        if (end > n) end = n;
        for (i = 0; i < end && RecordFits(buf, i, n, &len); i += 5 + len + 2)
            if (buf[i] == 'S') lastS = i;
        if (lastS < 0) { DisposePtr((Ptr)buf); return false; }
        base = lastS;                    /* (replay starts there) */
    } else
        base = 0;
    for (i = base; ok && i < end && RecordOK(buf, i, n, &len); i += 5 + len + 2) {
        const unsigned char *p = buf + i + 5;
        if (buf[i] == 'S' && len >= 4) {
            if (g.t) DisposePtr(g.t);
            g.cap = len - 4 + 1024;
            g.t = NewPtr(g.cap);
            if (!g.t) { ok = false; break; }
            BlockMove(p + 4, g.t, len - 4);
            g.gap = len - 4;
            g.gapLen = 1024;
            have = true;
        } else if (buf[i] == 'E' && have) {
            for (k = 4; k + 12 <= len; ) {
                long pos = (long)Get32(p + k), del = (long)Get32(p + k + 4);
                long ins = (long)Get32(p + k + 8);
                if (k + 12 + ins > len || !GapApply(&g, pos, del, p + k + 12, ins)) {
                    ok = false;
                    break;
                }
                k += 12 + ins;
            }
        }
    }
    DisposePtr((Ptr)buf);
    if (!ok || !have) { if (g.t) DisposePtr(g.t); return false; }
    /* close the gap: the text is one run */
    BlockMove(g.t + g.gap + g.gapLen, g.t + g.gap, g.cap - g.gap - g.gapLen);
    *text = g.t;
    *textLen = GapLen(&g);
    return true;
}
