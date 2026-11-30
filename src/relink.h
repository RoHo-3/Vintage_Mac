/*
 * Links that survive a rename (relink.c). When a document or folder in a
 * writing is renamed, the links to it in that writing's documents are
 * rewritten to the new name, as Obsidian and iA Writer do, so the files
 * stay ordinary Markdown that works anywhere. The open document is
 * changed in place (one Undo); the others on disk, byte for byte except
 * the names.
 */
#ifndef RELINK_H
#define RELINK_H

#ifndef RELINK_HOST_TEST
#include <Types.h>
#else
#include <Memory.h>
#endif

/* The core, on one document's text (host-tested). base: the folder the
   document is in; the renamed item was oldName in folder parent and is
   newName now (Pascal strings, MacRoman). utf8: the text is a file's
   bytes (UTF-8) rather than the app's own form (MacRoman). down/up walk
   folders by name. Writes the new text to out; returns its length (-1:
   cap too small) and the number of links changed in *changed. */
typedef struct {
    long base, parent;
    const unsigned char *oldName, *newName;
    Boolean isFolder, utf8;
    Boolean (*down)(void *ctx, long dir, const unsigned char *name, long *child);
    Boolean (*up)(void *ctx, long dir, long *parent);
    void *ctx;
} RLJob;
long RL_Rewrite(const char *t, long n, char *out, long cap, const RLJob *j, short *changed);

/* A name as a link writes it: spaces and ( ) # % [ ] < > as %20 and so
   on; the rest as UTF-8 (utf8) or MacRoman. Up to 3 bytes a character. */
short RL_LinkForm(const unsigned char *name, Boolean utf8, char *out);

#ifndef RELINK_HOST_TEST
/* After a rename in folder dir of volume vol: rewrite the links in the
   writing it's in (nothing outside a writing). */
void Relink_Renamed(short vol, long dir, const unsigned char *oldName,
                    const unsigned char *newName, Boolean isFolder);

/* The open document's name follows its first line, so it can change at
   every pause while a title is typed: those renames are noted, and the
   links are rewritten once, when the writer leaves the document. */
void Relink_Note(short vol, long dir, const unsigned char *oldName);
void Relink_Flush(void);
#endif

#endif
