#include "commands.h"
#include "editor.h"
#include "export.h"
#include "document.h"
#include "library.h"
#include "drawer.h"
#include "files.h"
#include "app.h"
#include "chrome.h"
#include "links.h"
#include "findbar.h"
#include "about.h"
#include "celebrate.h"
#include "stats.h"
#include <Dialogs.h>

/* Search words are what a writer might type instead of the name:
   "cancel", "turn off", a plain-language word for a Markdown term. */
static const Command kCommands[] = {
    { cHistory,     "Navigate", "History\311",          "versions past earlier undo restore recover backup old revert", "", "Past versions of this document; pick one to read it in place." },
    { cLibrary,     "Navigate", "Library\311",          "open files browse documents projects folder find file", "Cmd-O", "Your writings, recent documents and templates." },
    { cJumpFootnote,"Navigate", "Jump to Footnote",     "note mark back reference endnote go",        "", "With the cursor on a footnote mark ([^1]), go to its note at the end; on the note, back to the mark." },
    { cFollowLink,  "Navigate", "Follow Link",          "open link go url page document cmd-click",   "", "Open the document the link under the cursor points to (or Cmd-click it)." },
    { cFind,        "Write",    "Find\311",             "search look for locate word replace change swap substitute", "Cmd-F", "Find a word or phrase in this document, and replace it if you like: one window, with Find on the first row and Replace on the second." },
    { cFindAgain,   "Write",    "Find Again",           "next match search repeat",                   "Cmd-G", "The next match of what you last looked for." },
    { cFindPrev,    "Write",    "Find Previous",        "back match search before",                   "Cmd-Shift-G", "The previous match." },
    { cReplaceAll,  "Write",    "Replace All",          "change every all matches find swap",         "", "Replace every match at once (one Undo takes it back)." },
    { cVerOlder,    "Navigate", "Older Version",        "history step back earlier past",             "Cmd-<", "While reading a past version: the one before it." },
    { cVerNewer,    "Navigate", "Newer Version",        "history step forward later",                 "Cmd->", "While reading a past version: the one after it." },
    { cVerNow,      "Navigate", "Back to Now",          "history live current leave version",         "Esc", "Leave the past version; back to your writing." },
    { cVerCopy,     "Navigate", "Open Version as a Copy", "history restore duplicate keep old",       "", "Open the version you're reading as a new document beside this one." },
    { cBack,        "Navigate", "Back",                 "return previous link followed go back", "Cmd-[", "Back to where you were before following a link." },
    { cNextTK,      "Navigate", "Next TK",              "placeholder to come todo fill in later find mark xxx", "", "Opens Find on TK, boxes every one in the document and goes to the next; Return keeps going. Type over a TK to fill it in." },
    { cSections,    "Navigate", "Go to Section\311",    "headings outline jump contents toc chapter",  "", "A list of this document's headings in the drawer; pick one to go there." },
    { cNextSection, "Navigate", "Next Section",         "heading down forward jump chapter",           "", "Move the cursor to the next heading." },
    { cPrevSection, "Navigate", "Previous Section",     "heading up back jump chapter",                "", "Move the cursor to the previous heading." },
    { cBold,        "Write",    "Bold",                 "strong heavy emphasis",                       "Cmd-B", "Make the selection bold, or start bold where you type. Or type **two stars** around words." },
    { cItalic,      "Write",    "Italic",               "emphasis slant oblique",                      "Cmd-I", "Make the selection italic, or start italic where you type. Or type *one star* around words." },
    { cStrike,      "Write",    "Strikethrough",        "strike cross out line through delete",        "Cmd-Shift-X", "Strike through the selection. Or type ~~two tildes~~ around words." },
    { cCode,        "Write",    "Code",                 "monospace inline typewriter verbatim",        "Cmd-E", "Show the selection as code. Or type `backticks` around words; three on a line of their own (```) start a code block." },
    { cH1,          "Write",    "Heading 1",            "title header h1 section big",                 "Cmd-Opt-1", "Make this paragraph a level 1 heading, the biggest. Or type # and a space at the start of the line." },
    { cH2,          "Write",    "Heading 2",            "header h2 section subtitle",                  "Cmd-Opt-2", "A level 2 heading. Or type ## and a space at the start of the line." },
    { cH3,          "Write",    "Heading 3",            "header h3 section",                           "Cmd-Opt-3", "A level 3 heading (### and a space)." },
    { cH4,          "Write",    "Heading 4",            "header h4 section",                           "Cmd-Opt-4", "A level 4 heading (#### and a space)." },
    { cH5,          "Write",    "Heading 5",            "header h5 section",                           "Cmd-Opt-5", "A level 5 heading (##### and a space)." },
    { cH6,          "Write",    "Heading 6",            "header h6 section small caps",                "Cmd-Opt-6", "A level 6 heading (###### and a space)." },
    { cNormal,      "Write",    "Normal Paragraph",     "body plain text remove heading clear",        "Cmd-Opt-0", "Turn a heading, list item or quote back into a plain paragraph." },
    { cBullets,     "Write",    "Bulleted List",        "bullets unordered dots list ul",              "Cmd-Shift-8", "Make this paragraph a bulleted list item. Or type - and a space. Tab nests it deeper, Shift-Tab brings it back; Return on an empty item ends the list." },
    { cNumbers,     "Write",    "Numbered List",        "ordered numbers list ol 123",                 "Cmd-Shift-7", "A numbered list item. Or type 1. and a space; Return carries on the numbers." },
    { cTasks,       "Write",    "Task List",            "todo to-do checkbox check checklist tick",    "Cmd-Shift-9", "A task with a box to tick. Or type - [ ] and a space; click the box to tick it." },
    { cQuote,       "Write",    "Quote",                "blockquote block quote citation cite",        "Cmd-Shift-'", "Make this paragraph a quote. Or type > and a space; >> for a quote inside a quote." },
    { cFootnote,    "Write",    "Insert Footnote",      "note reference citation source endnote",     "", "Puts a numbered mark ([^1]) at the cursor and its note at the end of the document, with the cursor in the note ready to type. Jump to Footnote goes back. Or type [^1] yourself and a line starting [^1]: at the end." },
    { cTable,       "Write",    "Insert Table",         "table grid columns rows cells chart tabular", "", "Puts a small table at the cursor: a header row, the --- line under it and one empty row, with the first header selected to type over. Tab goes to the next cell (past the last, a new row); Shift-Tab goes back; Return adds a row, and Return on an empty row ends the table. Or type rows yourself, each starting with |." },
    { cExportText,  "Document", "Export as Plain Text\311", "export copy save as txt text file teachtext send", "", "A copy as plain text, the Markdown marks taken out, for this Mac's other apps (a .txt in the Mac character set). The Save dialog opens beside the Library; the writing itself doesn't change." },
    { cExportMd,    "Document", "Export as Markdown\311", "export copy save as md markdown modern file send", "", "A copy of the Markdown as it is (a .md in UTF-8), for today's apps and computers." },
    { cExportRtf,   "Document", "Export as RTF\311",     "export copy save as rtf rich text word file send styles", "", "A copy as Rich Text: headings, bold, italic and lists kept, for Word here and for today's Macs." },
    { cExportFountain,"Document","Export as Fountain\311", "export copy save as fountain script file send", "", "A Script as a .fountain file for screenplay apps; its # title line becomes the title page." },
    { cExportWriting,"Document","Export Writing as One File\311", "export manuscript combine join whole book chapters one file", "", "The whole writing (a book's title page, chapters and notes) as one Markdown file, in the Library's order. Cuts are left out." },
    { cImage,       "Write",    "Insert Image\311",     "picture photo illustration figure graphic png jpeg gif", "", "Pick a picture file and a link to it, ![description](its path), goes on its own line with the description selected to type over. The picture shows in other apps; here the line shows as a box with the description and the file's name (this Mac doesn't load pictures). Put the cursor in it to see the Markdown." },
    { cInsertTK,    "Write",    "Insert TK",            "placeholder to come mark later fill in xxx",  "", "Puts TK at the cursor: a placeholder for a fact, name or number to fill in later, so you can keep writing. Next TK finds each one; the drawer marks documents that still have some. Or just type TK." },
    { cUndo,        "Write",    "Undo",                 "revert back mistake",                         "Cmd-Z", "Take back the last change." },
    { cRedo,        "Write",    "Redo",                 "again forward",                               "Cmd-Shift-Z", "Put back what Undo took." },
    { cCuts,        "Write",    "Move to Cuts",         "darlings keep cut remove save for later kill your darlings trim", "", "Take the selection out of this document and keep it at the end of Cuts.md beside it, so nothing you cut is lost." },
    { cCut,         "Write",    "Cut",                  "clipboard remove",                            "Cmd-X", "Cut the selection to the clipboard." },
    { cCopy,        "Write",    "Copy",                 "clipboard duplicate",                         "Cmd-C", "Copy the selection." },
    { cPaste,       "Write",    "Paste",                "clipboard insert",                            "Cmd-V", "Paste from the clipboard." },
    { cSelectAll,   "Write",    "Select All",           "everything whole document",                   "Cmd-A", "Select the whole document." },
    { cNew,         "Document", "New Document\311",     "create blank start template",                 "Cmd-N", "A new document, or one from a template." },
    { cTplArticle,  "Document", "New Article",          "template news report piece headline lede",   "", "A new Article from its template." },
    { cTplBook,     "Document", "New Book",             "template novel book chapters project memoir", "", "A new Book: title page, Outline, Chapters and Notes." },
    { cTplEssay,    "Document", "New Essay",            "template argument opinion blog post",        "", "A new Essay from its template." },
    { cTplJournal,  "Document", "New Journal",          "template diary entry daily pages",           "", "A new Journal entry." },
    { cTplScript,   "Document", "New Script",           "template screenplay fountain film play",     "", "A new Script, in Fountain." },
    { cTplStory,    "Document", "New Short Story",      "template fiction tale story",                "", "A new Short Story." },
    { cSave,        "Document", "Save",                 "store write keep",                            "Cmd-S", "Save now (the app also saves on its own)." },
    { cMarks,       "View",     "Show Markdown",        "markers syntax source reveal hide markdown symbols", "Cmd-M", "Show the Markdown marks (# ** > ...) in every paragraph, not just the one you're in; again to hide them." },
    { cBigger,      "View",     "Bigger Text",          "zoom in larger increase font size",           "Cmd-=", "Bigger text." },
    { cSmaller,     "View",     "Smaller Text",         "zoom out decrease font size",                 "Cmd--", "Smaller text." },
    { cNextFont,    "View",     "Next Font",            "typeface change font",                        "Cmd-Opt-F", "Try the next font this Mac has." },
    { cWords,       "View",     "Show Word Count",      "words count statistics hide turn off",        "", "Show or hide the word count in the footer." },
    { cClock,       "View",     "Show Session Clock",   "timer time elapsed hide turn off",            "", "Show or hide the session clock in the footer." },
    { cDrawer,      "View",     "Drawer",               "menu sidebar hamburger panel",                "Cmd-\\", "Open the drawer." },
    { cSettings,    "View",     "Settings\311",         "preferences options prefs font size",         "", "Text size, font, footer, the Library's place." },
    { cFocusMinutes,"View",     "Focus for Minutes\311", "timer goal pomodoro session time write sprint custom", "", "Set a goal in minutes (Custom... in the drawer's Focus). The clock starts when you start typing and counts down in the footer; at the goal, a bell and a celebration." },
    { cFocusWords,  "View",     "Focus for Words\311",   "goal target count write sprint new words custom",    "", "Set a goal in new words (Custom... in the drawer's Focus). The footer counts them as you type; at the goal, a bell and a celebration." },
    { cFocusClear,  "View",     "Clear Focus Goal",     "stop cancel timer goal turn off",             "", "Stop the current goal." },
    { cStats,       "Navigate", "Stats for Writers\311", "statistics totals words time milestones progress numbers", "", "Your totals: words, time, days, documents, goals; milestones reached." },
#if kCelebrationGallery
    { cGallery,     "App",      "Celebration Gallery\311", "test animations celebrations play fireworks", "", "Test builds only: play each celebration." },
#endif
    { cHelp,        "App",      "Help\311",             "how to manual guide instructions commands shortcuts keys", "Cmd-?", "This page: the Library, the writing screen, the drawer and every command." },
    { cAbout,       "App",      "About Mac MD Write\311", "version info credits feedback report issue idea bug qr", "", "What the app is for, its version, and a QR code to report issues or ideas." },
    { cTiming,      "App",      "Launch Timing",        "speed performance startup slow time how long", "", "How long the last launch took, step by step." },
    { cWinTiming,   "App",      "Window Timing",        "speed performance slow help history fold time how long", "", "How long the last Help, version, fold or close took, step by step (for testing)." },
    { cQuit,        "App",      "Quit",                 "exit close leave stop",                       "Cmd-Q", "Save and quit." },
};

#define kCount ((short)(sizeof(kCommands) / sizeof(kCommands[0])))

const Command *Cmd_Table(short *count)
{
    *count = kCount;
    return kCommands;
}

/* Toggles read as what they will do: "Hide Word Count" while it shows. */
const char *Cmd_Label(const Command *c)
{
    Prefs p;
    switch (c->id) {
    case cMarks:
        return Ed_ShowMarks() ? "Hide Markdown" : c->name;
    case cWords: case cClock:
        Prefs_Load(&p);
        if (c->id == cWords) return (p.hide & 1) ? c->name : "Hide Word Count";
        return (p.hide & 2) ? c->name : "Hide Session Clock";
    }
    return c->name;
}

/* The default templates' names, as the Library shows them. */
static const unsigned char *TemplateName(short id)
{
    switch (id) {
    case cTplArticle: return (const unsigned char *)"\pArticle";
    case cTplBook:    return (const unsigned char *)"\pBook";
    case cTplEssay:   return (const unsigned char *)"\pEssay";
    case cTplJournal: return (const unsigned char *)"\pJournal";
    case cTplScript:  return (const unsigned char *)"\pScript";
    }
    return (const unsigned char *)"\pShort Story";
}

Boolean Cmd_Available(short id)
{
    switch (id) {
    case cCut: case cCopy:
        return Ed_HasSelection();
    case cCuts:
        return Ed_HasSelection() && Doc_HasFile();
    case cNextSection: case cPrevSection:
        return Ed_HasHeadings();
    case cFocusClear:
        return Chrome_GoalKind() != 0;
    case cHistory:
        return Doc_HasFile();
    case cBack:
        return Link_CanGoBack();
    case cReplaceAll:
        return Bar_IsOpen() && !Bar_IsViewing();
    case cExportFountain:
        return Export_IsScript();
    case cExportWriting:
        return Doc_HasFile();
    case cVerOlder: case cVerNewer: case cVerNow: case cVerCopy:
        return Bar_IsViewing();
    case cTplArticle: case cTplBook: case cTplEssay:
    case cTplJournal: case cTplScript: case cTplStory:
        return Lib_HasTemplate(TemplateName(id));
    }
    return true;
}

static void ToggleStatus(short bit)
{
    Prefs p;
    Prefs_Load(&p);
    p.hide ^= bit;
    App_SetStatusParts(!(p.hide & 1), !(p.hide & 2));
}

static void AppendNumL(unsigned char *s, long v)
{
    char d[12];
    short k = 0;
    do { d[k++] = (char)('0' + v % 10); v /= 10; } while (v > 0);
    while (k > 0) s[++s[0]] = (unsigned char)d[--k];
}

static short AppendNum(unsigned char *s, short n, short v)
{
    char d[6];
    short k = 0;
    do { d[k++] = (char)('0' + v % 10); v /= 10; } while (v > 0);
    while (k > 0) s[++n] = (unsigned char)d[--k];
    return n;
}


/* "Focus for how many minutes?" A small classic dialog; the last goal of
   that kind is offered again (25 minutes, 500 words to start). */
static void AskGoal(char kind)
{
    Prefs pr;
    long lastMin, lastWords;
    unsigned char num[16];
    DialogPtr d;
    short hit, type, i;
    long v = 0;
    Handle h;
    Rect box;
    ParamText(kind == 'm' ? (const unsigned char *)"\pFocus for how many minutes?"
                          : (const unsigned char *)"\pFocus for how many new words?",
              (const unsigned char *)"\p", (const unsigned char *)"\p", (const unsigned char *)"\p");
    Prefs_Load(&pr);                     /* the last Other... kept, across launches */
    lastMin = pr.goalMin > 0 ? pr.goalMin : 25;
    lastWords = pr.goalWords > 0 ? pr.goalWords : 500;
    d = GetNewDialog(201, NULL, (WindowPtr)-1);
    if (!d) return;
    num[0] = 0;
    AppendNumL(num, kind == 'm' ? lastMin : lastWords);
    GetDialogItem(d, 4, &type, &h, &box);
    SetDialogItemText(h, num);
    SelectDialogItemText(d, 4, 0, 32767);         /* typing replaces it */
    ShowWindow(d);
    do {
        ModalDialog(NULL, &hit);
    } while (hit != 1 && hit != 2);
    if (hit == 1) {
        GetDialogItem(d, 4, &type, &h, &box);
        GetDialogItemText(h, num);
        for (i = 1; i <= num[0]; i++)
            if (num[i] >= '0' && num[i] <= '9' && v < 100000L)
                v = v * 10 + (num[i] - '0');
    }
    DisposeDialog(d);
    if (hit != 1 || v <= 0) return;
    if (kind == 'm') { if (v > 600) v = 600; pr.goalMin = v; }
    else pr.goalWords = v;
    Prefs_Save(&pr);
    Chrome_SetGoal(kind, v);
}

void Cmd_Run(short id)
{
    switch (id) {
    case cBold:        Ed_Format('*', 2); break;
    case cItalic:      Ed_Format('*', 1); break;
    case cStrike:      Ed_Format('~', 2); break;
    case cCode:        Ed_Format('`', 1); break;
    case cNormal:      Ed_BlockFormat(0); break;
    case cH1: case cH2: case cH3: case cH4: case cH5: case cH6:
                       Ed_BlockFormat((short)(id - cH1 + 1)); break;
    case cBullets:     Ed_BlockFormat('b'); break;
    case cNumbers:     Ed_BlockFormat('n'); break;
    case cTasks:       Ed_BlockFormat('t'); break;
    case cQuote:       Ed_BlockFormat('q'); break;
    case cUndo:        Ed_Undo(); break;
    case cRedo:        Ed_Redo(); break;
    case cCut:         Ed_Cut(); break;
    case cCopy:        Ed_Copy(); break;
    case cPaste:       Ed_Paste(); break;
    case cSelectAll:   Ed_SelectAll(); break;
    case cMarks:       Doc_ToggleMarks(); break;
    case cNextSection: Ed_JumpSection(1); break;
    case cPrevSection: Ed_JumpSection(-1); break;
    case cSections:    Drawer_OpenBlade('s'); break;
    case cHistory:     Drawer_OpenBlade('h'); break;
    case cFind:        Bar_OpenFind(); break;
    case cFindAgain:   Bar_Next(1); break;
    case cFindPrev:    Bar_Next(-1); break;
    case cReplaceAll:  Bar_Replace(true); break;
    case cVerOlder:    Bar_Step(-1); break;
    case cVerNewer:    Bar_Step(1); break;
    case cVerNow:      Bar_Close(); break;
    case cVerCopy:     Bar_OpenCopy(); break;
    case cHelp:        Bar_Help(); break;
    case cStats:       Drawer_OpenBlade('x'); break;
    case cGallery:     Drawer_OpenBlade('g'); break;
    case cAbout:       About_Open(); break;
    case cLibrary:     Lib_Open(); break;
    case cNew:         Lib_OpenNew(); break;
    case cSave:        Doc_SaveCommand(); break;
    case cBigger:      App_StepSize(1); break;
    case cSmaller:     App_StepSize(-1); break;
    case cNextFont:    App_CycleFont(); break;
    case cWords:       ToggleStatus(1); break;
    case cClock:       ToggleStatus(2); break;
    case cDrawer:      Drawer_Open(); break;
    case cSettings:    Drawer_OpenBlade('t'); break;
    case cTiming:      App_ShowLaunchTiming(); break;
    case cWinTiming:   Bar_ShowTiming(); break;
    case cNextTK:      Bar_NextTK(); break;          /* the find bar, TK mode */
    case cBack:        Link_Back(); break;
    case cTplArticle: case cTplBook: case cTplEssay:
    case cTplJournal: case cTplScript: case cTplStory:
        if (!Lib_NewFromTemplateNamed(TemplateName(id))) SysBeep(1);
        break;
    case cCuts:
        switch (Doc_MoveToCuts()) {
        case 0: Chrome_ShowMessage((const unsigned char *)"\pMoved to Cuts", 2); break;
        case 2: Chrome_ShowMessage((const unsigned char *)"\pThis is Cuts: use Cut instead", 3); break;
        case 3: SysBeep(1); break;
        }
        break;
    case cFootnote:
        if (!Ed_InsertFootnote())
            Chrome_ShowMessage((const unsigned char *)"\pFootnote marks go in the text, not in a note", 3);
        else
            Stats_FootnoteAdded();
        break;
    case cTable:
        Ed_InsertTable();
        break;
    case cImage:
        Doc_InsertImage();
        break;
    case cExportText:     Export_Run(kExPlain); break;
    case cExportMd:       Export_Run(kExMarkdown); break;
    case cExportRtf:      Export_Run(kExRTF); break;
    case cExportFountain: Export_Run(kExFountain); break;
    case cExportWriting:  Export_Run(kExWriting); break;
    case cJumpFootnote:
        if (!Ed_JumpFootnote())
            Chrome_ShowMessage((const unsigned char *)"\pPut the caret on a footnote mark or note", 3);
        break;
    case cFollowLink: {
        static char url[256];
        long a, b;
        Ed_SelRange(&a, &b);
        if (Link_At(a, url, sizeof url)) Link_Follow(url);
        else Chrome_ShowMessage((const unsigned char *)"\pPut the caret in a link", 3);
        break;
    }
    case cFocusMinutes: AskGoal('m'); break;
    case cFocusWords:  AskGoal('w'); break;
    case cFocusClear:  Chrome_SetGoal(0, 0); break;
    case cInsertTK:    Ed_InsertTK(); break;
    case cQuit:        App_Quit(); break;
    }
}
