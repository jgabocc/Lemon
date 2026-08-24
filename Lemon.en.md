# Lemon — desktop search for Windows

Product and implementation specification. This document is the source of truth:
if something is not here, ask before inventing it.

> **This is the reference version.** `Lemon.md` is the Spanish one and is kept in
> step with this file; if the two ever differ, this one wins. See `ESTADO.en.md`
> §9.

**Required stack:** C++20 · Qt 6.6+ (Widgets) · SQLite · CMake · MSVC 2022 · Windows 10 21H2+

> **This document gets corrected, not archived.** When a later decision changes
> something here, what holds today is rewritten and one line says why it changed.
> The whole history is in `PROGRESS.md`, which is never edited backwards.

---

## 0. What Lemon is

A Spotlight-style search tool that lives **in the Windows system tray**. A global
shortcut summons it, it appears centred at the top of the active monitor, it
searches the whole disk instantly, and it closes when you click outside.

It does this:

1. **Search** apps, files and folders by name, by content and by wildcards.
2. **Act** on the result: open, open somewhere else, see details, go to the
   folder, delete.
3. **Run** PowerShell commands with the `>` prefix, with output live inside
   Lemon.
4. **Remember what you copy** —Lemon Clipboard, §2.7— and **crop the screen**
   —LemonShot, §2.8.
5. **Install tools** from a hand-written catalogue, by typing `install`.
6. **All of the above from the command line** too, with the `lemon` executable.

Points 4 and 5 were not in the original plan: they were added after phase 10 and
are now part of what Lemon is.

### Product rules that are not up for negotiation

These eight rule over anything else in this document. Five of them were born
after the first ten phases and explain decisions that would otherwise look odd.

1. **The Windows folder stays out of the index.** And Lemon's own. It is the only
   factory exclusion, and it can be removed like any other (§5).
2. **Nothing touches the system on its own.** Starting with Windows and the
   right-click menu entry are **off by default** and only write to the user's
   part of the registry. Nothing new turns itself on.
3. **What can take time runs in another process. Always.** Reading what files say
   inside and the command session are separate programs: if they get stuck or
   fall over, the window does not notice.
4. **No system notifications.** Lemon speaks in the footer of its own window, and
   if it is not in front of you, it says nothing. A search tool that interrupts
   what you are doing is exactly what we do not want.
5. **The user never sees technical jargon.** SQLite is never mentioned, nor the
   NTFS change journal, nor indexes, nor FTS. It says "up to date · 1 284 617
   items", "notice changes right away", "the index takes up".
6. **What a password manager marks as reserved never enters the clipboard.**
   Ever.
7. **The clipboard is not written to disk.** Only what is pinned by hand.
   Passwords go through there.
8. **Lemon does not talk to the internet.** Never on its own. The only thing
   that leaves the machine is the requests you write and fire yourself. No
   telemetry, no checking for a new version, no remote catalogues, no crash
   reports. It is checked with a proxy and it has to stay true.

**What rule 8 decides, so that nobody has to work it out:**

- **Web search with Enter is not an exception.** Lemon asks for nothing: it
  opens the browser, which is another program, with the address you fired. What
  leaves the machine is sent by the browser, with its rules and its history. It
  should not be counted as an exception, because it is not one.
- **The `install` catalogue pointing at a web address cannot ship with a factory
  address.** It is in "what comes next" (D2) and it stays there, but the address
  is set by the company deploying it: **unconfigured there is none**, and with
  none Lemon asks nobody. A factory catalogue would be phoning home under
  another name.
- **Macros are the only foreseen exception**, and it is one the user asks for:
  requests they write themselves, with the `net` permission declared in the
  macro and the list of domains declared. `MACROS.md` §10 develops it. Lemon
  still does not talk to the internet; the macro you wrote does, when you run
  it.
- **API requests are the same exception under another name** (phase F). A saved
  request is one **you wrote**: its address, its verb and its body were put there
  by you, and it leaves the machine when you fire it. There is no factory
  address, there is no catalogue, and Lemon asks nobody on its own account,
  before or after.

  From a macro it asks for the `net` permission with its list of domains, like
  any other way out. From the window or the console, a person fires it.

  **The rule is not deleted: it is amended here and says the same thing.** Lemon
  still does not talk to the internet; the requests you wrote do, when you fire
  them. If one day something in Lemon called an address nobody wrote, that would
  be breaking the rule, and this amendment does not allow it.
- **What does leave the machine, then:** nothing, other than the above. The
  PowerShell bridge runs commands you write, and if those commands download
  something, they are the ones downloading it.

And besides:

- Lemon **always installs with administrator rights**. There is no unelevated
  mode.
- The icon lives in the **tray** (next to the clock), never in the taskbar.
- Installing **adds `lemon` to the system PATH**.
- The UI and the CLI are two faces of the same core. Any action available in one
  must exist in the other.
- **One single window.** Adding a feature cannot mean adding a screen: if it is
  needed, it is one more mode of the ones that already exist (§2.9).

---

## 1. Design system

There is a working HTML mockup for reference (`LemonMockup v7.html`). It is
normative for measurements, colours and behaviour. Open it before writing UI
code.

### 1.1 Palette

The names come from the fruit. They are used as constants throughout the code.

| Name | Hex | Use |
|---|---|---|
| `corteza` | `#23481A` | outer rind of the lemon, depth |
| `cascara` | `#6FAE2F` | primary accent: magnifier, status dots, groups |
| `brote` | `#A9DC4B` | highlight: active tab, selection, primary button |
| `pulpa` | `#F5D64E` | warm accent: matches, favourites, figures |
| `miel` | `#D9A62B` | deep yellow, gradients |
| `bagazo` | `#ECF3DF` | main text |
| `ps` | `#4E9BE8` | PowerShell blue: prompt, halo in session, run |
| `peligro` | `#E2603F` | delete, errors |

**Dark theme (default)**

```
panel        rgba(13,19,12,.88)   glass background
solid        #0D130C              settings and modal background
text         #ECF3DF
soft text    #9CAB8C
faint text   #6B7A5F
membrane     rgba(236,243,223,.085)   dividing lines
edge         rgba(169,220,75,.18)     panel border
hover        rgba(236,243,223,.055)
shadow       0 34px 84px rgba(0,0,0,.72), 0 5px 18px rgba(0,0,0,.5)
```

**Light theme**

```
panel        rgba(252,253,244,.92)
solid        #FBFDF2
text         #16210F
soft text    #5C6A50
faint text   #8B9880
membrane     rgba(22,33,15,.10)
edge         rgba(111,174,47,.35)
hover        rgba(22,33,15,.05)
shadow       0 30px 70px rgba(20,40,12,.28), 0 4px 14px rgba(20,40,12,.16)
brote        #4E8C24   (darkened for contrast on a light background)
pulpa        #C79A16
miel         #A97C12
ps           #1F6FBF
```

There is a third mode, **automatic**, that follows the Windows theme
(`AppsUseLightTheme` in the registry, watched for live changes).

### 1.2 Typography

| Role | Font | Where |
|---|---|---|
| Display | Bricolage Grotesque 400/600 | search field, titles, icon initials |
| Interface | Inter Tight 400/500/600 | rows, tabs, settings, buttons |
| Data | JetBrains Mono 400/500 | paths, sizes, shortcuts, terminal, group labels |

They ship as Qt resources (`.qrc`) and are registered with
`QFontDatabase::addApplicationFont`. Fallback: Segoe UI Variable / Cascadia Mono.

**Text scale** — search field 19 px (26 line height) · result name 12.5 px ·
path 9.5 px · size 10 px · tabs 11.5 px · group label 9 px with 0.15em tracking
and uppercase · footer 10 px · settings: row title 12 px, description 10.5 px.

### 1.3 Measurements

All in **logical pixels**, at 100 % scale. They are declared as constants and let
Qt scale them (`QT_ENABLE_HIGHDPI_SCALING`). Never hardwire per-screen values.

The mockup fixes a **stage 640 wide**: only with 640 do the other two figures it
uses add up —the resting slice stays centred (264 + 112/2 = 320 = 640/2) and the
bar reaches exactly the right edge (72 + 568 = 640). That is where the **90 px**
free margin comes from, not 85: with 85 the stage would be 650 and neither figure
would fit.

The window **is larger than the mockup's, by explicit instruction**: with those
measurements the details panel was cut off on the right, the path could not be
read and the open button did not fit. Shrinking the detail made the letters
unreadable. What does **not** change are the relationships the mockup fixes: the
stage centred with 90 px free on each side, the bar reaching the right edge, the
resting slice centred and the open slice covering 24 px of the bar. The values in
force are in `Theme.h`, which is where they rule.

```
Window (frameless, transparent background)   980 × 718
  usable stage                               800 × 588
  free side margin                            90 px each side
  free top margin                             40 px

Slice at rest                             112 × 112, horizontally centred
Slice open                                 96 ×  96, top-left corner
  halo                                    196 × 196, 32 px blur

Search bar                                568 × 64 (minimum height; grows with lines)
  position                                x = 72, y = 24  (24 px hidden behind the slice)
  radius                                  0 18 18 0 (the left edge is not seen)
  padding                                 19px 12px 19px 36px

Results panel                             568 × 352, radius 18, 10 px below the bar
  tabs                                    height ~34
  result row                              height ~39, side margin 6, radius 9
  row icon                                27 × 27, radius 7
  details panel                           214 wide
  footer                                  31 tall
```

### 1.4 Motion

| Moment | What happens | Curve and duration |
|---|---|---|
| Rest | The lemon breathes: scale 1 → 1.03 → 1 | 5.5 s looping |
| Rest | The halo turns | 15 s linear looping |
| Open | The slice moves to the left edge, shrinks to 96 and rotates −14° | 500 ms `cubic-bezier(.2,1.05,.3,1)` |
| Open | The bar grows from 0 to 568 wide, rightwards | 450 ms `cubic-bezier(.16,1,.3,1)` |
| Open | The results panel grows in height, 60 ms later | 420 ms same curve |
| Open | The bar's content appears 160 ms later | 250 ms |
| Rows | They come in staggered, 6 px upwards | 280 ms |
| Details | The side panel unfolds from 0 to 214 | 320 ms |
| Command session | The halo goes from green to blue | 250 ms |

The slice **is not part of the search box**: it is the source it comes out of. It
never becomes an icon inside the text field; it keeps its own size and place,
overlapping the left edge of the bar.

If the system asks for reduced motion, every transition is cancelled and states
change instantly.

### 1.5 The slice

Green rind in a gradient (light at the top `#8FD13F` → `#6FAE2F` → `#23481A` at
the bottom), inner ring `#4E8C24`, cream pith `#E9F3D0`, radial yellow pulp
(`#FDEB9B` centre → `#F5D64E` → `#E0B62F`), eight segments separated by 1.9 cream
strokes, fine veins `#FBE79E`, two seeds and a diagonal white highlight at 38 %.

The exact SVG is in the mockup. It is turned into a vector resource and rendered
with `QSvgRenderer` to a `QPixmap` cached by size. The halo is a separate layer
(a blurred conic gradient) drawn underneath.

---

## 2. Interface behaviour

### 2.1 Life cycle

- Windows starts → Lemon sits in the tray, no window, index preloaded. It is
  **off by default** (rule 2 of §0): you turn it on in the settings. It is done
  with a scheduled task and not a registry entry, because a startup entry
  **never launches a program that asks for elevation**, and Lemon does.
- Global shortcut (default `Alt + Space`; alternatives `Ctrl + Shift + Space` or
  your own) or a click on the tray icon → it appears on the monitor where the
  pointer is.
- **A click outside the window → it closes and the session is discarded.** Next
  time it opens clean: no text, no selection, on the All tab, no command session.
- **One exception, and it is the only one: a macro in flight is not discarded.**
  It keeps running in its own process, and what it reports piles up in Lemon,
  not in the window: when you open it again, what happened while you were not
  looking is there. Closing the window is looking away, not cancelling. You stop
  it from the tray menu, with `lemon macro stop`, or with `Esc` if the window is
  in front of you. None of this interrupts: rule 4 still governs and Lemon does
  not open the window by itself just to say it finished. `MACROS.md` §11.3
  develops it.
- `Esc` with the search box open → closes, whether there is text or not.
- Right-clicking the tray icon opens a menu: Open Lemon · Settings · Check the
  index · Quit.

### 2.2 Searching and selecting

- On opening, focus is in the text field and **nothing is selected in the list**.
- With nothing typed: favourites on top and, below, the last things done —what
  was opened, sums worked out and commands run.
- `↑` `↓` walk the list. Past the last item you go back to nothing selected.
- **`Enter` with no selection searches the web** for what was typed, with the
  configured browser.
- **`Enter` with a selection opens that item.** If it is a folder, it opens it in
  File Explorer.
- **`Ctrl + Enter` picks where to open it** (§2.6).
- **`Ctrl` and a click mark several things**, and `Enter` opens them all.
- **One click shows the details. Double click opens.**
- The window's footer says at all times what `Enter` will do.

### 2.3 Wildcards

When the query contains `*` or `?`, Lemon enters pattern mode:

- `*.jpg` — every image with that extension
- `toll*.sql` — by the start of the name
- `gari?a-03.jpg` — any single character
- `D:\Projects\assets\*.png` — pattern limited to one folder

In pattern mode apps and the web suggestion are not mixed in: only matches, with
the header saying how many there are and how much they weigh in total.

### 2.4 Tabs

All · Apps · Files (includes folders) · Favourites. With live counters.
Favourites take apps, files **and folders** alike, and are ordered manually (by
dragging), by use, or alphabetically.

### 2.5 Details panel

Opens with one click. It contains: a preview (thumbnail if an image, a waveform
player if audio, the app's icon otherwise), name, path, kind, size, date, an
**Open with** picker —which is the same destination registry as §2.6— and the
actions: Open · Show the folder it is in · Copy the path · Add to favourites ·
Send to the recycle bin (with confirmation) · Delete from the disk (with a
separate confirmation and a warning that it cannot be undone).

### 2.6 Where each thing opens

`Enter` opens with whatever Windows says, **unless the user said otherwise**. That
preference existed from phase 6 and nobody used it: it was saved, shown in the
details panel, and pressing `Enter` still opened with the Windows program. Today
it wins.

A **destination** is a place where something can open. They come from the
installed apps; on top of that there are two factory ones —File Explorer and the
browser— and you can add a program Windows has not indexed.

- **`Ctrl + Enter`** on the selected item opens the picker. It is one more mode of
  the window, not a new screen. What you type inside filters destinations.
- **`Enter`** opens it there. **`Ctrl + Enter`** opens it there and keeps that
  destination for that kind of file. **`Esc`** goes back to the list.
- The order is not alphabetical: the rule you set wins, then what you actually use
  **for that kind of file**, then what you use in general.

**There are no folder destinations**, and that is a decision: opening a file "in"
a folder could only mean copying or moving it there, and that clashes with rule 2.
File Explorer is there for taking something to a folder.

The rules that are set can be seen and removed in the settings. They are not added
from there: they are set by opening something, which is when one knows what one
wants.

### 2.6.1 Icons

Every app shows its real icon, and every file the icon of the app that opens it.
They are obtained with `SHGetFileInfoW` (`SHGFI_ICON | SHGFI_SYSICONINDEX`) and
`AssocQueryStringW`, and cached in memory and on disk.

**They are asked for on another thread** (rule 3): a Store one takes hundreds of
milliseconds, and asking Windows from the window's thread jammed the list while
someone was typing. The row is painted when they arrive.

To the right of the row go the size and the date, not the app's name: with the
path underneath and the app on the right neither of them fitted.

### 2.7 Lemon Clipboard

It was not in the plan. It was added after phase 10 and is now part of the
product.

`Ctrl + Alt + V` opens **the last fifteen things copied**. The arrows walk the
list and **`Enter` pastes where you were**, without having to go back.

- **`Ctrl + P`** pins one: it leaves the queue, does not fall off however much you
  copy over it, and survives closing.
- **`F2`** changes the text before pasting it. **`Del`** removes it.
- **A click pastes.** There is no details panel there: each row is already its own
  detail. Long text shows in full on hover.

Two rules from §0 govern here and are not up for negotiation:

- **What a password manager marks as reserved does not enter** (rule 6). The value
  of the clipboard exclusion format is checked, not merely its presence.
- **None of this is written to disk** except what is pinned by hand (rule 7).

The ordinary `Ctrl + C` feeds this list as well as the Windows clipboard: there is
nothing different to do.

### 2.8 LemonShot

`Ctrl + Alt + C` freezes the screen, a rectangle is dragged and the shot is saved.
It goes to **both places**: to Lemon Clipboard, where it shows with its thumbnail,
and to the Windows clipboard, so `Ctrl + V` pastes it anywhere.

The shot is **a file in a temporary folder**, and the only thing remembered is its
path. It does not enter the index.

### 2.9 The window's modes

One single window. Adding a feature does not mean adding a screen: it means one
more of these modes, sharing the same bar, the same list, the same footer and the
same animation.

| | |
|---|---|
| **searching** | the usual |
| **command preview** | the prefix was typed and it has not been run yet |
| **command session** | §3 |
| **clipboard** | §2.7 |
| **destinations** | §2.6 |
| **notice** | Lemon says one sentence in place of the box you type in, and a second later leaves with the animation in reverse |

---

### 2.10 What Lemon says, and what Lemon asks

Two things, and they are not the same:

- **Notice.** It appears, says something, and leaves on its own. It does not
  steal focus, asks for nothing, and you cannot fail by ignoring it.
- **Message with actions.** Buttons, and **it does not leave on its own**: it
  waits. A notice that left on its own with a button inside would be a button
  vanishing while somebody reads it.

Both are the same window mode, with the same animation, the same bar and the same
footer. **There is no new screen.**

How the one that asks behaves:

- **The keyboard leads.** Arrows or Tab between buttons, Enter confirms the
  selected one, Escape is always the safe way out. Focus lives in the text field:
  the message borrows it and gives it back on leaving.
- **The default is the one that does no harm.** Pressing Enter without reading
  breaks nothing.
- **A click outside closes Lemon and does nothing.** A destructive action is
  never fired by a misplaced click or by losing focus.
- **With the window closed there is no message with actions.** It does not open
  to ask —rule 4—: anything needing confirmation with no window in front is
  refused.
- **Never two at once.** A stack of piled-up confirmations is worse than the
  question you wanted to ask.

### 2.11 What stays native, and why

Inside Lemon there is **not one Windows box left**. And this is not a matter of
style: a native box eats the event loop, and while it is up `lemon test` cannot
take a step —everything that asked was impossible to automate—. Removing them is
a feature earned.

"Nothing native" has a limit, and it is worth writing down so it does not look
like an oversight:

- **The system's file and folder picker.** Replacing it means writing a whole
  explorer, and the system's one knows about libraries, networks and recent
  places.
- **Elevation and the installer.** Windows paints those.
- **Two boxes in `app/src/main.cpp`**, raised *before the window exists*: there is
  nowhere to say it in Lemon's voice because Lemon is not there yet.

All three are written by name in `PruebaSinCuadros`, which walks the whole
codebase —with the folders read from CMake, not from a hand-written list— and
fails if a fourth appears.

## 3. PowerShell commands

### 3.1 Interaction

- The prefix is **`>`**. Everything after it is a command.
- **`PWSLL:` always still works**, whatever prefix is set. It was the one in the
  first versions and some people have it in their fingers; it stays as a permanent
  alias, just like the Spanish console names (§4).
- The prefix is changed with `lemon config set ps.prefix`. If it is a word, a
  colon is appended —without it, "cmd something" cannot be told apart from
  searching for a file by that name; if it is a symbol, no colon, because it can
  already be told apart.
- While typing, the panel shows the command with line numbers and highlighting.
- `Shift + Enter` adds a line. `Enter` runs.
- **`Enter` opens a session that stays open**: the window switches to console
  mode, the halo turns blue, the prompt is `❯` and commands stack up with their
  output.
- The session is **a single PowerShell session**: state is kept between commands
  (variables, current directory, imported modules).
- `↑` inside the session brings back previous commands (the last 50).
- **`Esc` closes the session and leaves the search box open. `Esc` again closes
  Lemon.**
- `clear` or `cls` clears the visible history without closing the session.

### 3.2 Live output

Output appears as it is produced, not when it finishes. No waiting for the end of
the command: `ping`, `winget install`, a long loop or a ten-minute script paint
line by line.

### 3.3 Turning progress into a bar

It is the most delicate part of the project and that is why it has its own phase.

When PowerShell reports progress, Lemon **does not show console text**: it draws a
normal download bar, with the operation's name, percentage, speed if there is one
and estimated time left. When it finishes, the bar collapses into a result line.

Three sources of progress, in order of reliability:

1. **Native `Write-Progress`.** Captured with a custom PowerShell host implementing
   `PSHostUserInterface` that receives each `ProgressRecord` (activity, status,
   percentage, seconds remaining, id, parent id). It is the clean, exact route,
   and it includes nested bars.
2. **Known cmdlets.** `Invoke-WebRequest`, `Start-BitsTransfer`,
   `Copy-Item -PassThru`, `Expand-Archive` already emit `ProgressRecord`, so they
   fall into case 1.
3. **External processes.** `curl`, `winget`, `robocopy`, `git clone`, `pip`, `npm`
   write their own progress as text with carriage returns. A set of per-tool
   patterns is applied to lines ending in `\r` without `\n`, and translated into
   the same bar. If no pattern matches, the line is shown as it is: output is never
   lost.

Recommended implementation: a bridge process **`lemon-psbridge.exe`** in .NET 8
(published *self-contained*, with no dependencies on the user's machine) that hosts
the PowerShell runspace with its own `PSHost` and emits **NDJSON** on its standard
output. One object per line:

```json
{"t":"out","stream":"stdout","text":"..."}
{"t":"progress","id":1,"parent":-1,"activity":"Downloading","status":"12.4 MB of 88 MB","pct":14,"eta":36}
{"t":"progress","id":1,"state":"completed"}
{"t":"err","text":"..."}
{"t":"done","exit":0,"ms":1284}
```

The C++ side (`QProcess`) reads those lines, updates the widgets and does not have
to understand PowerShell. The alternative —hosting the CLR from C++— is more
fragile and is not used.

---

## 4. The command line

The `lemon` executable is installed on the system PATH. **Every function of the
interface exists here too.** It is not a partial wrapper: it is the same core
through another door.

### The console is a contract

The window speaks the language of whoever is looking at it (§7). **The console does
not.** A scheduled task, a CI pipeline or the note someone left in a ticket cannot
stop working because the machine they run on has another language set.

- The **canonical** names of commands, flags and syntax placeholders (`<path>`,
  `<extension>`) are **in English** and never change.
- The **Spanish** names —`buscar`, `abrir`, `instalar`, `favoritos`, `--limite`,
  `--contenido`— are **permanent aliases**. They are not deprecated: they work and
  will keep working. What they do not do is appear in the help as if they were
  another command, or travel inside: as soon as what was typed is understood,
  everything becomes the canonical name.
- **`--json` keys are always in English**, whatever the interface language. A
  program reads that, not a person.

Human-readable output by default; `--json` on any command for structured output.

```
lemon                                  opens the window (same as lemon show)
lemon show | hide | toggle             window control
lemon quit                             closes Lemon entirely

SEARCH
lemon search <query> [options]         alias: buscar
  --apps --files --folders --favorites   limit the kind
  --content                              search inside files
  --limit <n>                            (20 by default)      alias: --limite
  --sort name|size|modified|relevance
  --json
  examples:  lemon search "*.jpg" --limit 50
             lemon search invoice --content --json

ACT
lemon open <path|#n> [--with <app>]    opens; #n = position in the last search
                                       --with takes a destination's name, not
                                       only a program's path
lemon reveal <path>                    opens the folder it is in
lemon copy-path <path>
lemon trash <path> [--yes]             to the recycle bin
lemon delete <path> --yes              permanent delete (--yes required)
lemon assoc set <extension> <app>      what opens each kind of file; <app> is a
                                       destination's name and is checked to exist
lemon assoc list | clear <extension>

WHERE THINGS OPEN                      alias: destinos
lemon destinations list
lemon destinations add <exe>           a program Windows has not indexed
lemon destinations remove <name>

FAVOURITES                             alias: favoritos
lemon fav add <path> | remove <path> | list [--json]
lemon fav move <path> <position>
lemon fav order manual|used|alpha
lemon fav alias <path> <alias> | unalias <alias>

THE CLIPBOARD                          alias: portapapeles
lemon clip list | copy #n | pin #n | unpin #n | remove #n | clear

INDEX                                  alias: indice
lemon index status                     items, size, last check
lemon index rebuild [--drive C:]       full rebuild
lemon index pause | resume
lemon index add <path> | exclude <path or pattern> | include <path or pattern>
lemon index paths

TOOLS                                  alias: instalar
lemon install [what] [--list]          the catalogue of §5.1; without --list it
                                       leaves the list in the window so it can be
                                       chosen and confirmed there

COMMANDS                               alias: ejecutar
lemon run "<command>" [--stream]       runs in PowerShell
lemon session start | stop | status    the same session the window uses

SETTINGS                               alias: configuracion
lemon config list [--json]
lemon config get <key>
lemon config set <key> <value>
lemon config reset [<key>]
  keys:    startup.enabled  tray.visible  hotkey.open  hotkey.clipboard
           hotkey.capture  theme  ui.language  transparency  sound.enabled
           monitor  search.appsFirst  search.wildcards  search.content
           search.web  browser  ps.enabled  ps.prefix  ps.confirm  ps.history
           windows.contextMenu  windows.respectAssoc  favorites.order
           favorites.showOnOpen  index.watch  index.systemFiles
           index.folderSizes                                    (26 in total)

SYSTEM
lemon theme dark|light|auto            alias: tema
lemon hotkey set "Ctrl+Shift+Space"    alias: atajo
lemon startup on|off                   alias: arranque
lemon context-menu install|uninstall   alias: menu-contextual
lemon doctor                           rights, PATH, index, bridge, shortcut
lemon version
lemon --help [command]
```

**How it works inside:** the console does not touch the database or the index
directly. It connects over a named pipe (`\\.\pipe\lemon`) to the resident process
and sends it the order in the same format the interface uses. If Lemon is not
running, it starts it in the background and retries. One core, two faces.

---

## 5. Architecture

```
lemon-core        (static C++ library)
  index, search, destinations, favourites, settings, file actions, clipboard,
  text; knows nothing of Qt Widgets or the console

lemon.exe             (Qt Widgets) window, tray, the three global shortcuts,
                      named pipe server
cli\lemon.exe         named pipe client → this is the `lemon` on the PATH
lemon-indexador.exe   reads what files say inside
lemon-psbridge.exe    (.NET 8) PowerShell host with NDJSON output
```

The console **is called `lemon.exe` and lives in its own folder**, `cli\`, not
`lemon-cli.exe` next to the window: they are two different programs with the same
name and on Windows they cannot sit in the same place. What you type is `lemon`,
which is what matters, and **that folder is the one that goes on the PATH**.

**Anything that can take time runs in another process** (rule 3 of §0). If the
content reader gets stuck on a two-gigabyte file or the command bridge falls over,
the window keeps searching as if nothing happened.

**Database:** SQLite in `%ProgramData%\Lemon`, WAL mode. There are **two files**,
and the difference between them decides what is deleted on uninstall:

- **`index.db`** is a copy of what is on the disks. Rebuilding it costs a quarter
  of an hour of machine time and none of a person's, so uninstalling takes it away.
  It also holds the text read from files, recent activity and the queue of what
  needs rereading.
- **`tuyo.db`** is what the user did by hand: favourites, aliases, what opens each
  thing, which folders they leave out, how much they use each file and what they
  pin in the clipboard. It is derived from nothing and **survives rebuilding the
  index and uninstalling**. It is attached to the same connection (`ATTACH`), not
  kept separately: that way an operation touching both is still a single
  transaction.

The entries table carries path, name, extension, size, dates, kind and the file's
and its parent's reference number. The index is on a **number derived from the
path**, not on the text: indexing the text blew past the size this very section
allows. There is a separate full-text table for content only.

**Searching by name does not ask the database.** With a million entries, `GLOB` on
SQLite does not go below 30 ms because a leading wildcard cannot use the index. The
searcher dumps the folded names into memory once and searches there; the database
is still the source of truth and the full data of the twenty results shown comes
from it. `Indice::porPatronDeNombre` runs the same query with a real `GLOB` and a
test checks that the two answers agree.

**Initial scan:** reading each NTFS volume's master file table directly, not
walking with `FindFirstFile`. A million files in seconds.

**Live changes:** the USN change journal per volume, with the sequence number saved
so it survives restarts. A downloaded file appears in under a second.

**Every kind of file is indexed**, with no exceptions by extension, and exclusions
are the user's to set —**with a single factory exception**: the folder Windows is
installed in, and Lemon's own.

That is rule 1 of §0, and it came in by explicit instruction **against what this
section used to say**. There is nothing in there that a user searches for —they are
system files, and many are hard links to copies of the component store— and leaving
them out removes a hundred and thirty thousand results that only get in the way. The
system is asked where Windows is (`%SystemRoot%`), `C:\Windows` is not assumed, and
**it is a rule like any other: it can be removed**.

And Lemon **creates nothing on anyone's disk**: the scan opens the volume read-only
and does not create the change journal when it does not exist, because that would be
changing the machine's configuration (rule 2).

**Elevation:** the installer requires administrator and the executable declares
`requireAdministrator` in its manifest. That way the USN journal, writing to
`%ProgramData%`, the context menu and PowerShell commands work from the first start
without asking again.

### 5.1 The tools catalogue

Typing `install` —or `instalar`— brings up a catalogue of **38 development
programs** grouped by what they are for, and `Enter` installs with its progress bar.

The list is **hand-written inside the code, on purpose**. The Windows installer
cannot answer in a format that can be read reliably: it returns a table aligned with
spaces, with headers translated into the machine's language and names trimmed with
ellipses. Knowing in advance what each thing is called makes that problem go away.
Every identifier is checked one by one against the real catalogue.

Installing **is always asked for by a person looking at it** (rule 2): `lemon
install` without `--list` installs nothing, it leaves the list in the window.

---

## 6. The phases

Each phase ends with something that can be run and tested. You do not move to the
next one without meeting the acceptance criteria. Do not do later phases' work early.

The ten below are the original plan and they are done. After them came others that
were not foreseen —the clipboard, screenshots, two debts, phase 0 (bilingual) and
phase A (destinations)— and what is left is in `ESTADO.en.md` §8. The detail of all
of them, with what was measured and decided, is in `PROGRESS.md`.

---

### Phase 1 — Skeleton, window and tray

**Goal:** that a window exists and appears and disappears as it should.

- CMake project with Qt 6, three targets: `lemon-core`, `lemon` and a test
  executable.
- Frameless window, always on top, transparent background, no taskbar entry
  (`Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint`,
  `WA_TranslucentBackground`).
- Exact size and position from §1.3, centred at the top of the monitor where the
  pointer is.
- Tray icon with a right-click menu. Nothing in the taskbar.
- Global shortcut registered (`RegisterHotKey`), configurable, warning if it is
  already taken.
- A click outside closes. `Esc` closes. State is discarded on close.
- The design tokens of §1.1 in a single theme file, with the three modes.

**Acceptance:** the shortcut opens and closes; clicking outside closes; changing
theme repaints everything; nothing appears in the taskbar.

---

### Phase 2 — The slice and the opening animation

**Goal:** the moment that defines the product.

- The slice's SVG as a resource, rendered to a pixmap cached by size.
- Halo with a blurred conic gradient, turning, underneath the slice.
- Breathing at rest.
- The complete transition from §1.4: the slice moves and shrinks while the bar
  grows rightwards and the panel drops.
- The slice keeps its own layer, overlapping the bar by 24 px.
- Reduced motion respected.

**Acceptance:** record the opening and compare it with the mockup; no flicker or
clipping at the edges; 60 fps over a video background.

---

### Phase 3 — Index

**Goal:** to know what is on the disk.

- SQLite schema and access layer in `lemon-core`.
- Initial scan reading each NTFS volume's master file table, with progress.
- Every kind of file, with the single factory exclusion of §5.
- Folder sizes worked out in the background, without blocking.
- Apps detected separately: start menu, shortcuts, installed packages, with their
  display name, icon and executable.
- Exclusions configurable by path and by pattern.

**Acceptance:** index the whole of `C:` in under 60 s on an NVMe disk; count items
and compare with File Explorer; the database does not exceed a reasonable size
(~350 MB per million).

---

### Phase 4 — Search engine

**Goal:** that typing returns the right thing in under 30 ms.

- Query by name and by path, ignoring case and accents.
- Wildcards `*` and `?` with `GLOB`, including the `folder\pattern` form.
- Ranking: exact match > by the beginning > by word > anywhere; ties broken by
  recent use and by how often it is opened.
- Option to show apps first.
- Strict separation between apps, folders and files.
- Search inside content in a separate FTS table, switchable.
- With nothing typed: favourites and recents.

**Acceptance:** unit tests of the ranking and the wildcards with at least 30 cases;
latency measured with a million entries.

---

### Phase 5 — Result list and keyboard interaction

**Goal:** the mockup's list, with its exact rules.

- Rows with a real icon, the name with the match highlighted, path, associated
  app, size and favourite star.
- Real Windows icons cached in memory and on disk.
- Group headers, and in pattern mode a header with the total and summed weight.
- Tabs with counters.
- Nothing selected on opening; `↑` `↓` walk and return to "nothing selected" past
  the end.
- `Enter` with no selection searches the web; with a selection, opens.
- One click shows details, double click opens.
- The footer reflects what `Enter` will do.

**Acceptance:** walk the whole list with the keyboard without touching the mouse and
open the right thing; the web suggestion only appears when it should.

---

### Phase 6 — Details and file actions

**Goal:** being able to do things, not just find them.

- Side panel with a preview by kind: image thumbnail (with `IThumbnailProvider`),
  audio player with a waveform, icon otherwise.
- Metadata: kind, size, dates.
- Open · Show the folder it is in · Copy the path · Favourite.
- Open with: a list of capable apps, and the option to pin the association
  **inside Lemon**. What the user pins always wins: see §2.6.
- Recycle bin with confirmation (`SHFileOperation` with `FOF_ALLOWUNDO`).
- Permanent delete with a separate confirmation.
- Folders: open in File Explorer, and favouritable too.

**Acceptance:** every action works on real files; confirmations cannot be skipped by
accident; the player does not block the interface.

---

### Phase 7 — Live changes

**Goal:** that the index is never out of date.

- Reading the USN change journal per volume, in its own thread.
- Additions, removals, renames and moves applied incrementally.
- Sequence number persisted; on start, what happened while it was closed is
  processed.
- Recovery if the journal overflowed: partial rebuild.
- Affected folder sizes recomputed, with a delay so as not to repeat work.
- The interface shows "noticing changes…" and goes back to "up to date · N items".

**Acceptance:** download a file and see it appear in search in under a second; rename
a folder with 10 000 files and check that the paths are updated.

---

### Phase 8 — Settings, favourites and Windows integration

**Goal:** that everything in the mockup can be changed and is remembered.

- Complete settings view, with the mockup's groups and texts: Startup · Looks ·
  Search · Commands · Windows integration · Favourites · What is indexed.
- Persisted in `%ProgramData%\Lemon\config.json`, with defaults and validation.
- Favourites reorderable by dragging, with the three ordering modes.
- Start with Windows.
- A "New folder with Lemon" entry in File Explorer's context menu, installable and
  uninstallable from the settings.
- Browser picker: the default one or any of the installed ones.
- Monitor choice.

**Acceptance:** change every option and restart Lemon checking that it is respected;
the context menu appears and disappears from File Explorer without restarting Windows.

---

### Phase 9 — The command session, with live output and progress bars

**Goal:** the hard part, isolated and done well.

- `lemon-psbridge.exe` in .NET 8 *self-contained*, with its own `PSHost` and NDJSON
  output.
- A single persistent session: state is kept between commands.
- Live output, line by line, distinguishing streams (output, error, warning, detail).
- `ProgressRecord` captured → progress bar with activity, percentage, status, time
  left and nested bars.
- Patterns for external tools' text progress (`curl`, `winget`, `robocopy`, `git`,
  `pip`, `npm`): lines ending in a carriage return, translated into the same bar. If
  no pattern matches, the line is shown as it is.
- History of the last 50 commands, recallable with `↑`.
- `Esc` closes the session and leaves the search box open; `Esc` again closes Lemon.
- Optional confirmation beforehand.
- Cancelling a running command.

**Acceptance:** a 500 MB `Invoke-WebRequest` draws a smooth bar with no console text;
`winget install` too; a command that reports no progress shows its output live;
`$x = 5` followed by `$x` in another command returns 5.

---

### Phase 10 — CLI, installer and packaging

**Goal:** that it installs, is on the PATH and can be used without opening the window.

- The console with every command of section 4, a named pipe client.
- Starts the resident process if it is not running.
- `--json` on everything, coherent exit codes, `--help` per command.
- `lemon doctor`: rights, PATH, index state, PowerShell bridge, registered shortcut.
- WiX or Inno installer with `requireAdministrator`: files in `%ProgramFiles%\Lemon`,
  data in `%ProgramData%\Lemon`, **`lemon` added to the system PATH**, automatic
  start, tray icon, clean uninstall that removes the context menu and the PATH entry.
- Application manifest with elevation and Windows 10/11 and high-DPI compatibility.
- Updating over a previous installation without losing the index or the settings.

**Acceptance:** install on a clean machine; open a new console and have
`lemon search "*.pdf" --json` answer; uninstall and check that nothing is left.

---

## 7. How to work

- One phase per branch. No mixing phases.
- Each phase delivers code that compiles and runs, with tests where they make sense
  (ranking, wildcards, progress parsing, index schema).
- No dependencies that are not justified. There are four: Qt, SQLite, the .NET
  bridge and **Lua**, the last decided for phase 2 and justified in `MACROS.md` §3.
  None of them is ever named to the user.
- **No text a person sees is written inside the code.** It lives in
  `core/textos/<language>.txt` with a stable key, and is asked for by that key. The
  key is an `enum` generated before compiling: getting it wrong is a compile error,
  not a blank sentence.
- **Both languages are kept complete at once.** If one is missing a key, **it does
  not compile** and says which one. Falling back to the other silently would leave
  half the window in each language, and that is not seen until a user sees it. There
  is also a test that walks the code and fails if anyone writes a loose sentence
  again.
- The language comes from Windows, is changed in the settings and can be fixed by
  policy. **The console does not change with it** (§4).
- **Language and country are different things.** The first belongs to whoever is
  looking; the second to where they are. Numbers, sizes and dates come from the
  system's conventions; plurals from plural rules. Sentences with data inside are
  built with named placeholders, never by gluing pieces: word order changes from one
  language to another.
- No jargon, exactly as in the mockup.
- Before inventing a screen or a text that is neither here nor in the mockup, ask.

---

## 8. Quick mockup reference

`LemonMockup v7.html` — opens in the browser and comes with a test bar.

| Action | How |
|---|---|
| Open / close | click the lemon in the tray, or `Alt + Space` |
| See the window's bounds | `B` key |
| Change theme | `T` key |
| Simulate a download | `D` key |
| Wildcards | type `*.jpg`, `toll*.sql`, `D:\Projects\atsol\assets\*.png` |
| Commands | `>` and `Enter`; then `get-service`, `dir`, `whoami`, `clear` |
| Details | one click on a row; try it with the image and the mp3 |
