/* Links that survive a rename: see relink.h. */
#include "relink.h"
#include "encoding.h"

#ifndef RELINK_HOST_TEST
#include "files.h"
#include "document.h"
#include "editor.h"
#include "textbuf.h"
#include "journal.h"
#include <Files.h>
#include <Memory.h>
#endif

static short Hex(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static Boolean SameName(const unsigned char *a, const unsigned char *b)
{
    short i;
    if (a[0] != b[0]) return false;
    for (i = 1; i <= a[0]; i++) {
        unsigned char x = a[i], y = b[i];
        if (x >= 'a' && x <= 'z') x -= 32;
        if (y >= 'a' && y <= 'z') y -= 32;
        if (x != y) return false;
    }
    return true;
}

/* One path part, %-decoded, as a MacRoman name (0 length: not a name). */
static void PartName(const char *s, long n, Boolean utf8, unsigned char *name)
{
    char raw[96];
    short k = 0;
    long i;
    Boolean high = false;
    name[0] = 0;
    for (i = 0; i < n && k < 95; i++) {
        char c = s[i];
        if (c == '%' && i + 2 < n + 0 && Hex(s[i + 1]) >= 0 && Hex(s[i + 2]) >= 0) {
            c = (char)(Hex(s[i + 1]) * 16 + Hex(s[i + 2]));
            i += 2;
            if ((unsigned char)c >= 0x80) high = true;   /* %C3%A9: UTF-8 */
        } else if ((unsigned char)c >= 0x80 && utf8)
            high = true;
        raw[k++] = c;
    }
    if (high) {                          /* UTF-8 bytes to MacRoman */
        char mr[96];
        FileFormat f;
        long m = Enc_Decode((const unsigned char *)raw, k, mr, sizeof mr, &f);
        if (m < 0 || m > 31) return;
        for (i = 0; i < m; i++) name[i + 1] = (unsigned char)mr[i];
        name[0] = (unsigned char)m;
        return;
    }
    if (k > 31) return;
    for (i = 0; i < k; i++) name[i + 1] = (unsigned char)raw[i];
    name[0] = (unsigned char)k;
}

/* The new name as a link writes it: spaces and the characters that end
   or break a link escaped (%20), the rest as the text stores it. */
static short LinkForm(const unsigned char *name, Boolean utf8, char *out)
{
    static const char kHexD[] = "0123456789ABCDEF";
    short i, o = 0;
    for (i = 1; i <= name[0]; i++) {
        unsigned char c = name[i];
        if (c == ' ' || c == '(' || c == ')' || c == '%' || c == '#'
            || c == '<' || c == '>' || c == '[' || c == ']') {
            out[o++] = '%'; out[o++] = kHexD[c >> 4]; out[o++] = kHexD[c & 15];
        } else if (c >= 0x80 && utf8) {
            char ch = (char)c;
            long m = Enc_EncodeText(&ch, 1, out + o, 4);
            if (m > 0) o += (short)m;
        } else
            out[o++] = (char)c;
    }
    return o;
}

/* Where in url [u, u+n) the renamed item's part is: its start and length,
   or false. The url is a path from base. */
static Boolean Find(const char *u, long n, const RLJob *j, long *at, long *len)
{
    long i = 0, s, dir = j->base, e = n;
    unsigned char name[32];
    for (i = 0; i < n; i++)              /* not a web or mail link */
        if (u[i] == '/' || u[i] == '#') break;
        else if (u[i] == ':') return false;
    for (i = 0; i < n; i++)              /* "#part" isn't part of the path */
        if (u[i] == '#') { e = i; break; }
    i = 0;
    while (i < e) {
        Boolean last;
        for (s = i; i < e && u[i] != '/'; i++) ;
        last = i >= e;
        if (i - s == 1 && u[s] == '.') { i++; continue; }
        if (i - s == 2 && u[s] == '.' && u[s + 1] == '.') {
            if (!j->up(j->ctx, dir, &dir)) return false;
            i++;
            continue;
        }
        PartName(u + s, i - s, j->utf8, name);
        if (!name[0]) return false;
        if (dir == j->parent && SameName(name, j->oldName) && (!last || !j->isFolder)) {
            *at = s;
            *len = i - s;
            return true;
        }
        if (last) return false;
        if (!j->down(j->ctx, dir, name, &dir)) return false;
        i++;
    }
    return false;
}

long RL_Rewrite(const char *t, long n, char *out, long cap, const RLJob *j, short *changed)
{
    long i = 0, o = 0, k, at, len;
    char form[160];
    short fn = -1;
    *changed = 0;
    while (i < n) {
        if (t[i] == ']' && i + 1 < n && t[i + 1] == '(') {
            long u = i + 2;              /* the url: to ')', no space or line end */
            for (k = u; k < n && t[k] != ')' && t[k] != ' ' && t[k] != '\r' && t[k] != '\n'; k++) ;
            if (k < n && t[k] == ')' && k > u && Find(t + u, k - u, j, &at, &len)) {
                if (fn < 0) fn = LinkForm(j->newName, j->utf8, form);
                if (o + (u + at - i) + fn > cap) return -1;
                while (i < u + at) out[o++] = t[i++];
                for (k = 0; k < fn; k++) out[o++] = form[k];
                i += len;
                (*changed)++;
                continue;
            }
        }
        if (o >= cap) return -1;
        out[o++] = t[i++];
    }
    return o;
}

#ifndef RELINK_HOST_TEST

/* ---- on the disk ---------------------------------------------------------- */

static short gVol;

static Boolean Down(void *c, long dir, const unsigned char *name, long *child)
{
    return Files_FolderNamed(gVol, dir, name, child);
}

static Boolean Up(void *c, long dir, long *parent)
{
    CInfoPBRec ci;
    Str63 nm;
    ci.dirInfo.ioCompletion = NULL;
    ci.dirInfo.ioNamePtr = nm;
    ci.dirInfo.ioVRefNum = gVol;
    ci.dirInfo.ioFDirIndex = -1;
    ci.dirInfo.ioDrDirID = dir;
    if (PBGetCatInfoSync(&ci) != noErr || dir == 2) return false;
    *parent = ci.dirInfo.ioDrParID;
    return true;
}

static Boolean IsMd(const unsigned char *n)
{
    return n[0] > 3 && n[n[0] - 2] == '.' && (n[n[0] - 1] | 32) == 'm' && (n[n[0]] | 32) == 'd';
}

/* The open document: changed through the editor, so Undo takes it back. */
static void InBuffer(RLJob *j)
{
    long n = TB_Len(), m, cap = n + 2048;
    Ptr t = NewPtr(n + 1), out = NewPtr(cap);
    short changed;
    if (t && out) {
        TB_Copy(0, n, t);
        j->utf8 = false;
        m = RL_Rewrite(t, n, out, cap, j, &changed);
        if (m >= 0 && changed > 0) {     /* one edit over the changed stretch */
            long a = 0, e1 = n, e2 = m;
            while (a < n && a < m && t[a] == out[a]) a++;
            while (e1 > a && e2 > a && t[e1 - 1] == out[e2 - 1]) { e1--; e2--; }
            Ed_ReplaceRange(a, e1, out + a, e2 - a);
        }
    }
    if (t) DisposePtr(t);
    if (out) DisposePtr(out);
}

/* A document on disk: read, rewrite, and write back only if it changed. */
static void OnDisk(RLJob *j, long dir, const unsigned char *name)
{
    short wd, ref;
    long n, m, cap;
    Ptr t = NULL, out = NULL;
    short changed = 0;
    if (!Files_WDFor(gVol, dir, &wd) || FSOpen(name, wd, &ref) != noErr) return;
    if (GetEOF(ref, &n) == noErr && n > 0 && n < 400000L) {
        cap = n + 2048;
        t = NewPtr(n);
        out = NewPtr(cap);
        if (t && out && FSRead(ref, &n, t) == noErr) {
            j->utf8 = true;
            m = RL_Rewrite(t, n, out, cap, j, &changed);
            if (m >= 0 && changed > 0 && SetFPos(ref, fsFromStart, 0) == noErr
                && FSWrite(ref, &m, out) == noErr)
                SetEOF(ref, m);
            else
                changed = 0;
        }
    }
    FSClose(ref);
    if (changed > 0) JR_MarkRelinked(name, wd);   /* its History says why */
    if (t) DisposePtr(t);
    if (out) DisposePtr(out);
}

/* Every document under dir (folders to six deep). Each level's listing
   is its own small block, not on the stack (a Mac Plus has little). */
static void Walk(RLJob *j, long dir, short depth, short openVol, long openDir)
{
    DirItem *items;
    short n, i;
    const unsigned char *open = Doc_HasFile() ? Doc_Name() : NULL;
    if (depth > 6) return;
    items = (DirItem *)NewPtr(sizeof(DirItem) * kMaxItems);
    if (!items) return;
    n = Files_List(gVol, dir, items, kMaxItems);
    for (i = 0; i < n; i++) {
        if (items[i].isFolder) { Walk(j, items[i].dirID, depth + 1, openVol, openDir); continue; }
        if (!IsMd(items[i].name)) continue;
        j->base = dir;
        if (open && openVol == gVol && openDir == dir && SameName(open, items[i].name))
            InBuffer(j);
        else
            OnDisk(j, dir, items[i].name);
    }
    DisposePtr((Ptr)items);
}

void Relink_Renamed(short vol, long dir, const unsigned char *oldName,
                    const unsigned char *newName, Boolean isFolder)
{
    long project;
    short ov = 0;
    long od = 0;
    RLJob j;
    if (!Files_ProjectOf(vol, dir, &project)) return;   /* not in a writing */
    gVol = vol;
    j.parent = dir;
    j.oldName = oldName;
    j.newName = newName;
    j.isFolder = isFolder;
    j.down = Down;
    j.up = Up;
    j.ctx = NULL;
    if (!Doc_Location(&ov, &od)) ov = 0;
    Walk(&j, project, 0, ov, od);
}

/* ---- the open document's own renames, done when it's left ---------------- */

#define kNoteMax 6
static Str31 gOld[kNoteMax];
static short gNoteN, gNoteVol;
static long  gNoteDir;

void Relink_Note(short vol, long dir, const unsigned char *oldName)
{
    short i;
    if (gNoteN > 0 && (vol != gNoteVol || dir != gNoteDir)) Relink_Flush();
    gNoteVol = vol;
    gNoteDir = dir;
    for (i = 0; i < gNoteN; i++)
        if (SameName(gOld[i], oldName)) return;
    if (gNoteN == kNoteMax) {            /* the oldest of a long run goes */
        for (i = 1; i < kNoteMax; i++) BlockMoveData(gOld[i], gOld[i - 1], 32);
        gNoteN--;
    }
    BlockMoveData(oldName, gOld[gNoteN], (oldName[0] > 31 ? 31 : oldName[0]) + 1);
    gNoteN++;
}

void Relink_Flush(void)
{
    short vol, i;
    long dir;
    const unsigned char *now = Doc_Name();
    if (gNoteN == 0) return;
    if (Doc_HasFile() && now && Doc_Location(&vol, &dir) && vol == gNoteVol && dir == gNoteDir)
        for (i = 0; i < gNoteN; i++)
            if (!SameName(gOld[i], now))
                Relink_Renamed(vol, dir, gOld[i], now, false);
    gNoteN = 0;
}
#endif
