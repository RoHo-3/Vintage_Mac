/*
 * Export (export.c): a copy of this document as plain text, Markdown,
 * RTF or Fountain, or the whole writing as one Markdown file. The
 * writing itself never changes; the copy goes where the Save dialog says
 * (beside the Library at first, so exports never show up as writings).
 */
#ifndef EXPORT_H
#define EXPORT_H

#ifdef EXPORT_HOST_TEST
#include <Memory.h>
#else
#include <Types.h>
#endif

enum { kExPlain = 't', kExMarkdown = 'm', kExRTF = 'r', kExFountain = 'f', kExWriting = 'w' };

/* The text buffer (the open document) converted: plain text (marks gone,
   MacRoman, Return line ends, for this Mac's apps), RTF (styles kept,
   Mac character set, read by Word and by today's Macs), or Fountain (the
   "# Title" line as a title page, UTF-8). Returns the length, -1 if cap
   is too small. */
long EX_Convert(char fmt, char *out, long cap);

#ifndef EXPORT_HOST_TEST
Boolean Export_Run(char fmt);           /* the Save dialog, then the file */
Boolean Export_IsScript(void);          /* this writing is a Script: Fountain */
#endif

#endif
