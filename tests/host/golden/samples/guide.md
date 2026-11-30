# Product Guide

Mac MD Write is a quiet Markdown writer for the compact Macs. This guide is an ordinary document: edit it, keep it, or move it to the Trash.

## This build adds

- Export: the drawer's Export (or Command-K, export) saves a copy as plain text, Markdown, RTF or, for a script, Fountain; or a whole writing as one Markdown file. Import takes .fountain scripts too.
- Images: Command-K, Insert Image links a picture file; the line shows as a box with its description, and the picture in other apps.
- Help and Command-K answer questions: try "how do I add a table".
- Links follow renames: rename a document or folder and the links to it in that writing are rewritten.
- Simple tables: Command-K, Insert Table. Rows start with |; Tab goes from cell to cell.
- Footnotes show as [1], tidy until you put the cursor in them.
- Your existing Markdown documents: Import... at the top right of the Library copies a .md (or .txt) file into My Writings as a new writing; the original stays where it was. A floppy, a shared disk or a SCSI card brings files onto this Mac.
- Links between documents: Command-click one to go there, and Command-[ to come back. The Book title page links to its Outline, chapters and notes. A web link shows its address and a QR code: scan it with your phone.
- The Library: inside a writing, Recent steps aside and your documents get two rows. In a folder like Chapters, New makes the next chapter.
- Six templates: Article, Book, Essay, Journal, Script and Short Story.
- History in the drawer (or Command-K, History): pick a past version and it opens as a copy beside your document.
- Command-K, Focus for Minutes or Focus for Words: a goal for this sitting, shown in the footer.
- Command-K, Insert TK marks a spot to come back to; Next TK finds it.
- Command-K, Move to Cuts keeps a passage you cut in Cuts, beside your document.
- Command-K, Insert Footnote adds a mark and its note at the end; Jump to Footnote goes between them.
- Every writing is a folder in the Library: the New tile starts one, and it can grow into a project with more documents and folders.
- Import copies a Markdown file from anywhere into a writing of its own.
- Settings: Move Library and Back Up Library.
- Command-K, then Launch Timing: how long this launch took.

## Writing

Markdown shows as you type: the markers hide and the text takes its style. Command-M shows the markers for this document, and hides them again. The arrow keys and Delete step over hidden markers.

Inline styles look like this: **bold**, *italic*, `code` and ~~struck~~. What to type, and the keys:

| Style  | Type       | Keys            |
| ------ | ---------- | --------------- |
| Bold   | **bold**   | Command-B       |
| Italic | *italic*   | Command-I       |
| Code   | `code`     | Command-E       |
| Struck | ~~struck~~ | Shift-Command-X |

A backslash keeps a character plain: \*not italic\*.

## Paragraphs

What starts a line decides what kind of paragraph it is:

| Paragraph | Starts with      | Keys                  |
| --------- | ---------------- | --------------------- |
| Heading   | # and a space    | Option-Command-1      |
| Smaller   | ## to ######     | Option-Command-2 to 6 |
| Quote     | >                | Shift-Command-'       |
| Bullet    | -                | Shift-Command-8       |
| Number    | 1.               | Shift-Command-7       |
| Task      | - [ ]            | Shift-Command-9       |
| Plain     | none of these    | Option-Command-0      |

> A quote looks like this.

- A bullet
  - Tab nests it, Shift-Tab brings it back
1. A number
- [ ] A task: click its box

Return continues a list or quote; Return on an empty item ends it. Three dashes on a line make a rule:

---

Three backticks on a line start a code block, and three more end it.

A simple table: rows start with |, and a line of dashes sits under the header, like the ones in this guide. Command-K, Insert Table makes one. Try the keys in this table; it's yours to change:

| Key           | In a table                          |
| ------------- | ----------------------------------- |
| Tab           | Next cell; past the last, a new row |
| Shift-Tab     | The cell before                     |
| Return        | A new row below                     |
| Return, empty | Ends the table                      |

An image is a link with ! in front, on a line of its own: ![a description](picture.png). This Mac doesn't load pictures, so the line shows as a box with the description and the file's name; put the cursor in it to see the Markdown. Command-K, Insert Image picks the file and writes the link. This one is an example (there's no such picture):

![A harbour at dawn](harbour.png)

## The pill and Command-K

Select text with the mouse and a pill appears: Cut, Copy, Paste and Format. Press and hold on the page for Paste and Select All. Command-K opens the command palette: type a few letters of anything the app can do.

## The drawer

Command-\ (or the three bars at the top left) opens the drawer: the writing this document is in, its Sections (headings), Settings, the Library and Quit.

## Keys at a glance

| Keys              | Does                          |
| ----------------- | ----------------------------- |
| Command-K         | Every command, by name        |
| Command-\         | The drawer                    |
| Command-O         | The Library                   |
| Command-N         | Something new                 |
| Command-F         | Find and replace              |
| Command-M         | Show or hide the markers      |
| Command-[         | Back along a followed link    |
| Command-= and --  | Bigger or smaller text        |
| Command-?         | Help                          |
| Command-Q         | Save and quit                 |

## The Library

Command-O opens the Library: Recent, My Writings and Templates. Click a + tile once to make something new; double-click a folder to open it, or a document to write in it. Click a name in the path above the documents, or press Command-Up, to go back up. Command-N opens the Library with New picked: press Return.

Templates start a piece with a little structure. Each opens with an Untitled heading: type your title over it and the writing takes that name. Fill in the short prompts or delete them, then write below the line. Book is a whole writing: a title page, an Outline, a Chapters folder and Notes for people, places and research; the title page links to each (Command-click a link to go there). Script is Fountain, the plain-text screenplay format; its [[notes]] and = lines never print. Add your own templates by putting Markdown files in the Templates folder.

## Templates

Each starts a new writing with a little structure. Press Command-K and type its name, or find it on the Library's Templates shelf.

- **Article**: Command-K, New Article. A headline, the lede, why it matters, then the details, most important first. [How To Write Great Articles](https://owl.purdue.edu/owl/subject_specific_writing/journalism_and_journalistic_writing/the_inverted_pyramid.html)
- **Book**: Command-K, New Book. A whole writing: a title page (type the title there and the book takes its name), an Outline, a Chapters folder and Notes for people, places and research. [How To Write Great Books](https://en.wikipedia.org/wiki/Writing_process)
- **Essay**: Command-K, New Essay. What the reader should believe, your points, the other side, why it matters. [How To Write Great Essays](https://owl.purdue.edu/owl/general_writing/academic_writing/essay_writing/index.html)
- **Journal**: Command-K, New Journal. Write without stopping; fix nothing. [How To Write Great Journals](https://en.wikipedia.org/wiki/Diary)
- **Script**: Command-K, New Script. Fountain, the plain-text screenplay format. [How To Write Great Scripts](https://fountain.io/syntax/)
- **Short Story**: Command-K, New Short Story. Who, what they want, what stands in the way, the turn, the end. [How To Write Great Short Stories](https://en.wikipedia.org/wiki/Short_story)

Inside a Book: [How To Write Great Outlines](https://en.wikipedia.org/wiki/Outline_%28list%29), [Chapters](https://en.wikipedia.org/wiki/Chapter_%28books%29), [Characters](https://en.wikipedia.org/wiki/Characterization), [Places](https://en.wikipedia.org/wiki/Setting_%28narrative%29) and [Research](https://owl.purdue.edu/owl/research_and_citation/conducting_research/research_overview/index.html).

## Saving

A new page is named when you first pause: the writing and its first document take their name from your first line (Command-S names it yourself). After that it saves itself whenever you pause, and Command-Q saves and quits. Your last document reopens where you left off. Files are plain UTF-8 Markdown, so they round-trip with modern editors; each keeps an invisible history beside it.

To send a copy elsewhere, use the drawer's Export:

| Export as  | For                                 |
| ---------- | ----------------------------------- |
| Plain Text | This Mac's other apps, marks gone   |
| Markdown   | Today's computers, as it is         |
| RTF        | Word, with headings and bold kept   |
| Fountain   | Screenplay apps (Scripts only)      |
| One File   | A whole writing, joined in order    |

## Quiet chrome

There is no menu bar. Pause or move the mouse and a footer appears: word count, session clock and the save dot. The top edge shows the title. Type and they vanish.

| Save dot | Means   |
| -------- | ------- |
| Ring     | Unsaved |
| Dithered | Saving  |
| Solid    | Saved   |

