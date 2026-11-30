/* "How do I…": see ask.h. Plain C, no Toolbox (host-tested). */
#include "ask.h"

static char Low(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

static Boolean Eq(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == 0 && *b == 0;
}

/* Words that carry no meaning in a question. */
static const char *const kStop[] = {
    "how", "do", "does", "did", "i", "me", "my", "mine", "we", "our", "you",
    "your", "can", "could", "would", "should", "will", "is", "are", "was",
    "be", "a", "an", "the", "to", "of", "in", "on", "at", "for", "with",
    "from", "into", "onto", "by", "it", "its", "this", "that", "these",
    "those", "some", "something", "thing", "things", "what", "where",
    "when", "why", "which", "who", "make", "makes", "making", "get", "got",
    "want", "need", "way", "please", "there", "here", "just", "and", "or",
    "use", "using", "able", "possible", "help", "so", "if", "else", "any",
    "all", "up", "out", "also", "too", "very", "really", "have", "has",
    "had", "been", "much", "see", "write", "writing", "wrote", "text", 0 };

/* Everyday words and the app's own words for them. */
static const char *const kSyn[][4] = {
    { "backup", "back", "history", "version" },
    { "title", "heading", "name", 0 },
    { "header", "heading", 0, 0 },
    { "headline", "heading", 0, 0 },
    { "delete", "remove", "cut", "erase" },
    { "erase", "delete", "remove", 0 },
    { "picture", "image", 0, 0 },
    { "photo", "image", 0, 0 },
    { "chapter", "chapters", "section", "book" },
    { "count", "words", "word", 0 },
    { "size", "bigger", "smaller", "font" },
    { "big", "bigger", "larger", 0 },
    { "small", "smaller", 0, 0 },
    { "typeface", "font", 0, 0 },
    { "url", "link", "web", 0 },
    { "hyperlink", "link", 0, 0 },
    { "search", "find", 0, 0 },
    { "look", "find", 0, 0 },
    { "change", "replace", "rename", 0 },
    { "rename", "name", 0, 0 },
    { "grid", "table", 0, 0 },
    { "column", "table", 0, 0 },
    { "bullet", "list", "bulleted", 0 },
    { "todo", "task", "checkbox", 0 },
    { "checklist", "task", 0, 0 },
    { "open", "library", "file", 0 },
    { "file", "document", "library", 0 },
    { "files", "library", "document", 0 },
    { "goal", "focus", "target", 0 },
    { "sprint", "focus", 0, 0 },
    { "pomodoro", "focus", "minutes", 0 },
    { "sound", "bell", "quiet", 0 },
    { "mute", "quiet", "bell", 0 },
    { "animation", "celebration", 0, 0 },
    { "symbols", "markers", "markdown", 0 },
    { "syntax", "markers", "markdown", 0 },
    { "undo", "undo", "history", 0 },
    { "restore", "history", "version", 0 },
    { "old", "history", "version", 0 },
    { "earlier", "history", "version", 0 },
    { "note", "footnote", "notes", 0 },
    { "citation", "footnote", 0, 0 },
    { "placeholder", "tk", 0, 0 },
    { "later", "tk", 0, 0 },
    { "screenplay", "script", "fountain", 0 },
    { "novel", "book", 0, 0 },
    { "diary", "journal", 0, 0 },
    { "start", "new", 0, 0 },
    { "create", "new", 0, 0 },
    { "add", "insert", "new", 0 },
    { "move", "library", "folder", 0 },
    { "folder", "library", "folders", 0 },
    { "stop", "quit", "clear", 0 },
    { "exit", "quit", 0, 0 },
    { "close", "quit", "esc", 0 },
    { "shortcut", "keys", "command", 0 },
    { "shortcuts", "keys", "command", 0 },
    { "feedback", "issues", "about", 0 },
    { "bug", "issues", "about", 0 },
    { "stats", "statistics", "stats", 0 },
    { "many", "totals", "progress", 0 },
    { "total", "totals", "progress", 0 },
    { "written", "totals", "milestones", 0 },
    { "quotes", "smart", "quote", 0 },
    { "curly", "smart", "quotes", 0 },
    { "dash", "smart", "dashes", 0 },
    { 0, 0, 0, 0 } };

/* Cut a plural or -ing so "footnotes", "headings" find "footnote". */
static void Stem(char *w)
{
    short n = 0;
    while (w[n]) n++;
    if (n > 5 && w[n - 3] == 'i' && w[n - 2] == 'n' && w[n - 1] == 'g') w[n - 3] = 0;
    else if (n > 4 && w[n - 1] == 's' && w[n - 2] != 's') w[n - 1] = 0;
}

Boolean Ask_IsQuestion(const char *q, short n)
{
    short i, words = 0;
    Boolean in = false;
    for (i = 0; i < n; i++) {
        Boolean letter = q[i] != ' ' && q[i] != '?' && q[i] != ',' && q[i] != '.';
        if (letter && !in) words++;
        in = letter;
    }
    return words >= 2;
}

Boolean Ask_Parse(const char *q, short n, AskQuery *out)
{
    short i = 0, k, s;
    char w[16];
    out->n = 0;
    while (i < n && out->n < kAskMax) {
        while (i < n && !((Low(q[i]) >= 'a' && Low(q[i]) <= 'z') || (q[i] >= '0' && q[i] <= '9')
                          || (unsigned char)q[i] >= 0x80)) i++;
        k = 0;
        while (i < n && ((Low(q[i]) >= 'a' && Low(q[i]) <= 'z') || (q[i] >= '0' && q[i] <= '9')
                         || (unsigned char)q[i] >= 0x80 || q[i] == '-' || q[i] == '\'')) {
            if (k < 15) w[k++] = Low(q[i]);
            i++;
        }
        w[k] = 0;
        if (k == 0) continue;
        for (s = 0; kStop[s] && !Eq(kStop[s], w); s++) ;
        if (kStop[s]) continue;
        if (Eq(w, "back") && i + 3 <= n && Low(q[i + 1]) == 'u' && Low(q[i + 2]) == 'p')
            { i += 3; for (k = 0; "backup"[k]; k++) w[k] = "backup"[k]; w[6] = 0; }
        for (k = 0; k < 16; k++) out->w[out->n][k] = w[k];
        out->n++;
    }
    return out->n > 0;
}

/* What may follow a word's stem in the text: nothing, or an ending
   ("footnote" finds "footnotes", "head" doesn't find "header"). */
static Boolean Ending(const char *e)
{
    static const char *const kEnd[] = { "s", "es", "ing", "ed", "d", "e", 0 };
    short k, j, m;
    for (m = 0; (Low(e[m]) >= 'a' && Low(e[m]) <= 'z'); m++) ;
    if (m == 0) return true;
    for (k = 0; kEnd[k]; k++) {
        for (j = 0; kEnd[k][j] && j < m && Low(e[j]) == kEnd[k][j]; j++) ;
        if (!kEnd[k][j] && j == m) return true;
    }
    return false;
}

/* Is w a word in s (case ignored)? Its stem counts, with an ending. */
static Boolean Has(const char *s, const char *w)
{
    char st[16];
    short i, j, n = 0;
    if (!s) return false;
    while (w[n] && n < 15) { st[n] = w[n]; n++; }
    st[n] = 0;
    Stem(st);
    for (n = 0; st[n]; n++) ;
    if (n == 0) return false;
    for (i = 0; s[i]; i++) {
        if (i > 0) {
            char p = Low(s[i - 1]);
            if ((p >= 'a' && p <= 'z') || (p >= '0' && p <= '9')) continue;   /* mid-word */
        }
        for (j = 0; j < n && s[i + j] && Low(s[i + j]) == st[j]; j++) ;
        if (j == n && Ending(s + i + n)) return true;
    }
    return false;
}

/* A word in the name counts 4, in the search words 3, by a synonym 2
   (name or search words) or 1 (help); in the help itself 1. */
static short WordScore(const char *w, const char *name, const char *keys, const char *help)
{
    short s, k, best = 0;
    if (Has(name, w)) return 4;
    if (Has(keys, w)) return 3;
    if (Has(help, w)) best = 1;
    for (s = 0; kSyn[s][0]; s++)
        if (Eq(kSyn[s][0], w))
            for (k = 1; k < 4 && kSyn[s][k]; k++) {
                if (Has(name, kSyn[s][k]) || Has(keys, kSyn[s][k])) return 2;
                if (Has(help, kSyn[s][k]) && best < 1) best = 1;
            }
    return best;
}

short Ask_Score(const AskQuery *q, const char *name, const char *keys, const char *help)
{
    short i, total = 0, found = 0, s;
    for (i = 0; i < q->n; i++) {
        s = WordScore(q->w[i], name, keys, help);
        if (s) { total += s; found++; }
    }
    if (found == 0) return 0;
    if (found == q->n) total += 2;       /* every word: a better answer */
    return total;
}
