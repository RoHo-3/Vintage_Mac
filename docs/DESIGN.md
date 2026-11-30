# Mac MD Write — Design Overview

Living record of design decisions. Pixel values assume the 512×342, 72 ppi,
1-bit screen of the compact Macs (1 pt = 1 px).

## Help is part of every feature (Robert, Nov 29)

A feature isn't done until Help says how to use it: every command's line
in the command table (commands.c, `help`) says what it does and how to do
it, including the Markdown a writer can type instead and the keys that go
with it, and anything with more than one step gets a line in Help's
"Writing features" (about.c). The same goes for the Product Guide. Every
milestone's review checks Help against the full set of commands, keys and
clicks.

## The four spaces (Robert, 0.06)

Mac MD Write has four kinds of space, and each keeps its own look:
- **The writing canvas:** the page, quiet, nothing over it but the strip
  and footer when asked for.
- **The Library space:** the full-screen Library.
- **The Drawer and its blades:** panels that slide over a dimmed page.
- **The Companion Tools & Features canvas:** the faux-window (Find, Find
  and Replace, History, Help): a System 6 title bar, a panel of fields
  and push buttons, the page framed with a modal dialog's border. We own
  this look: new companion features (Stats for Writers next) come here.

## Principle: a quiet app

The app stays silent by default so writing stays distraction-free.

- Status is ambient, never announced: the save dot, the footer clock and
  other indicators appear only when the writer pauses, and change in place.
- Toasts are for truly important events only — most often ones the writer
  asked for (e.g. their Focus Timer finishing). Routine system events
  (saves, autosaves, recoveries that succeed) never toast.
- System-initiated messages are kept to the bare minimum; when one is
  unavoidable it is non-modal and never takes focus from the text.

## Principle: each surface has one job

- **The writing view** is for writing. Nothing else lives on the canvas.
- **The hamburger drawer is the document explorer:** it navigates the
  document you are in and the project it belongs to (project files, headings
  on this page, drafts). It exists only in the writing view.
- **The Library** manages files: new, open, duplicate, rename, export,
  trash. It has its own actions and no hamburger.

When a new feature arrives, it goes on the surface whose job it matches.

## Principle: one way to do a thing

- Every task has exactly one way to do it. No cluttered UI with many routes
  to the same result.
- If feedback shows the one way is wrong, we **change** it; we do not add a
  second way alongside it.
- If feedback is split (60/40, 50/50), we leave it alone until there is a
  necessary reason to change it.
- "One way" means **one path per input method**. With the mouse there is
  exactly one path to each task. Keyboard input (shortcuts, typed Markdown,
  the Cmd-K palette) is an interaction-support and accessibility layer for
  the same commands, not a second way. Example: the selection pill's **B**
  is the mouse path to bold; typing `**` or Cmd-B is the keyboard path.
- Within the keyboard layer, each command still has one shortcut (no
  aliases — e.g. Cmd-W does not duplicate Cmd-O).

## Principle: naming happens in place

Every naming task — renaming a file or project in the Library, naming a new
project, marking a version in History — works like renaming in the Finder:
the name becomes an editable field right where it sits, its text already
selected so typing replaces it. **Return** confirms, **Esc** cancels and
leaves things as they were. There are no naming dialogs or pop-ups.

## Principle: how we respect the people who write with it

The rule I'd hold to: celebrate what the writer did, add up totals that
only grow, and never take anything away. That means no streaks to lose, no
daily check-ins, no reminders, no comparing with other people, and no
countdowns. Each moment is rare, says so once, and then sits quietly in
Stats.

In practice: celebrations (Focus goals, Stats for Writers milestones) can
be turned to Quiet in Settings; nothing asks for attention when the app
isn't being used; and anything the app counts is the writer's own, shown
only to them.

## 1. Platform

| Decision | Value |
|---|---|
| Hardware | Mac Plus, SE, SE/30 — single 68000 build, 32-bit clean |
| RAM target | 4 MB machine; ~1 MB app partition (768 KB minimum) |
| System | System 6 and 7. Use pre-FSSpec HFS calls; gate System 7 extras with `Gestalt` |
| Toolchain | Retro68 (GCC). No C standard library — Toolbox calls only |
| Perf baseline | Real Mac Plus (8 MHz 68000) |
| Finder icons | A typewriter (paper, two rows of round keys, return lever) for the app; a page with a small typewriter for its `.md` documents (TEXT, creator MMDW). 32x32 ICN# and 16x16 ics#, our own drawings (build 128). The app sets its own bundle bit at launch, since the build tools don't |

## 2. Layout

- Full-screen borderless canvas. The system menu bar is hidden while writing
  and reappears when the cursor touches the top edge (so classic users can
  still find commands).
- Optional 20 px top strip: hamburger (16×16) left, `Project › Document`
  title centered (just the document name for a standalone file).
  The only controls in the strip are the hamburger and, after a jump, the
  back chip (see Going back). Shown on launch / mouse movement; hidden on
  keystroke.
- Text column: **420 px** wide, **46 px** margins each side ("balanced compact").
- Scroll position: 2 px hairline on the right edge instead of a scrollbar
  (built for 0.06): the last 2 pixels, which lines never paint; only when
  the document is longer than the screen; the thumb is the part on
  screen, at least 6 px, redrawn only when it moves.
- Status footer (10 px): fades in after ~2 s idle. Left: word count and
  session time, separated by a slash — `1,284 words / 5:45`. Right: the
  6 px save dot (see Save state).

## 3. Typography

Writing canvas: monospace writing font (iA Writer Mono family, pending the
license/rename check — see fonts/README.md), hand-tuned bitmap strikes.

| Element | Size | Style |
|---|---|---|
| Body | 10 px | Regular — 6 px advance, ~70 chars/line |
| H6 | 10 px | Bold + all caps |
| H5 | 12 px | Bold |
| H4 | 12 px | Bold + underline |
| H3 | 14 px | Bold |
| H2 | 16 px | Bold |
| H1 | 20 px | Bold |

Strikes to tune: 10/12/14/16/20 px × Regular/Bold. Bold comes from the real
Bold font, never QuickDraw synthetic bold. Integer advance widths per size.

UI chrome uses a proportional bitmap face (Chicago 12 / Geneva 9) so the
interface is visually distinct from the prose.

## 4. Interaction patterns

- **Inline Markdown (WYSIWYM):** headings rendered at size as you type; syntax
  markers (`**`, `_`, `` ` ``) visible only in the paragraph holding the
  cursor (that paragraph re-wraps as they appear). A heading's `#` prefix
  never takes inline space: when shown it hangs in the left margin (every
  prefix up to `###### ` fits in 46 px), so headings never shift.
- **Spaces around markers follow standard Markdown:** an opening `**`, `*`,
  `_` or `~~` can't be followed by a space, and a closing one can't follow a
  space, so `~~ b ~~` and `** b **` stay plain text, as they do on GitHub.
- **Hamburger drawer = document explorer, built from blades.** The 180 px
  drawer is headed with the current document's name and lists:
  `<Project name> ›`, `Sections ›`, `Links ›`, `Find ›`, `Focus Timer ›`, `History ›`,
  `Export ›`, `Settings ›`, then `Library…` and `Quit`. A `›` row slides a
  full-height blade over the drawer; a 14 px strip of the panel underneath
  stays visible with `‹` as the back target (no vertical labels — QuickDraw
  can't rotate text). Max stack: drawer → Project → one folder, matching the
  three-level project rule. The drawer reopens to the project/folder blade
  last used, so switching files stays one click (other blades reopen at the
  main panel). A blade floats: an inset card (6 px from top and bottom), 1 px
  frame, classic 1 px drop shadow right and bottom; the panel underneath is
  dimmed away entirely (no strip, no lines), so the blade is the only thing
  open. Back is a plain « (no box), as in the Library; the drawer's own
  hamburger stays a plain hamburger. (Settled in builds 70-75.) Keys: ↑↓ move, → opens, ← / Esc back.
  The writing row (the folder the open document is in) is hidden for a page
  not yet saved. Rows that list files carry a small icon at the front, a
  folder for writings and folders and a page for documents, as in the
  Finder's list views; `›` at the end means "opens another level". Only the
  selection is inverted; the open document's name is bold (a Window menu's
  check mark), and a writing's blade opens with the selection on it. Sections
  is greyed until the document has a heading. A writing's blade ends with
  New Document and (one level of folders) New Folder…. Blade slide is a few frames
  on an SE/30, instant on a Plus. 50%
  dither over the canvas behind it.
- **Command palette (Cmd+K):** ~260×170 centered card, substring filtering,
  shortcuts right-aligned.
- **Selection pill** (mouse selections only): see §4a.
- **No blocking alerts** for routine events (see Principle: a quiet app).
- **Mouse and keyboard parity:** every command can be clicked, and frequent ones have a shortcut shown beside them (an accelerator, not a second way).

### Keyboard

| Keys | Action |
|---|---|
| Option+←/→ | Word left/right |
| Cmd+←/→ | Line start/end |
| Cmd+Delete | Delete to line start |
| Cmd+Z / Cmd+Shift+Z | Undo / redo (multi-level) |
| Cmd+K | Command palette |
| Cmd+\ | Toggle drawer |
| Cmd+Shift+D | Drafts |
| Cmd+F | Find |
| Cmd+S | Save now |
| Cmd+= / Cmd+- | Body 10 px ↔ 12 px |

### Command palette (Cmd-K)

The palette lists **every command in the app, and nothing that exists only
there.** It is the keyboard layer over the same command set, and it doubles
as discoverable help: type what you want, see the command and its shortcut.

In code, one **command table** drives everything: each entry has a name,
search keywords (hand-coded synonyms, e.g. Stop Focus Timer also matches
"cancel", "end", "turn off" — so "cancel focus timer" finds it), shortcut, the surface it lives on, and an availability
test (e.g. "Next section" only when the document has headings). Drawer
rows, shortcuts and the palette all read from it, so they cannot drift.

| Group | Commands |
|---|---|
| Navigate | Go to file… (current project) · Go to section… · Next / previous section · Library… · Find… · Find next |
| Write | Bold · Italic · Heading 1–6 · Note · Undo · Redo · Cut · Copy · Paste · Select all |
| Document | New document · Mark this version… · History… · Export as Markdown… · Export as template… · Export project as one file · Print… |
| Focus | Start Focus Timer (15/25/45/60/custom) · Stop Focus Timer |
| View | Text size 10 / 12 px · Show/hide session clock · Show/hide word count |
| App | About Mac MD Write · Quit |

### Smart typography (0.07, built 196)

Settings › **Smart quotes and dashes**, off by default (it changes the
Markdown source). While on: straight quotes curl (opening after a space,
a line's start, ( [ or another opening quote; closing otherwise; ' after
a letter is an apostrophe), -- becomes an em dash (not at a line's start,
where --- is a rule), ... an ellipsis. Never inside code (a fenced block,
its fence, an open backtick span). The swap is its own Undo step: Undo
gives back the plain characters.

### Find & Replace

**As built in 185 (Robert's go on comps B-E, "Find and History as a
window"):** the bar is a window's top. A System 6 title bar (six fine
stripes, the title in a white gap in Chicago, a close box that closes as
Esc does) names it: Find, Find and Replace, Find TKs, a version ("Nov 27
16:24, 3 of 12") or Help. Under it, a panel of 24 px rows: labels with
colons, the fields (square, text 3 px inside, as the Dialog Manager draws
them), and Mac push buttons, inverted while pressed: Next (the default,
ringed: Return) and Previous; Replace and Replace All on the second row;
Older and Newer on a version. **Find and Replace are one window**
(Robert, Nov 30): Cmd-F, Cmd-K Find… and the drawer's Find… all open it
with both rows. There is no Cmd-H: on today's macOS it hides the
emulator's window (so it can't be tested in Snow), and it isn't the
Windows Ctrl-H either way, so Replace has no key of its own. From a drawer row (a version,
Find…, Help) the window opens with the Finder's zoom: twelve dotted
outlines growing from the row to the screen, a tick each (Robert's pick,
"Transition A"); closing it (Esc or the close box) zooms back to that
row's place, as the Finder sends a closing window back to its icon.
Opened from the keyboard (Cmd-F, Cmd-?), it opens and closes
without a zoom: there's no place to come from or go back to. While the bar is open the page is framed with a
modal dialog's border (thin outer line, 2 px gap, 3 px inner line, dimmed
outside), and the word count, clock and save dot stay hidden. The notes
below are the earlier design; where they differ, this paragraph holds.

Built for 0.06 (sketch: `docs/sketches/Find and History (0.06).png`). A bar
across the top of the page, not a drawer blade: the page stays in view and
nothing covers the writing. Opened by **Cmd-F**, Cmd-K › Find…, or
**Find…** in the drawer (between Focus and History).

- **One bar, both rows always:** `Find [....] 2 of 3 ◀ ▶  Esc closes` and
  `Replace [....] (Replace) (Replace All)`. Choosing Replace moves nothing
  (less motion). The page moves down by the bar's height while it's open
  and back when it closes.
- Matches are **boxed**; the current one is the selection. "2 of 3", or
  "Not found". Case-blind (A–Z); plain text, no options yet.
- Keys: Return or **Cmd-G** next, Shift-Return or **Cmd-Shift-G** previous
  (wrapping), Tab between the fields, Cmd-V pastes into a field, **Esc**
  closes and leaves the match selected. A click in the page gives the
  typing back to the page; the bar stays and recounts as you edit.
- **Replace** changes the current match and moves to the next; **Replace
  All** is one edit (one Undo takes it all back) and says how many.
- **TK mode:** Next TK (Cmd-K) opens the bar labelled "TKs" with every TK
  boxed, "2 of 5", and the same keys to step through them; it follows the
  TK rule (capital T and K, standing alone). Typing in the field makes it
  an ordinary search again. Across a writing, the drawer's dots show which
  documents still have TKs.
- Later, if asked for: Match case, Whole word, and Find in All Documents
  (a drawer list of matches across a writing; sketch C, 0.06 sheet).

### About and Help

Built for 0.06.
- **About Mac MD Write…** (Cmd-K, or About… at the bottom of the drawer):
  a card over the page with the app's purpose (placeholder text from
  Robert), the version and build, and a **QR code** for the project's
  Issues page (https://github.com/RoHo-3/Vintage_Mac/issues), where
  problems and ideas are collected. A phone reads it off the 1-bit screen;
  no network on the Mac. The code is made once with OpenCV's encoder
  (level M, 33 x 33 modules), checked to decode, and kept as a table in
  `src/qr.inc`; the Mac only draws it. Any key or click closes the card.
- **Help** (**Cmd-?**, Cmd-K, or Help at the bottom of the drawer): a
  read-only page shown in place, like a past version: black strip "Help"
  with "Esc returns to your writing", a header with the QR code, and a
  Find row (Help is searchable). The page explains the three surfaces
  (Library, writing screen, drawer), then lists **every Cmd-K command**
  with its shortcut and one line on what it does. That list is generated
  from the command table (`commands.c`, each entry's `help` text), so a
  new command is in Help as soon as it's in Cmd-K.
- **"How do I…" (0.07, built 216):** Search takes a question. Two words
  or more (or a word Help doesn't contain) select the line that best
  answers it, "Answer 1 of 3" beside the field, Return for the next.
  Cmd-K does the same when nothing matches the words as typed. The
  question is cut to the words that matter, with everyday synonyms
  (ask.c), so new commands are answered as soon as they're in the table.

### Going back

Any jump pushes the place you left onto a **back stack**: following a link,
a backlink, a Links/Sections entry, or switching files in the project
blade. An entry is document + cursor position + scroll position, so going
back returns you exactly where you were — no closing, no Library. (The
current document is autosaved on every switch.)

- **Mouse:** a `‹ Day Two` chip appears in the top strip, right of the
  hamburger, naming where Back goes. Click to go back; repeat to walk
  further back. **Press and hold** the chip for a classic Mac pop-up menu
  of recent places (like holding a browser's Back button).
- **Keyboard:** Cmd-[ back, Cmd-] forward.
- The chip disappears when the stack is empty. Up to 20 places are kept for
  the session (a few hundred bytes); the stack is not saved on quit.
- Not to be confused with **History**, which is versions of a document.

## 4a. Selection pill and Markdown behavior

### The pill

Modeled on iPhone text selection: a multi-level pill that drills down like
the drawer's blades. The old Mac has no right-click or context menus; the
pill is this app's context menu.

| Level | Contents | Acts on |
|---|---|---|
| 1 | Cut · Copy · Paste · Format › | the selection |
| Format | ‹ · B · I · S · Code · Link · Note · Paragraph › | the selected text |
| Paragraph (two rows) | ‹ beside: row 1 H1–H6 · row 2 • List · 1. List · ☐ Task · “ Quote | the whole paragraph(s) |

- **Shape:** a single row, except Paragraph, which stacks two rows
  (headings, then blocks) to keep the pill compact (~200 px wide).
- **Placement:** centered just above the selection, clamped to the text
  column; flips below when the selection is near the top of the screen.
- **Timing:** appears on mouse-up (never during the drag); disappears on
  typing, clicking elsewhere, or Esc.
- **Press and hold** on the page (half a second, no drag, nothing selected)
  shows a small pill at the cursor: Paste · Select All (Select All then
  shows the full pill). The one-button Mac's stand-in for a context menu.
- **Mouse selections only.** Keyboard selections (Shift-arrows) never show
  the pill — the keyboard path is shortcuts and the Cmd-K palette.
- **Not supported:** superscript and subscript (not standard Markdown, so
  they would not round-trip, and unreadable at 10 px). Footnotes are parked.

### Formatting rules

- **Paragraph formats always apply to the whole paragraph** containing the
  selection; they never split a paragraph or insert line breaks. Selecting
  two words and choosing H2 makes the whole paragraph an H2 (Cmd-Z undoes).
- A selection spanning several paragraphs formats each one (three lines →
  three list items).
- Inline formats crossing a paragraph break are applied within each
  paragraph separately (Markdown emphasis cannot span blocks).
- Toggling: if all of the selection already has the format, the button
  removes it; if only part does, it applies to all.

### Keyboard path (shortcuts; everything is also in Cmd-K)

| Format | Keys | Paragraph | Keys |
|---|---|---|---|
| Bold | Cmd-B | Heading 1–6 | Cmd-Opt-1 … 6 |
| Italic | Cmd-I | Normal paragraph | Cmd-Opt-0 |
| Strikethrough | Cmd-Shift-X | Bulleted list | Cmd-Shift-8 |
| Code | Cmd-E | Numbered list | Cmd-Shift-7 |
| Link… | Cmd-L | Task list | Cmd-Shift-9 |
| Note | Cmd-Opt-M | Quote | Cmd-Shift-' |

Modeled on Google Docs where possible. Cmd-K stays the palette, so Link is
Cmd-L; Cmd-E is Code, so Export as Markdown has no shortcut (it is rare and
lives in the drawer and palette). Every shortcut works on the Mac Plus
keyboard (Command and Option, no Control needed).

### Notes

Notes to self, stored as HTML comments: `<!-- note: … -->` (hidden by
other Markdown viewers, visible in plain-text editors). Choosing Note
inserts one right after the selection.

- **Closed:** text hidden; an 8×8 speech-bubble mark sits in the right
  margin beside the line.
- **Open:** click the mark, or put the cursor on that line. The note opens
  inline below the line in a dotted-border box set in the 9 px UI font —
  border and typeface separate it from the prose without gray. The mark
  fills black while open.
- Notes never count toward the word count.

### Tables (0.07)

Simple tables only, the way Bear keeps them: a header row, the `---`
delimiter row and body rows, each a line starting with `|`. GitHub,
Obsidian, iA Writer and Bear all read the same file.
- **On the page:** rows set in Monaco at the body size, so padded columns
  line up as typed; the bars draw dimmed so the words read first. Nothing
  in a cell is styled (`**x**` shows as typed), and smart quotes and
  dashes stay out of rows, so the delimiter survives. A long row wraps;
  no column alignment, merged cells or cell styling (deviation from GFM's
  rendered tables, by choice: the page shows the source).
- **Insert Table** (Cmd-K): two columns, the delimiter and one empty row,
  on lines of their own with blank lines around; the first header is
  selected to type over.
- **Keys:** Tab selects the next cell (skipping the delimiter row; past
  the last cell, a new row); Shift-Tab the one before. Return below the
  delimiter adds an empty row; Return on an empty row ends the table.
  Return on the header, on the delimiter or before a row's first bar is a
  plain Return, and a `|` typed into a fresh empty row replaces it, so
  typing a table by hand works as before.

### Images

The app never loads or decodes images (no practical PNG/JPEG decoding on a
68000; color photos don't survive 1-bit anyway).

- An image line shows as a two-line dotted placeholder: picture glyph, alt
  text, filename. On the cursor line the raw `![alt](path)` shows instead.
- Image lines are saved byte-for-byte, so images added on a modern machine
  survive. **Built (217):** an image alone on its line (not in a list,
  quote or code) is one layout line twice the body's height: a dotted box,
  a small picture glyph, the alt text in bold ("Image" if none) and the
  file in Monaco 9. The cursor in the paragraph (or Cmd-M) shows the
  Markdown. An image inside a sentence stays text. **Insert Image**
  (Cmd-K, 0.07): the Mac's Open dialog, beside the document; the link is
  written as a relative path ("../" and folders as needed, %20 for
  spaces) on its own line, the description selected to type over. A
  picture on another disk can't be linked (said in the strip).
- **Links whose target is an image or any non-Markdown file** render as
  links; their pill offers Copy Path instead of Open.
- The Library and the project blade show non-Markdown files (images, PDFs)
  dimmed with a generic icon: visible so nothing seems missing, not
  openable. Renaming or trashing them stays in the Finder.

### Links

Built in 114 (display only): `[text](url)` shows its text underlined;
`[`, `](url)` hide like other markers and show while the caret is in the
paragraph. Built in 116: **Cmd-click** a link (or Cmd-K, Follow Link with
the caret in it) to open a document it names by a relative path from this
document's folder, as standard Markdown writes it: `Outline.md`,
`Chapters/Chapter%201.md`, `../Book.md`; `#section` parts are ignored for
now. A plain click still only places the caret. **A web link opens a card**
(About's family): the address written out (Monaco 9) and as a QR code
made on the Mac (qr.c: byte mode, level M, versions 1-10, up to 213
characters; longer, the card says so and shows the address alone); any
key or click returns to the line. Robert chose this over FrogFind (Nov
29, the one-pager "Web links on an old Mac"): it works on System 6 with no
network and keeps the page in view. About and Help encode the Issues
address the same way, so every code in the app comes from one encoder.
Back (Cmd-[) returns along followed links. The Book title page links to its
Outline, Chapter 1 and the three Notes. **Links follow renames (0.07,
built 215):** renaming a document or folder in the Library rewrites the
links to it in every document of that writing (the open one through the
editor, one Undo; the others on disk, nothing else in them touched, and
their History notes "Links updated after a rename"). A name that follows
its first line changes at every pause while a title is typed, so those
renames are gathered and the links rewritten once, when the writer
leaves the document (another document, a link, History, Quit). Links
from outside the writing aren't searched. The rest of this section waits. Every
template carries one "How To Write Great <Kind>" link to a free
resource (Purdue OWL, Wikipedia, Fountain).

- Targets: any document, or any section of any document, **in the same
  project** — written as standard relative links
  (`[the letter](Day%20Two.md#the-letter)`) so they work in GitHub,
  Obsidian, iA Writer. No `[[wiki-links]]`.
- **Creating:** Link (pill or Cmd-L) opens the drawer in **Link to…** mode
  over the project: clicking a document's name links to the document; its
  › opens its sections (plus "Whole document"). Esc cancels. One navigator
  for moving around and for linking.
- **Appearance:** dotted underline (H4 uses a solid underline).
- **Following:** clicking a link places the cursor in it and shows the
  link pill: Open · Edit Link · Remove Link. Web addresses offer Copy
  instead of Open (no browser).
- **Renames:** renaming in the Library rewrites links to that document
  across the project. A link broken by a rename made elsewhere shows a
  small "missing" mark.

### Session timer

The footer shows how long the current writing session has run (from document
open), e.g. `5:45`. It can be turned off in the drawer's Settings.

Naming: **Focus Timer** is the countdown you set; the **session clock** is
the always-counting-up time. One term each, used everywhere.

**Real-time updates, cheaply:** the footer is only visible while the user is
paused, so nothing is redrawn while typing. While visible, the idle branch
of the event loop compares `TickCount() / 60` with the last second drawn and,
when it changes, erases and redraws only the timer's own small rectangle
(~30×10 px) with `EraseRect` + `DrawString`. `WaitNextEvent`'s sleep is
capped at 30 ticks while the footer shows so the clock never lags more than
half a second. Cost: one tiny redraw per second.

**Focus (drawer → Focus ›, top level; also Cmd-K):** a goal for this
sitting, in minutes or in new words (built in 104-106).
- Presets: 10 · 15 · 25 · 45 · 60 minutes, 250 · 500 · 1,000 new words, and
  Custom… (Robert renamed it from Other…, Nov 29; a small dialog; it offers the last number used, kept across
  launches). Stop This Goal
  ends one early. The drawer row shows the goal set ("25 min").
- **In progress (0.06):** the goal sits **centred** in the footer, apart
  from the count and clock at the left: "312 of 500 new words"; a minutes
  goal **counts down** in minutes and seconds, "0:42 left" (build 150). A **dotted line** just above the footer fills solid as it goes
  (minutes fill smoothly, words by the word). **While a goal is set the
  footer stays up** (build 152), even while typing, so the countdown is in
  view; word numbers in it refresh at half-second pauses (a long page is
  never counted on every key), the countdown every second. New words are what this sitting added, across documents opened
  since the goal was set.
- A goal starts with the first typed character after it is set, like the
  session clock (build 122): setting it and settling in costs nothing.
- **Met (0.06), the moment it's met** (build 150; first built "at the next
  pause", which felt late): the footer comes up and stays through the roll
  even while typing, a small bell rings, the centred goal **rolls up** (a pixel at a time) to
  "Congratulations, you met your goal" (4 s), then "Goal met: 500 new
  words" (4 s); then the goal clears and the footer is quiet again. A **celebration**
  plays in a 96-pixel square (below).
- The session clock itself is turned on or off in Settings. (Earlier idea,
  not built: the clock counting down instead of up.)

### Celebrations

Built for 0.06 (`src/celebrate.c`; how to add one is at the top of it).
- A **96 x 96 square** with a 3-px shadow, bottom right above the footer;
  top right only if the bottom would cover the line being typed. About 2-3
  s, the last frame held 3 s, then the page underneath comes back. Words
  in plain Geneva 9: the picture leads. Typing is never blocked: each frame is drawn
  between keystrokes from the idle loop, off-screen, and copied in one
  step; the bell plays in the background (an original 0.7 s bell,
  `snd ` 128).
- **Variety:** the animations are one table; goals deal from a shuffled
  deck of the goal animations (no repeat until all have played; the deck
  is kept between launches), milestones from their own deck. **Built (17):**
  Paper out of the typewriter, Fireworks, Confetti of pages, Carriage
  return, Typebars strike DONE, Paper airplane, Lighthouse, Pages become a
  book, Quill flourish, Ink stars, Constellation, Crumpled-paper shot,
  Rocket, Paper crane, Ribbon banner, Summit flag, Snow globe. All take
  part for goals; Fireworks, Lighthouse, Constellation, Rocket, Ribbon
  banner and Summit flag also for milestones. (Not chosen: hourglass, tea
  break, falling leaves, balloons, letter dominoes, sunrise.)
- **The words** never give the goal's number (a goal can be any size; the
  footer says it): six short pairs in rotation, such as "You did it! /
  Goal reached." and "Bravo! / Goal met.", 13 characters a line at most so
  they fit inside the ribbon banner. Milestones name the milestone.
- **No hitch:** nothing is read from disk at the moment a goal is met. The
  decks and the setting are read at launch and written at the next pause;
  the bell is made ready at launch. **The bell rings through the Sound
  Driver** (.Sound, free-form, asynchronous), as the compact Macs' ROM
  plays sound, at the driver's own 22254 Hz (snd 128, 11127 Hz, doubled
  and smoothed once at launch). The app never opens a Sound Manager
  channel: its background play was silent under emulation, its plain
  play stops everything for 0.7 s, and two routes at once crashed.
- **Settings › Celebrations** (a checkbox): off is Quiet: no bell, no
  square; the footer still says the goal was met.
- **Celebration Gallery** (Cmd-K), test builds only, behind
  `kCelebrationGallery` in celebrate.h: plays each animation on demand,
  and opens again on the same row after each, until Esc.
  Off for release (ROADMAP: release readiness).

### Stats for Writers

Built for 0.06 (`src/stats.c`; how to add a milestone is at the top of
it), under the principle "how we respect the people who write with it".
- **Drawer row** "Stats for Writers ›" after History, with a dot (left of
  the ›) when a milestone is new; opening the blade clears it. Also Cmd-K.
- **The blade:** any new milestone's note first (the 1,000-word thank-you
  and request for feedback), then three sections, each heading in bold
  black after a blank line (no rules: nothing should read as part of the
  section above). *All writing*: new words, time writing, days written
  on, documents made, goals met, cuts kept, most words in a sitting,
  longest sitting. *Milestones reached*: each, with the day, new ones
  bold. *Your writings*: each writing's name, then its words and time on
  an indented line under it ("132 words • 15 min"). Approved for the MVP
  from the month-in comp; v.next moves it to the companion window.
- **Counting:** totals that only grow, kept in the preferences; each
  writing's own in an invisible "Writing Stats" file in its folder (it
  travels with it). Written at most every two minutes at a pause, when
  another document opens, and at quit, so a floppy isn't written on every
  pause. Days are counted, never as a streak. **Pasted words don't
  count** (build 146): they were already credited when first typed, so
  copying from one document to another isn't double credit. Focus goals
  still count the page. Revisit if writers ask (on a modern build, pastes
  from the web or an AI would be a separate question).
- **Milestones:** 1,000 / 10,000 / 50,000 / 100,000 / 250,000 words; 10 /
  50 / 100 / 500 hours; written on 7 / 30 / 100 / 365 days; first, 10th,
  50th document; first / 10 / 50 / 100 goals met; first cut, 100 cuts;
  1,000 words in one sitting; a year of writing here; first footnote.
  Each plays a milestone celebration at the next pause. Next: per-writing
  milestones (a story, novella, novel length reached; every TK filled; a
  Book with all its chapters started).



### Save state

A 6 px dot at the footer's bottom right replaces any save text:

| State | Dot | When |
|---|---|---|
| Unsaved changes | empty ring | after any edit not yet journaled |
| Saving | dithered (50% checkerboard) | drawn just before the write starts |
| Saved | solid | drawn once the write completes |

No progress bar: each save is one blocking `FSWrite`, so the screen cannot
redraw mid-write and a bar would only flash. The dithered dot is an honest
"saving" signal and stays visible during slower full `.md` rewrites.

### Drawer blades

| Blade (row label) | Blade title | Contents |
|---|---|---|
| `<Project name> ›` | the project's name | Project documents (Outline pinned first) and folders › |
| `Sections ›` | Sections | Headings of the current document, indented by level |
| `Links ›` | Links | Links in this document (target, ⚠ if broken, web links marked) and **Linking here** — backlinks from other project documents. Clicking goes there; editing/removing stays in the link pill |
| `Focus ›` | Focus | 10 · 15 · 25 · 45 · 60 min, 250 · 500 · 1,000 new words, Custom…, Stop This Goal |
| `Find…` | (no blade) | Opens the find bar (see Find & Replace), Cmd-F |
| `History ›` | History | One timeline of versions (see below) |
| `Export ›` | Export | **Built (219):** A copy of this document as: Plain Text… · Markdown… · Rich Text (RTF)… · Fountain… (Scripts) · The whole writing as: One Markdown File… (Cuts left out). Each opens the Mac's Save dialog beside the Library, the name filled in. Print and Template wait. |
| `Settings ›` | Settings | App preferences: Session clock on/off, Word count on/off |

**History** is a single timeline per document. Every autosave checkpoint is
a version, stamped with date and time by the system. `+ Mark this version…`
lets the writer name the current one: an inline field appears at the top of
the blade, prefilled with the next "Draft N" and selected, so typing replaces
it — Return marks, Esc cancels (nothing is marked). The name is stored as
the checkpoint's label in the journal (STORAGE.md). Marked versions show
bold with ◆ beside their time.
Restoring a version never deletes anything newer. Built so far (105): the
blade lists one version per sitting (the last checkpoint before a pause of
ten minutes or more), every named moment, and the latest, up to 60;
picking one rebuilds it from the journal and opens it as a new document
beside this one, "Name (Nov 27 16.24)". **Viewing in place (0.06):**
picking a version now shows it in place, read only; the copy is Cmd-K ›
Open Version as a Copy. The strip turns black: "Viewing Nov 27 16:24
(3 of 12)" and the keys; a Find row sits below it (no Replace); outside
the text column the page is dimmed with the blades' dither, two dotted
lines at each edge of the column (composed into each line off-screen, so
scrolling never redraws them on their own); a 3-px bar in the left margin
marks each paragraph that differs from the live text. No word count,
clock or save dot, and no formatting pill (it's read only). **Cmd-<** older, **Cmd->**
newer (Cmd-[ and Cmd-] stay free; Cmd-+/- are text size). The mouse
selects and **Cmd-C** copies, so text can be carried back; any key that
would edit, or **Esc**, returns to now with the cursor, scroll and Undo
as they were. The blade's first row, **Find in Versions…**, opens the
latest with Find ready, and the search follows you from version to
version. Saving, autosave and History checkpoints never run on a viewed
version (each ends the view or waits). Not yet built: `+ Mark this
version…`. (Parallel, separately
editable drafts — the Ellipsus "connected drafts" idea — are in the parking
lot.)

### One document at a time

The app keeps exactly one document open — a deliberate focus choice (it also
keeps the whole 1 MB partition available to one text buffer and its undo).

- **No Close command.** Opening another file from the Library autosaves the
  current one and switches; nothing ever asks "Save changes?".
- **Quit (Cmd-Q)** saves and exits.
- **On launch** the app reopens the last document at the caret where you
  left off; with no previous document it opens a blank page in the writing view (Cmd-O opens the Library).

### Naming documents

No naming step before writing. A new document (Cmd-N, or a template in the
Library) is named automatically from its first line:

- Markdown markers are stripped (`# The Keeper's Log` → `The Keeper's Log`),
  the name is cut at a word boundary to fit HFS's 31-character limit with
  `.md` (≤ 28 characters), and `:` (illegal in HFS) becomes `-`.
- A clash gets a number: `Day Two 2.md`.
- The name follows the first line until the writer renames the document in
  the Library; after a manual rename it stays fixed.
- Cmd-N inside a project creates the document in that project.
- A new project starts as "Untitled Project" with its name field already
  selected for typing, as in the Finder.

### Library (Cmd-O, drawer → Library…)

Full-screen browser that replaces the classic Open dialog and handles both
new and open. Three shelves of 32×32 1-bit icons, top to bottom: Recent,
My Writings, Templates (flipped in 113: returning work first; the Product
Guide's Templates section and Cmd-K > New Article... reach every
template). Numbered below in their original order:

1. **Templates** — ordinary `.md` files in a Templates folder (users can
   add their own). Default set (0.05 alpha), shelved alphabetically so all
   six show without scrolling: Article, Book Project (a folder template:
   Outline, Chapters/Chapter 1, Notes/People & Characters, Places,
   Research), Essay, Journal, Script (Fountain, saved as `.md`), Short
   Story. The set is written when the Templates folder holds none (an
   emptied folder gets it back; the empty Blank.md of earlier builds is
   replaced). `Open` on a document template makes a new untitled document
   from it; on a folder template it copies the folder into My Writings as
   a new writing ("Book Project 2" if taken) and shows it open. Templates
   themselves are never changed (edit them in the Finder — a power-user
   feature). Each opens with a `#` name that reads well if kept ("Untitled
   Story"), short labelled prompts, a rule, then "Start here."
2. **My Writings** (A2, build 111; 114: Templates, not Recent, tucks
   away; newest writings first, so a rename doesn't move one): inside a
   writing, Templates tucks away (a classic zoom outline) and this shelf
   takes two lines of six tiles,
   scrolled a line at a time with a 2-px hairline at the right; at the
   top it's one line and Recent shows. The New tile follows the folder:
   "New Chapter" in a folder named Chapters (any plain English plural),
   starting "# Chapter 4" (one past the highest) or "# Untitled Chapter".
   **My Writings** — every writing is a folder, so a piece can grow from
   one document into a project without a choice up front. On disk, a
   "Writings" folder (next to the app, unless moved: Settings › Move
   Library…) holds two peers, `My Writings` and `Templates`, plus the
   invisible prefs; the shelf is read with HFS catalog calls
   (`PBGetCatInfo`). The first tile is **New**, a folder with a + in it
   (the whole app is about writing, so just "New"): a blank page opens at once, and nothing exists on disk
   until it is named. Its first save (Cmd-S, whose dialog suggests a free
   name; or the quiet first-line naming on a pause) makes the folder and
   its first document, one name for both; while the writing is app-named,
   the folder follows the first line with its document. Inside a writing
   the row label is a breadcrumb (`MY WRITINGS › THE KEEPER'S LOG`); the
   shelf starts with an up tile, then **New Document** (a page with a +)
   and, one level down only, **New Folder** (a folder with a +). One level
   of folders inside a writing, as planned. A template on the Templates
   shelf opens the same way (a new writing at the top, a new document
   inside a writing). Cmd-N opens the Library with New picked
   (Return starts it). A loose document found in My Writings at launch
   (dropped in from the Finder) is wrapped in a folder of its own name, its
   journal moving with it.
   **Icons (build 125).** A writing's tile shows what it is, not that it
   is a folder: Article (a newspaper), Book (a hardback cover), Essay (a
   page with a pen nib), Journal (a notebook with an elastic band), Script
   (a punched page with brads), Short Story (a scroll), and the Manuscript
   (a clipped stack of pages) for every other writing. The Templates shelf
   shows the same icons, so it teaches them; New is a blank manuscript
   with a +. Folders inside a writing stay folders and documents stay
   pages. A writing made from a template remembers which in an invisible
   "Writing Kind" file in its folder (the template's name), so the icon
   survives renames, Duplicate and backups; writings from before 125 show
   the Manuscript. 1-bit, up to 38 wide, the folder's height.
3. **Recent** — recently opened files. A document inside a writing shows
   the writing's name on a second line, in italic ("Outline" / "To Have
   And..."), so two books' Outlines tell apart; a writing's title page
   doesn't (its name is the writing's), nor does a document on its own.
   A writing's main document (its title page, or its only document)
   shows the writing's icon in Recent, so it looks the same on both
   shelves (build 127); other documents keep the page icon.
   The picked tile's whole path shows in Recent's header line, beside
   RECENT: "To Have And To Have Not > Notes > Places" (build 124).

**Clicks.** Documents and folders work as in the Finder: one click
selects, a double-click (or Return) opens — a folder in the Library, a
document for writing. The + tiles and the up tile are buttons, as in the
Finder's and Standard File's controls: one click does it. Their symbols are
plain 1-pixel strokes about twice the label's height.

**Names** are at most 26 characters everywhere (the journal's name,
`<name>.hist`, must fit HFS's 31, and a writing's folder and document
share a name): names the app makes are cut at the last whole word;
Rename stops at 26.

**Action bar.** The
bar holds only what acts on a pick — Duplicate · Rename · Move to Trash,
greyed when they don't fit. Apart at the right, the
**Import…** pill copies (never moves) a Markdown file from anywhere into a
new writing of its own name, starts its history and opens it. Renaming a
folder renames only the folder; renaming a document renames it and its
history.

**Writing structure (max three levels):**

| Level | Can contain |
|---|---|
| My Writings (top level) | Writings (folders) |
| Writing | Documents and folders |
| Folder inside a writing | Documents only |

- The `New Folder` tile appears only inside a writing (one level); the
  drawer's writing blade ends with `New Document`.
- Tile names wrap at word breaks onto two lines under the icon, ending in
  "…" if longer; the picked tile shows its whole name on up to three lines,
  inside its own column (never over its neighbours).
- Renaming in place: the field grows to fit the name (over its
  neighbours, as in the Finder) and scrolls if the name is wider still.
- A document named "Outline" is pinned first in its writing.
- Deeper folders created in the Finder are still shown (files never seem to
  vanish), but the app never creates them. This is a documented power-user
  feature: "Want folders of folders? Make them in the Finder."

**Move Library…** (Settings): the classic Save dialog picks the folder (and
name) the whole library moves into. On the same disk it is one catalog move;
onto another disk everything is copied, Recent follows the copies, and the
original goes to the Trash. Where it went is kept in "Mac MD Write Library"
in the Preferences folder (System Folder on System 6). Documents, journals,
templates and prefs always move together.

**Back Up Library…** (Settings) copies, never moves, the whole library into
a folder you pick on any disk, named by date ("Writings 2026-11-26"): a
snapshot, and a way back if a disk or the Mac fails. The open document is
saved first; the library goes on where it is; a failed copy is removed.

**Settings blade** groups, under grey headings: **App** (Font, Size, Word
count, Session clock), **Library** (Move Library…, Back Up Library…),
**This document** (Show Markdown, Cmd-M).

**Export** on a project writes one combined `.md` (documents in project
order) — the way to assemble a manuscript. A destructive Merge command is
deliberately on hold; combining is covered by this export.

`Other location…` falls back to the classic Standard File dialog for files
elsewhere on disk. Return opens, Esc returns to writing.

## 5. Text engine

Custom gap buffer (not TextEdit, which caps at 32 KB). Budget ~384 KB text
buffer within the 1 MB partition, plus undo stack and fonts (<100 KB).

## 6. Saving

See [STORAGE.md](STORAGE.md). Summary:

- Autosave fires on every **3 s pause** (the footer shows the open ring at
  2 s, then the save), and every **3 min** during nonstop typing. It only
  appends the changes to the journal, so it stays cheap on a floppy. (Builds
  3-39 also waited for 250 weighted characters; that made the dot's timing
  look random, so it was dropped.)
- Always save on quit, close, draft switch, suspend, and Cmd+S.
- Save state shown only by the footer's three-state dot (see §4, Save state) — no "Saved" toast.

## Parking lot

Ideas kept for later, deliberately not built yet:

- **A document-level UX element.** The top strip's right side once held a
  "Draft 2 ▾" pill. It was repurposed (drafts → History blade), but that
  slot is reserved should we find a genuine need for a control that belongs
  to the document as a whole.
- **Merge documents.** On hold; Export project (one combined file) covers
  the main need.
- **Writing support: spell-check and grammar.** Future consideration. A
  spell-checker is feasible on 4 MB if the word list is compressed
  (a common-words dictionary of a few hundred KB, checked on pause, never
  while typing, and shown quietly — e.g. a dotted underline). Grammar
  checking is much heavier and likely out of reach on a 68000.
- **Footnotes** (`[^1]`): built (Insert Footnote, Jump to Footnote). Shown
  as "[1]" with only the `^` hidden, away from the caret like other
  markers (build 129); the note "[^1]: ..." shows as "[1]: ...". No
  superscript: it wouldn't round-trip and is unreadable at 10 px.
- **1-bit image previews:** a dithered thumbnail instead of the placeholder.
- **Insert Image command** (v1 only shows images that are already linked).
- **Focus Timer celebration animation.** To be designed (see to-do list).
- **Parallel drafts** (Ellipsus-style connected drafts you can switch
  between and edit separately). Replaced for now by marked versions in a
  single History timeline.
- **Intent-aware help in the palette (future version).** A tiny local model
  that maps what the writer types ("make text bigger", "count words") to
  the right command — action-oriented help, not a conversation. On a 68000
  with 4 MB this means something small: a hand-built synonym/keyword table
  per command, possibly scored with a few-KB naive Bayes model, not a
  neural network. Version 1 ships the hand-coded synonym table; the
  command table's keywords field is the hook for anything smarter.

## Questions for beta users

Decisions made now that real-user feedback should confirm or overturn
(per "one way to do a thing": change the one way, never add a second).

- **Where does Quit live?** Currently in the drawer (Quit, Cmd-Q). The
  classic menu bar shows only the Apple menu (About, desk accessories), so
  Quit has exactly one mouse path. Ask: do long-time Mac users look for a
  File › Quit menu first?
- **Formatting shortcuts.** Modeled on Google Docs (Cmd-Opt-1…6 headings,
  Cmd-Shift-7/8/9 lists). Ask: do writers expect other conventions
  (e.g. iA Writer or Word)?
