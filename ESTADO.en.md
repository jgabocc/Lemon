# Lemon — where we are

**Version 0.1.2** · tagged on `main` · installer ready

> **This is the reference version.** `ESTADO.md` is the Spanish one and is kept
> in step with this file; if the two ever differ, this one wins. See §9.

This document says what Lemon is today, what it does, how it is built inside and
what is missing. It is not the specification —that is `Lemon.en.md`, which still
rules— nor the diary —that is `PROGRESS.md`. It is a photograph of the present.

---

## 1. What it is

A desktop search tool for Windows, Spotlight-style, that lives in the system
tray. `Alt + Space` opens it, it finds what is on the machine instantly, and it
acts on it.

Over time it picked up things that were not in the plan and that are now part of
what it is: running commands, a clipboard with memory, cropping the screen,
installing tools, and choosing where each thing opens.

**In numbers:** 54 test files with **631 tests** passing, 39 settings, 29
console commands, 622 pieces of text in two languages, and 48 interface cases
that drive the real window —one per mode, plus 3 that have to fail—.

---

## 2. What it does

### Search

- **By name**, as you type, ignoring case and accents.
- **By what files say inside**, in a separate full-text table. Can be turned off.
- **With wildcards**: `*.jpg`, `toll*.sql`, `D:\Projects\*.png`.
- **Ordered by what matters**: exact match first, then by the beginning, by
  word, and anywhere. Ties are broken by what you open most and what you opened
  recently.
- **With nothing typed**: favourites on top and, below, the last things you did.

### Act

Open, open somewhere else, go to the folder, copy the path, send to the recycle
bin, delete. With the file's details one click away: size, dates, what opens it,
a real thumbnail, and a waveform player for audio.

### Quick sums

Type `5*5` or `1200/800` and the answer comes up first. Enter copies it. What
was worked out is remembered and shows up when you open Lemon with nothing
typed.

Written by hand, with its own parser: `2024`, `v1.2.3` and `192.168.1.1` are
**never** mistaken for a sum.

### Commands

Type `>` —or `PWSLL:`, which still works— and whatever follows goes to
PowerShell, in a session that remembers: `$x = 5` and then `$x + 37` gives 42.
Output arrives live, coloured by stream, with real progress bars —PowerShell's
own and the ones `curl`, `git`, `winget`, `pip`, `npm` and `robocopy` draw with
text. Escape stops it.

### Installing tools

Type `install` —or `instalar`— and a catalogue of **38 development programs**
comes up —Git, VS Code, Docker, Node, Python, .NET, Java, Go, Rust, Terraform,
kubectl, DBeaver, Postman, PowerToys, Ollama…— grouped by what they are for.
Enter installs, with its progress bar.

Every identifier is checked one by one against the real catalogue.

### Where things open

Enter opens with whatever Windows says, **unless you said otherwise**.

**Ctrl + Enter** on the selected item opens the destination picker: the installed
apps, File Explorer and the browser. Enter opens it there; Ctrl + Enter opens it
there and keeps that destination for that kind of file.

The order is not alphabetical: your rule wins, then what you use for that kind of
file, then what you use in general. Opening `.psd` files three times with the
same program puts it on top without configuring anything.

Ctrl and a click mark several things and send them all to the same place.

### Lemon Clipboard

`Ctrl + Alt + V` opens the last fifteen things you copied. Arrows to move around,
**Enter pastes where you were** without having to go back yourself.

- **Pin** (`Ctrl+P`) takes one out of the queue: it does not fall off however
  much you copy over it, and it survives closing.
- **Edit** (`F2`) changes the text before pasting it.
- **Remove** (`Del`).
- A click pastes. There is no details panel there: each row is already its own
  detail. Long text shows in full on hover.

### LemonShot

`Ctrl + Alt + C` freezes the screen, you drag a rectangle and the shot is saved.
It goes to **both places**: to Lemon Clipboard, where it shows with its
thumbnail, and to the Windows clipboard so `Ctrl+V` pastes it anywhere.

### Messages

When Lemon has something to say, it appears with its usual animation, the bar
says one sentence in place of the box you type in, and a second later it leaves
with the same animation in reverse. No panel, no stealing focus.

**Lemon never sends system notifications. Ever.** A search tool that interrupts
what you are doing is exactly what we do not want.

### From the console

`lemon` is on the PATH and does everything the window does: `search`, `open`,
`fav`, `clip`, `index`, `run`, `config`, `doctor`… 25 commands, `--json` on all
of them, coherent exit codes.

```
lemon search "*.pdf" --json --limit 5
lemon clip list
lemon doctor
```

---

## 3. How it is built

### The pieces

```
   lemon.exe  ── the window, the tray, the three shortcuts
       │
       ├── lemon-indexador.exe   reads what files say inside
       ├── lemon-psbridge.exe    the PowerShell session (.NET 8)
       └── lemon.exe (cli/)      the command line, over a named pipe
```

**Anything that can take time runs in another process.** This is not a matter of
style: it is the rule that keeps the window from freezing. If the content reader
gets stuck on a two-gigabyte file, or the command bridge falls over, Lemon keeps
searching as if nothing happened.

The command line lives in its own folder (`cli\`) because the window and the
console are two different programs with the same name, and on Windows they cannot
sit together. What you type is `lemon`, which is what matters.

### The index

SQLite with write-ahead logging, in `%ProgramData%\Lemon`.

- **`entradas`**: files and folders together, with a column saying which is
  which. Together on purpose: a folder is what gives a file its path, so they are
  not two separable things.
- **`aplicaciones`**: separate, and filled on every start by asking Windows. They
  are ready from the first second, with the file index still empty.
- **`contenido`**: full text, without storing the original text. Storing it cost
  2.3 GB for 240 000 files.

It is filled by reading each disk's master file table and kept up to date with the
NTFS change journal, which persists: on start, Lemon works through what happened
while it was closed.

### What you see

One window with six modes: **searching**, **command preview**, **command
session**, **clipboard**, **destinations** and **notice**. They all share the same
bar, the same list, the same footer and the same animation. Adding a feature has
never meant adding a screen.

---

### The two languages

Lemon speaks English and Spanish, and **no text a person sees is written inside
the code**. The 499 there are live in `core/textos/en.txt` and `es.txt` with a
stable key, and are asked for by that key.

The key is an `enum` generated before compiling, not a string: getting it wrong is
a compile error. **If a language is missing a key, it does not compile.** Falling
back to the other one silently would leave half the window in each, and that is
not seen until a user sees it. There is also a test that walks the code and fails
if anyone writes a loose sentence again.

The language comes from Windows, is changed in the settings and applies at once.

**The console does not change with it.** Command names, flag names and `--json`
keys are English and never change: a scheduled task or a CI pipeline cannot stop
working because the machine it runs on has another language set. The long-standing
Spanish names —`buscar`, `abrir`, `instalar`, `--limite`— still work as permanent
aliases.

**Language and country are different things.** The first belongs to whoever is
looking; the second to where they are. You can have Lemon in English while living
in Spain, and then «1.284.617 elementos» is still written the way it is written
here. Numbers, sizes and dates come from the system's conventions; plurals come
from a rule.

### Searching in other writing systems

Ignoring case and accents already worked for Spanish and English. Beyond that:

- **Turkish.** The folding is Unicode's, not the country's. Under the Turkish
  rule «I» lowercases to «ı» and the same search would give one result in
  Istanbul and another in Madrid.
- **German.** «Straße» and «Strasse» are the same street and are found alike.
- **Chinese, Japanese and Korean.** No segmentation, on purpose: of the four
  levels of result ordering, the «by word» one does not apply where there are no
  spaces. The other three do. What is done, because it is free, is to count a
  change of script as a boundary.
- **Right to left.** The window is not mirrored yet, but nothing pins alignment
  to the left nor cuts text by counting positions.

---

## 4. Performance

All of this was measured on a real machine, before and after. Every one was a
fault you could feel while using it.

| | before | after |
|---|---|---|
| Search with content, per keystroke | 2 527 ms | **65 ms** |
| 80 lookups by path | 10 069 ms | ~1 ms |
| 20 icons with an empty cache | seconds | **2 ms** |
| Receiving 20 000 lines from a command | ~4 h | **539 ms** |
| Lemon idle while indexing | a whole core | **0 %** |
| Write-ahead log | 495 MB | **64 MB** |
| Index size | 2 330 MB | 383 MB |
| Searching "e" with 660 766 items | 28 ms | **20 ms** |
| Noticing that a file changed inside | never | **half a minute** |
| Picking a destination with 2 000 programs | 60 ms | **19 ms** |

### The first run, and every other one

The first run has to walk whole disks and that takes minutes. It used to say
nothing: a bar to type in and nothing coming back. Now the whole panel says it,
with a bar that moves while the disk is read —with no total, because nobody knows
how many files there are until they have been counted— and with the count so far.

**And meanwhile there is no searching.** Searching half a list does not answer
less, it answers **wrongly**: what has not been read yet is not there, and an
incomplete answer that does not announce itself as incomplete is worse than no
answer. The cut lives in the window and not only in the searcher, because the list
refreshes itself for many reasons —the clipboard watcher sees a file move, a macro
just moved a hundred— and any of them would leave half a list under the notice.

It ends **when the names are all in**, not when the whole scan finishes: sizes and
dates come later and search does not need them. Along the way, while preparing the
searcher is no longer rebuilt every twenty seconds to feed a list nobody looks at.

**The second run never shows this.** The index is already there, there is nothing
to scan and search works from the first instant: measured over a million entries
freshly opened from the file, **the first search costs the same as the tenth**
—there is no hidden work on the first keystroke— and something matching few comes
back in under a millisecond.

### And what phase R measured, with the benchmark as its instrument

The ones above were fixed by looking at what showed. Phase R did the opposite:
first a benchmark that measures per engine —time, CPU and memory, median and
worst, never the mean— and after that **nothing was touched without measuring
before and after**. Whatever did not improve was reverted, and it is written down
in `PROGRESS.en.md` along with what it cost to find out.

| | before | now | |
|---|---|---|---|
| Searching `garita` over 700 000 | 14.64 ms | **3.14 ms** | −79 % |
| Searching `*.jpg` over 700 000 | 8.85 ms | **1.50 ms** | −83 % |
| Searching `e` over 700 000 | 23.79 ms | **19.75 ms** | −17 % |
| Batch insert of 100 000 | 771.51 ms | **623.07 ms** | −19 % |
| Size per million entries | 281.50 MB | **267.97 MB** | −5 % |
| The first PowerShell command | ~553 ms | **~3 ms** | paid while typing |

**How each one was done, in a line:**

- **Search goes by drawers.** One drawer per three-letter run, holding the names
  that carry it **anywhere inside** —not just at the start: Lemon searches
  within—. Typing three letters or more no longer walks the 14.5 MB of names. It
  costs 42 MB of memory. Wildcards use the same drawer: `*.exe` carries `.exe`,
  and that drawer is the executables, not the disk.
- **And nothing is built that nobody will see.** One letter matches three files
  out of four and forty are shown. Whatever cannot make the cut is discarded with
  a cheap ceiling, without measuring its path. **It is still counted**: the footer
  says how many there are, not how many fit.
- **Pattern scanning left the window's thread.** It was not made faster —it costs
  one millisecond per pattern per megabyte, measured—: it was moved. The window
  ticked 37 times while scanning 4 MB with 36 patterns.
- **An index nobody queried was dropped**, the one on `extension`.
- **The command session is broken in while you type.** What you paid on Enter was
  never running the command —that is 2.83 ms— it was breaking the session in. The
  moment the `>` prefix appears the intent is known, and there are seconds to
  spare before Enter. Anyone who never types commands never starts the bridge and
  never pays its 68 MB.

**What stays open, said plainly.** With **a single letter** there is no
three-letter run and so no drawer: `e` still walks the whole block and still grows
with the disk. Measured at two sizes, it would reach the 30 ms limit somewhere
past a million entries. It is first on the list for whenever this is revisited.

**What each one was**, because the pattern repeats:

- **`entradas` had no index by path.** Every content result walked all 653 957
  rows, eighty times per keystroke. Fixed by indexing a *number* derived from the
  path instead of the text, so as not to blow past the size the specification
  allows.
- **Icons were asked of Windows on the window's thread.** A Store one takes
  hundreds of milliseconds. They are asked for elsewhere now and the row is
  painted when they arrive.
- **The whole scan was one transaction.** It held the lock for fifteen minutes
  and the log grew without being able to consolidate. It now commits every
  20 000 rows, and what is already saved can be searched without waiting.
- **The watcher was watching itself write the index.** A whole core spent
  discarding its own writes.
- **Measuring the text of every new line redid all the previous ones.** Quadratic
  cost: two million measurements for two thousand lines.

None of them was found by reading the code. They all came out of measuring.

### Yours and derived

There are two files, not one.

`index.db` is a **copy of what is on the disks**. Rebuilding it costs a quarter
of an hour of machine time and none of a person's, so uninstalling takes it away.
It also holds the icon cache, the text read from files, recent activity and the
queue of what needs rereading.

`tuyo.db` is **what you did by hand**: favourites, aliases, what opens each thing,
which folders you leave out, how much you use each file and what you pin in the
clipboard. It is derived from nothing and there is no way to work it out again, so
it **survives rebuilding the index and uninstalling**.

They are attached to the same connection (`ATTACH ... AS tuyo`) and not kept in two
separate databases: an operation touching both is still a single transaction.

### Files that change

The watcher sees the change and **notes the path**; it does not open the file. The
content reader —another process— takes what is noted before anything else when its
turn comes, half a minute later. Deleting takes the text with it; renaming moves it
without rereading anything.

Noting ten thousand changed files costs 243 ms. Finding out by going over the whole
index would cost 126 ms with 100 000 items and about 800 with this machine's
660 766 —and growing— every time.

---

## 5. What is not up for negotiation

Rules that have held throughout, and that explain several decisions that would
otherwise look odd.

1. **The Windows folder stays out of the index.** And Lemon's own. It is the only
   factory exclusion, and it can be removed like any other.
2. **Nothing touches the system on its own.** Starting with Windows and the
   right-click menu entry are **off by default** and only write to the user's part
   of the registry.
3. **What takes time runs in another process.** Always.
4. **No system notifications.** Lemon speaks in the footer of its own window, and
   if it is not in front of you, it says nothing.
5. **The user never reads jargon.** SQLite is never named, nor the change journal,
   nor FTS. It says «up to date · 1 284 617 items».
6. **What a password manager marks as reserved never enters the clipboard.** Ever.
7. **The clipboard is not written to disk.** Only what you pin by hand. Passwords
   go through there.
8. **Lemon does not talk to the internet.** Never on its own. The only thing that
   leaves the machine is the requests you write and fire yourself. No telemetry,
   no checking for a new version, no remote catalogues, no crash reports. It is
   checked with a proxy and it has to stay true.

About the eighth, which is the easiest to break by accident:

- **Web search with Enter is not an exception.** Lemon asks for nothing: it opens
  the browser, which is another program, with the address you fired.
- **The remote `install` catalogue —which is in "what comes next"— cannot ship
  with a factory address.** Whoever deploys it sets it; unconfigured there is
  none, and with none Lemon asks nobody.
- **Macros are the only foreseen exception**, and the user asks for it: requests
  they write, with the `net` permission and declared domains (`MACROS.md` §10).
- Today, **the code has not one line of network**: not a request, not a socket.
  The only thing that resembles one is the named pipe between `lemon` and the
  window, which never leaves the machine. A test watches over it, and
  `sin-internet.ps1` runs the whole suite with all outbound traffic blocked.

---

## 6. How it is built and tested

```powershell
.\build.ps1 -Config Release          # builds and publishes the bridge
.\run-tests.sh Release               # the 470 tests
.\build.ps1 -Config Release -Msi -Desktop   # the MSI, on the desktop
.\build.ps1 -Config Release -Wiki           # the wiki, in build\wiki
.\sin-internet.ps1                          # the suite, with no way out
lemon test                                  # the interface cases
```

**Installing asks for administrator**, and that is not a whim: reading a disk's
master file table and its change journal cannot be done without it.

Tests that touch real disks **are skipped** if you are not elevated, and they say
so. Tests that check text pin the language and the country: without that, what
they check would depend on how whoever runs them has their machine set up.


### The benchmark

`lemon bench` measures Lemon **per engine**, which is what lets you look at one
without the noise of the others: the index, search, content, patterns, the
generator, macros, databases, the bridge, the window and icons.

    lemon bench list                  # which engines there are
    lemon bench run busqueda          # one of them
    lemon bench run                   # all of them, leaving the report
    lemon bench compare               # the last two runs

For each thing it measures **time, CPU and memory**, with **median and worst
case, never the mean**, and saying how many samples each figure came from: a
number without that cannot be compared with next week's.

Before starting it looks at **how loaded the machine is** and marks the report if
it was busy. And it warms up before measuring, discarding the first passes: a
cold cache and a warm one are two different things, both matter, and mixed
together they say nothing.

The report is a single page that opens without internet, with the comparison
against the previous run —the only thing that turns a figure into information—
filterable by module, and with whatever is **close to its limit** at the top and
marked. The last twenty runs are kept.

The eight modules that need no window run **from the console**, which is where
they need to run: on a CI agent a regression is caught the day it lands.

**What the benchmark is not**: it optimises nothing. It is the instrument. The
baseline is in `PROGRESS.md`, module by module, with the four numbers to start
from.

### The window tests

`lemon test` opens a **separate** Lemon —its own data folder, its own pipe,
never yours— and sends it steps written in text files
(`pruebas/ui/*.lemontest`). Clicks and keys are injected into the widgets; the
system mouse is not moved, so you can keep using the machine while they run.
Elements are pointed at by name, never by position, and if a selector finds
nothing the case fails.

Clicks and keys are injected into the widgets, so you can keep using the machine
while they run. The test window **does** appear, though, and it appears where the
settings say: if that is on top of where you are working, one of your clicks
steals focus mid-case and the suite oscillates with nothing actually wrong. With
`LEMON_MONITOR=1` it comes up on the second monitor and leaves the first alone:

    $env:LEMON_MONITOR = "1"; lemon test run pruebas\ui

And five **performance and journey regression** cases, the ones that follow
what someone using Lemon actually does: type a long search and get an answer
within the ceiling, star a favourite from the details panel and give it a short
name, find it by that name, see it when opening with the hotkey, and walk the
six settings tabs checking that what you touch **stays saved**. The ceiling one
reads the number the searcher measured, not the case's own clock, and demands it
comes from a search that just happened with something typed: without that, a
case would go green reading the factory zero.

There is a case for each of the window's five modes, plus the settings panel,
and three more in `pruebas/ui-rotos` that **have to fail**: those are the ones
that check the tool does not stay quiet.

Each run leaves a one-page HTML report, with the failures at the top and open,
and screenshots of the step that failed and the one before it. The last twenty
runs are kept.

**What this does not cover, on purpose**: the opening animation and how smooth
it is, the global shortcut, the density per monitor, the Explorer right-click
menu and the installer. That is still checking by hand, and `VERIFY-WINDOWS.md`
has the exact steps.

### The wiki

`build.ps1 -Wiki` generates fourteen pages —seven per language— from the
documents in this repository, from the console's command catalogue and from the
`lemon-core` headers. The text still lives in Markdown and under version
control: nobody edits HTML by hand. It carries its own search, asks nothing of
any server and opens from a USB stick.

### The installer

Programs in `%ProgramFiles%\Lemon`, data in `%ProgramData%\Lemon`, `lemon` on the
machine's PATH and an entry in the start menu.

Uninstalling takes away **what Lemon derived** —the index, its log, the icon
cache, the command history— and leaves `tuyo.db` and your settings. If you
reinstall, your favourites are still there; and if you do not, you delete them
yourself whenever you want.

Updating over a previous installation **does not lose the index or the settings**.

---

## 7. Known faults

- **Opening the window while it scans can hang Lemon, and Windows kills it.**
  Found while installing the package on a real machine, on 22/08/2026:
  `lemon.exe` was launched with no flags —which opens the window— with the index
  due for a check, and eighty seconds later the event log said *"The program
  lemon.exe version 0.1.2.0 stopped interacting with Windows and was closed"*.
  Started in the tray (`--bandeja`, which is how the start-menu entry launches
  it) the same machine is fine: it responds, searches in 44-103 ms and holds up.
  The scan has run in its own thread since phase 5, so whatever blocks the
  message loop is something else and **has not been worked out**. `lemon test`
  cannot see this: it is Windows deciding a program is not answering, not a
  logic test. Lemon creates it, not the
  installer, so the installer does not know it exists. Windows tries to start a
  Lemon that is no longer there and fails silently.
- **The crop's help text** is centred across all monitors together, so it cannot
  be read on the main one.
- **The installer's text is in one language.** It is not that an MSI cannot carry
  several: Windows Installer does it with embedded language transforms. The
  problem is that **WiX 5 cannot generate them**: its `-culture` takes one culture
  per package, and the proposal to make it native is still open with no version
  assigned. A bilingual MSI would mean building one per language and stitching
  them together afterwards with an outside tool.
- **The package is not signed.** Windows will warn that the publisher is unknown.

---

## 8. What comes next

The two debts that were blocking everything else **are closed and measured**
(§3 and §4). Phases **T1** (automating the interface), **T2** (the test report)
and **W** (the wiki) are closed too: §6 says what they do and `PROGRESS.md` what
was measured.

### The order

    Phase 2 (macros) → B → C → D → D2 → F → G

**Macros go first** because the APIs phase depends on them and because their two
preconditions are now closed. **B** (index permissions), **C** (network drives)
and **D** (policy and deployment) depend on nothing and could run in parallel.

- **Phase 2 — Macros with Lua.** Documented in full in `MACROS.md`: a language
  for automating, in its own process, talking only to Lemon and with permissions
  declared per macro. Lua is already decided.
- **B — Index permissions.**
- **C — Network drives.**
- **D — Policy, logging and sensitive data.** Includes pattern blocking in the
  clipboard and the retention of the audit log.
- **D2 — Remote catalogue**: installing from a web address instead of the
  hand-written list.
- **F — APIs.** Adds `lemon.api.run` and `lemon.api.request` to macros, under a
  `net` permission with the list of domains declared.
- **G.**

### Loose, with no phase assigned

- **Voice.** Wake word first, because it is the hardest part and it is worth
  knowing early whether it holds up. Start by measuring three numbers: false
  positives per hour, idle cost, and how long it takes to wake.
- **Ordering the scan** so your folders come in first and not deep system paths.

---

## 9. The documents

**When two of them disagree, `Lemon.en.md` wins.** And if what it says is no
longer true, `Lemon.en.md` gets corrected: it is not demoted or archived. The
whole history is in `PROGRESS.md`, which **is never edited backwards**.

| | what it is | state |
|---|---|---|
| `Lemon.en.md` | The specification, and the reference version. Rules over everything else. | Up to date |
| `Lemon.md` | The same, in Spanish. Kept in step. | Up to date |
| `ESTADO.en.md` | This. The photograph of what Lemon is today, and the reference version. | Up to date |
| `ESTADO.md` | The same, in Spanish. Kept in step. | Up to date |
| `PROGRESS.en.md` | The diary: what was done in each phase, what was measured, what was decided and why. Never rewritten. | Up to date |
| `PROGRESS.md` | The same, in Spanish. Kept in step. | Up to date |
| `MACROS.en.md` | The specification for phase 2, which is next. **No code yet.** | Up to date |
| `MACROS.md` | The same, in Spanish. Kept in step. | Up to date |
| `VERIFY-WINDOWS.en.md` | What has to be checked by hand, with administrator rights. | Up to date |
| `VERIFY-WINDOWS.md` | The same, in Spanish. Kept in step. | Up to date |
| The wiki | Not a document: it is **generated** from the five above with `build.ps1 -Wiki`. Never edited. | Rebuilt on every build |

### Which language each one is in

**All five have an English version, and the English one is the reference.** The
Spanish one is kept in step with it; if they ever differ, the English wins.

| in English | in Spanish |
|---|---|
| `Lemon.en.md` | `Lemon.md` |
| `ESTADO.en.md` | `ESTADO.md` |
| `PROGRESS.en.md` | `PROGRESS.md` |
| `MACROS.en.md` | `MACROS.md` |
| `VERIFY-WINDOWS.en.md` | `VERIFY-WINDOWS.md` |

**This is not optional and admits no exceptions**: the wiki is generated from
these five and comes out in both languages. A document with no counterpart leaves
half the wiki empty in English, and that is not seen until somebody from outside
opens it. There is a test that compares page by page and fails if two say the
same thing.

And for the same reason, **every public `lemon-core` header carries its comment
in both languages**, behind a `// ── EN ──` line: the code reference page is
generated from there. If one is missing, it does not build.
