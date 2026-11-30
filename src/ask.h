/*
 * "How do I…": everyday questions matched to Help lines and commands
 * (ask.c). A question is cut to the words that matter ("how do I make
 * something bold" is "bold"), each word widened by a few everyday
 * synonyms, and a text scored by how many of them it has: words in a
 * command's name or search words count more than words in its help.
 */
#ifndef ASK_H
#define ASK_H

#ifdef ASK_HOST_TEST
typedef unsigned char Boolean; enum { false, true };
#else
#include <Types.h>
#endif

#define kAskMax 8                        /* words kept from one question */
typedef struct {
    char  w[kAskMax][16];                /* lowercase, plural cut */
    short n;
} AskQuery;

/* The question's words that matter; false if none are left. */
Boolean Ask_Parse(const char *q, short n, AskQuery *out);

/* How well a command (or a Help line) answers it: a word in its name
   counts most, then its search words, then its help text; 0 if no word
   is found. Every word found scores a little more. Any text may be NULL. */
short Ask_Score(const AskQuery *q, const char *name, const char *keys, const char *help);

/* A question rather than a word to look for: two words or more. */
Boolean Ask_IsQuestion(const char *q, short n);

#endif
