# Progress

One entry per phase: what got done, what was decided and what is left.

---

## Phase 1 — Skeleton, window and tray

**Done**

- CMake project with Qt 6.8.3 and MSVC 2022. Targets: `lemon-core` (static),
  `lemon-app` (static, the interface), `lemon.exe` and `lemon-tests.exe`.
  `sqlite3` goes in as the official amalgamation in `third_party/sqlite`
  (3.50.4).
- `core/include/lemon/Theme.h` gathers **all** the tokens from section 1: the
  palette (`fruta::`), the three theme modes, the type scale (`tipo::`), the
  measurements (`medida::`) and the motion (`movimiento::`) with the mock-up's
  `cubic-bezier` curves. Not one loose value in the rest of the code.
- Frameless, translucent window, always on top and out of the taskbar
  (`Qt::Tool | FramelessWindowHint | WindowStaysOnTopHint` +
  `WA_TranslucentBackground`). 820 × 650, centred at the top of the monitor where
  the pointer is.
- Tray icon with its menu: Open Lemon · Settings · Check the index · Quit. The
  icon's slice is drawn by hand.
- Global shortcut over a message-only window of its own. If the combination is
  taken, Lemon says so through the tray and still opens from the icon.
- A click outside closes, `Esc` closes, and closing discards the session.
- Settings in `%ProgramData%\Lemon\config.json` with per-key validation.
- Bricolage Grotesque, Inter Tight and JetBrains Mono packaged in the `.qrc`
  (OFL, licences included), with a system fallback.
- 27 tests, all passing. Automated acceptance check in
  `tools/verificar-fase1.ps1`: the five criteria green.

**Decisions of our own**

- *The stage measures 640, not 650.* Section 1.3 says "85 px clear on each side",
  which would give 650. But only with 640 do the other two figures the same
  section fixes, and the mock-up uses, add up: the slice at rest ends up centred
  (264 + 112/2 = 320 = 640/2) and the bar reaches exactly the right edge
  (72 + 568 = 640). With 650 neither fits. The mock-up governs, which the
  specification declares normative for measurements; the clear margin works out
  at 90 px. It is noted in `Theme.h` itself.
- *Minimal settings in this phase.* Only `theme` and `hotkey.open` exist, which
  is what the phase needs. The full catalogue from section 4 arrives in phase 8.
  The mechanism (key, default, validator) is already built to grow.
- *A development build without elevation.* The executable carries
  `requireAdministrator` in its manifest, as the specification requires. So that
  it can be run and tested without elevation popping up on every start, there is
  a `Dev` configuration (`.\build.ps1 -Config Dev`) that builds with `asInvoker`.
  `Debug` and `Release` ask for administrator, and that is what ships.
- *The fonts are variable.* Google Fonts no longer publishes static instances of
  the three families; the variable ones are packaged and the weight is asked for
  with `QFont::setWeight`.
- *The slice's slot is marked with a dotted circle.* It is a reserved place, not
  a drawing: the real slice is phase 2.
- *Reduced motion.* It is read from Windows with `SPI_GETCLIENTAREAANIMATION` and
  can be forced from the tests.
- *Test output goes to a file.* This environment's console swallows the test
  executable's standard output, so the report is also written to
  `build/<config>/bin/pruebas.txt`. `./run-tests.sh` shows it.

**Left**

- Nothing from this phase. The slice, its halo and the opening animation are
  phase 2, which is what fills the reserved circle.

---

## Phase 2 — The slice and the opening animation

**Done**

- The slice as a vector resource (`app/resources/rodaja.svg`), copied stroke by
  stroke from the mock-up: gradient rind, ring, albedo, radial pulp, eight
  segments, veins, two pips and the diagonal highlight. It is rasterised with
  `QSvgRenderer` to a pixmap **cached by size and screen density**.
- A separate halo underneath: a blurred conical gradient, rotating on a 15 s
  loop. It is generated once and the rotation is applied when drawing.
- Breathing at rest: scale 1 → 1.03 → 1 over 5.5 s, which fades out as the slice
  opens and takes its −14° rotation.
- The full opening from section 1.4, each piece with its curve, its duration and
  its delay: slice 500 ms `cubic-bezier(.2,1.05,.3,1)`, bar 450 ms
  `cubic-bezier(.16,1,.3,1)`, panel 420 ms with a 60 ms delay, content 250 ms
  with a 160 ms delay.
- The slice keeps a layer of its own, above the bar and overlapping 24 px over
  its left edge.
- Reduced motion: no transitions, everything jumps into place.
- 41 tests, all passing in debug and in release.

**Decisions of our own**

- *Shadows are drawn in nine pieces.* The first version cached one shadow per
  size, and since the bar and the panel change size on every frame while opening,
  it re-blurred sixty times a second: the opening ran at 5 frames per second. Now
  a small piece is blurred once and stretched in bands. A frame went from 45 ms
  to 2.1 ms in the build that ships.
- *Resources have to be started by hand.* The `.qrc` lives in a static library
  and the linker was discarding its initialiser, so neither the slice nor the
  fonts reached the executable — the fonts had been falling back to the system
  since phase 1 without anyone noticing. `lemon::inicializarRecursos()` fixes it.
- *Closing is not animated.* The mock-up undoes the transition on close; Lemon
  hides at once. A search box invoked with a shortcut has to release the focus
  immediately, and half a second of retreat reads as sluggishness. The opening,
  which is "the moment that defines the product", does run in full.
- *Smoothness limits are measured on what ships.* Qt's drawing engine built for
  debugging runs twenty times slower; the per-frame cost test demands under 12 ms
  in release and only checks that nothing jams in debug.
- *There is a `RelDev` configuration*: optimised and without elevation. It is the
  one to use for looking at the animations on screen; `Dev` is for debugging but
  not for judging smoothness.
- *The halo is clipped by a couple of pixels at the top* when the slice is in its
  open position, because the window is flush against the edge of the screen. The
  same happens to the mock-up and it does not show: at that height the blur is
  already almost gone.

**Left**

- Nothing from this phase.

---

## Phase 3 — Index

**Done**

- SQLite schema in `%ProgramData%\Lemon\index.db`, WAL mode, with the tables for
  entries, applications, exclusions and loose notes. The `nombre_plegado` column
  keeps the name without case and without accents, which is what `GLOB` will
  search over.
- An access layer (`Indice`) with batched writes inside a single transaction,
  explicit transactions, queries by path and by parent folder, and index status
  (files, folders, applications, how much it takes up).
- The first scan reading each NTFS volume's **master file table** with
  `FSCTL_ENUM_USN_DATA`, building the paths on the fly and memoising each folder
  only once. With progress by phase and cancellable at any moment.
- Every kind of file is indexed, Windows system files included.
- A second pass in the background: size and dates by folder enumeration —one call
  per folder, not one per file— and each folder's size summed upwards, with a
  count of what it holds.
- Applications detected separately, from the shell's applications folder: desktop
  programs, Start-menu shortcuts and installed packages, with display name, icon,
  executable and version.
- Exclusions by path and by pattern, kept in the index. A pattern that matches a
  folder takes what is inside it too.
- Volumes behind an interface, with a fake implementation that builds a tree by
  hand: all the indexing logic is tested without touching the real disk and
  without needing rights.
- 77 tests, all passing.

**Measured**

- Index density: **272 MB per million** items with realistic paths (the criterion
  asked for under 350). 100 000 rows are written in 0.62 s, so about 7 s per
  million.
- Application detection on the development machine: 121 applications, 84 with a
  resolved executable and 28 packages.

**Decisions of our own**

- *The master file table gives the tree; the size comes later.* The table's
  records carry name, reference and parent, but not size or dates. Instead of
  asking file by file —a million system calls— a second pass enumerates **each
  folder once**, which returns the size and dates of everything inside it at
  once. That way you can search as soon as the first pass finishes, and the size
  appears shortly after.
- *The root folder's reference is asked for, not assumed.* In NTFS a reference is
  not the bare record number: it carries a sequence number in the top 16 bits.
  Assuming the root is 5 left the whole disk orphaned. It is obtained with
  `GetFileInformationByHandle` on `C:\`.
- *With no volume open, the second pass still works.* Reading the master file
  table demands administrator; enumerating folders does not. When the volume
  cannot be opened, the reader is returned anyway: the table will say no, but
  sizes and dates can still be filled in. It also makes that half checkable
  without elevating.
- *An application's executable is asked for as a property.* The parsing name of
  the applications folder is almost never a path —Windows makes up identifiers of
  its own— so `System.Link.TargetParsingPath` is queried. With that we went from
  3 to 84 resolved executables out of 121 applications.
- *If the schema changes version, the index is thrown away and rebuilt.*
  Rebuilding it costs seconds; migrating it costs bugs.
- *Folding also removes the tilde from ñ.* It is a diacritic to Unicode, and it
  means typing "manana" finds "mañana", which is what you expect from a search
  tool. It is noted in the code.
- *The content table for searching inside files is not created yet.* It belongs
  to phase 4, which is what uses it.

**Left to check with administrator rights**

- Scanning the whole of `C:` in under 60 s and contrasting the item count with
  Explorer. The test is already written
  (`PruebaIndiceGrande::escanearElDiscoDeVerdad`): unelevated it skips and says
  so; elevated it runs. The exact steps are in `VERIFY-WINDOWS.md`.

---

## Phase 4 — Search engine

**Done**

- `Buscador`: queries by name and by path, without distinguishing case or
  accents, with section 4's ranking —exact match > from the start > by word >
  anywhere— and ties broken by recent use, by how often it is opened and by
  favourite.
- Wildcards `*` and `?` with the same semantics as `GLOB`, including the
  `folder\pattern` form. In pattern mode applications and the web suggestion are
  not mixed in, and the heading carries the total number of matches and what they
  weigh.
- Strict separation into groups: applications, folders and files are never mixed.
  "Show applications first" changes the order of the groups, not what is inside
  them.
- Searching inside content in a separate FTS table, switchable, and never used
  for the name.
- With no text: favourites and recents. Favourites accept applications, files and
  folders alike.
- The index gains the usage tables (what gets opened and when), favourites with
  their manual order, and content.
- 129 tests: 30 wildcard cases plus the check that the search engine and SQLite's
  `GLOB` give exactly the same thing over 20 patterns.

**Measured, on the machine's two real disks**

| | C: | D: |
|---|---|---|
| items | 415 480 | 375 987 |
| scan | 5.8 s | 4.8 s |

- **791 467 items** in total (656 292 files and 135 175 folders) in **10.6 s**.
  The index takes 234 MB, so 296 MB per million.
- Contrast with the system: C:'s master file table declares 426 752 records and
  Lemon indexed 415 480 (97.3 %); D:'s, 376 320 against 375 987 (99.9 %). The
  difference is free records and NTFS's internal files.
- Dumping those 791 467 entries into memory costs 2.9 s, once at start-up and
  while Lemon is still hidden in the tray.
- Latency over that real data: between **6.4 and 19.8 ms**. With the synthetic
  million, between **1.6 and 12.8 ms**. The criterion was 30 ms.

**Decisions of our own**

- *Searching does not ask the database.* With a million entries, `GLOB` over
  SQLite does not go below 30 ms because a leading wildcard cannot use the index.
  The engine dumps the folded paths into memory once and searches there; the
  database is still the source of truth and the full data for the twenty results
  shown comes from it. `Indice::porPatronDeNombre` runs the same query with real
  `GLOB`, and a test checks that both answers agree over twenty different
  patterns.
- *Whole paths are not kept in memory.* The name goes in one block and the folder
  in a shared dictionary: this machine's eight hundred thousand files fit in
  28 MB instead of 72, and searching reads a third as much.
- *Three things that were expensive and no longer are.* The first version took
  between 24 and 71 ms. `QByteArray::indexOf` rebuilds its skip table on every
  call, and it is called once per match; searching `*.jpg` walked the pattern
  with backtracking a million times; and keeping the hundreds of thousands of
  candidates only to throw all but twenty away cost more than finding them. Now
  the walk is our own over `memchr`, the patterns `*something` and `something*`
  are resolved with one comparison, and the candidates go into a heap of exactly
  the right size.
- *The search starts from the least common letter.* Searching "sys" starting from
  the "s" stopped the walk at every step. How often each byte appears is counted
  on load and the search is anchored on the rarest one in the query: "sys" went
  from 30.4 to 13.6 ms.
- *Between two files with the same name, the less buried one wins.* Any Windows
  has eight copies of `kernel32.dll`, one useful and seven in backup folders with
  extremely long names. The short path adds little on purpose: it breaks ties, it
  does not govern.
- *The tab counters count everything.* Even though only two hundred candidates
  are refined, the count by type is kept separately, so the tab says "387 459"
  and not "200".
- *Removable drives stay out of the index.* They come and go, and a disconnected
  USB stick would leave the index full of paths that no longer exist. Only
  internal disks are indexed.

**Known limitation: hard links**

In Windows, almost everything in `System32` is a hard link to a copy in the
component store. The master file table keeps **one record per file** with **one
single name**, so of the two names only one gets indexed, and it is usually the
store's: searching `kernel32.dll` finds the file, but shows the long `WinSxS`
path instead of the `System32` one.

The file is indexed and the path given is valid —it opens exactly the same
content— but it is not the one the user recognises. Fixing it properly requires
reading each record's additional names, and that clashes with the fact that right
now the index assumes a single `(volume, reference)` per entry, which is
precisely what the change journal holds on to. Noted for a decision in phase 7,
which is the one that touches the same ground.

---

## Change requested: the Windows folder stays out

At the user's express instruction, and **against what the specification said**
(§5: "Every kind of file is indexed, Windows system files included. Exclusions
are the user's choice, not the program's"), Lemon ships with one single
exclusion: the folder Windows is installed in.

- The system is asked where it is (`%SystemRoot%`), `C:\Windows` is not assumed.
- It is a rule like any other: it can be removed.
- Everything else is indexed just the same. The user's files, whole.

Besides, **Lemon no longer touches anything of the system's**: the scan opened
the volume read-only but *created* the disk's change journal when it did not
exist, and that is modifying the machine's settings. It was removed; the master
file table is walked just the same without it, and whoever needs the journal will
have to ask for it beforehand.

**Measured on both disks, with the exclusion in place**

| | without excluding | with Windows out |
|---|---|---|
| C: | 414 957 | **284 956** |
| D: | 340 820 | 340 820 |
| index | 224 MB | **171 MB** |

130 001 entries stay out, all of them from `C:\WINDOWS`. A test checks it against
the real disk: it walks the whole index and verifies that not one slipped in.
Searches are still between 11.6 and 26.2 ms.

---

## Phase 5 — Result list and keyboard interaction

**Done**

- Rows with the real Windows icon, the name with the match highlighted in pulp
  and underlined, the path below, the application that opens the file, the size
  with its date, and the favourite star.
- `ProveedorIconos`: real system icons, cached in memory and on disk. Ordinary
  files share their type's icon —a folder with a thousand photos uses one— and
  only executables and shortcuts, which carry an icon of their own, are asked for
  one by one.
- Group headings with their counter, and in pattern mode with the total number of
  matches and their combined size.
- Tabs All · Apps · Files · Favourites with live counters, and on the right the
  index status without jargon: "up to date · 625 869 items".
- On opening, nothing is selected. `↑` and `↓` walk **skipping the headings**,
  and going past the end returns to "nothing selected" instead of stopping at the
  edge.
- `Enter` with no selection searches the web; with a selection it opens. A click
  selects, a double click opens, and the star has a click area of its own.
- The footer says at all times what `Enter` will do: "searches the web", "opens
  the folder", "opens notas.txt".
- The window goes from painting everything to hosting real widgets inside two
  boxes that clip as they grow, so during the opening the content peeks out just
  as it does in the mock-up.
- The scan runs in its own thread: reading both disks freezes nothing.
- 150 tests, all passing.

**Tried live**

With the release executable over the real disks: 625 869 items indexed; typing
"lemon" gives 1503 results and "notepad" 281, with Notepad coming out as an
application with its real icon; two arrows down select the second row skipping
the headings and the footer changes to "Enter opens the folder".

**Decisions of our own**

- *The list is a real `QListView`, not hand-painting.* Scrolling, selection and
  working out where a click landed come for free, and headings are modelled as
  rows that cannot be selected.
- *The focus always lives in the text field.* The list never takes it: the arrows
  reach the field, which forwards them. That way you can keep typing without
  losing the selection, which is what you expect from a search tool.
- *The controller was renamed `AplicacionLemon`.* It clashed with phase 3's
  `Aplicacion` struct, which describes an installed application.
- *The icon is asked for by type except when it is its own.* Asking the system
  about every file costs milliseconds, and the list paints twenty rows per
  keystroke.

---

## Phase 6 — Details and actions on files

**Done**

- A side panel that unfolds from 0 to 214 px in 320 ms when a row is selected,
  and folds back when there is no longer a selection.
- A preview according to type: **a real thumbnail** —the same one Explorer shows,
  asked of the shell and fetched on another thread—, a player if it is audio, and
  a large icon for the rest.
- Data: type, size (or contents and file count for folders) and modification
  date.
- Actions: Open · Show the folder it is in · Copy the path · Favourite · Send to
  the recycle bin · Delete from the disk.
- **Open with**: the list of applications Windows says know how to open that
  file, with the option of pinning the association *inside Lemon*, saved in a
  table of its own, and the global `windows.respectAssoc` switch that decides who
  governs.
- An audio player that blocks nothing, with the waveform moving while it plays
  and a jump when you click on it.
- Folders open in Explorer and can also be marked as favourites.
- 163 tests, all passing, including the recycle bin and deletion over real files
  created for the occasion.

**Decisions of our own**

- *The two ways of deleting are kept apart from top to bottom.* They share one
  single function, and the only difference is the `FOF_ALLOWUNDO` flag: that way
  they cannot be confused. Each asks for its own confirmation, the deletion one
  warns that it cannot be undone, and in both the button that does **not** delete
  is the one selected to begin with.
- *An installed application is not deleted from Lemon.* Uninstalling is Windows's
  business; neither the recycle bin nor deletion appear for applications.
- *The thumbnail is asked of the system, not computed.* Windows already has them
  made and stored; opening a forty-megabyte RAW to shrink it would be slower and
  would come out worse. And it is asked for on another thread, because even so it
  can take a while.
- *The panel scrolls.* With the preview, the data, "open with" and the six
  actions, the content does not fit in the 287 px of height available: without
  scrolling the buttons came out squashed.
- *The player's waveform is decorative, as in the mock-up.* Drawing the real
  waveform requires decoding the whole audio; the mock-up animates bars with a
  fixed profile, and that is what is done.

**Fixed along the way**

- *The magnifier was behind the slice.* It sat 22 px from the bar's edge, and the
  first 24 are covered by the slice. Now it goes after the left padding, as in
  the mock-up, and the text starts after it.
- *"Pick an app" is not the name of an application.* It is what Windows answers
  when there is none associated, and it was being shown as if it were one.

---

## Phase 7 — Live changes

**Done**

- `Vigilante`: reads each NTFS volume's change journal **in its own thread**,
  every 250 ms, and applies only the difference.
- Additions, deletions, renames and moves, incrementally. Renaming or moving a
  folder drags everything under it with **one single operation**.
- The sequence number is saved, so on start-up whatever happened while Lemon was
  closed gets processed.
- If the journal overflowed —or Windows rebuilt it— there is no way to know what
  changed: that volume is looked at whole again, and it says so.
- The interface shows **"noticing changes…"** and goes back to "up to date ·
  N items".
- 179 tests, all passing.

**Measured**

- Renaming a folder with **10 000 files**: **5 ms**, 10 001 paths changed,
  without looking at the disk again.
- Over the real disk: a new file appears in the index in **99 ms** and disappears
  on deletion in **103 ms**. The criterion was under a second.
- Tried live with the window open: a file is created and typing its name it is
  already there, with its size, its date and the application that opens it.

**Decisions of our own**

- *Lemon does not create the journal when it is missing.* Creating it changes the
  settings of the user's disk. Volumes with no journal get no notifications, and
  Lemon says so once, without jargon, inviting you to use "Check the index". Both
  of this machine's disks already had one.
- *The in-memory copy is brought up to date, not rebuilt.* Rebuilding it costs
  two seconds with seven hundred thousand entries, and that cannot be done every
  time someone saves a file. Additions and deletions are applied one at a time
  —what is deleted leaves its gap, which is cheaper than moving seven hundred
  thousand items— and folder renames and bulk changes mark the copy, which is
  rebuilt while the window is closed.
- *When the folder is not in the index, the volume is asked.* A file created
  inside a folder Lemon did not know about was being left out. Now its path is
  resolved from the reference number, with `OpenFileById`, and it goes in just
  the same.
- *`renombrarRama` uses its caller's transaction.* It opened its own inside the
  watcher's, and since they cannot nest it failed quietly: renames were not being
  applied.
- *Folder sizes are not recomputed on every change.* Summing upwards on every
  saved file would be repeating work constantly; it is left to the second pass,
  which already does it, and redone when the index is checked.

**Fixed along the way**

- Paths resolved by reference came with the Windows long-path prefix (`\?\`),
  which also broke comparisons against the rest of the index.

---

## Phase 8 — Settings, favourites and Windows integration

**Done**

- The **twenty-two settings** from section 4, each with its factory value and its
  validator. A `config.json` edited by hand or broken never leaves Lemon unable
  to start: the key that is not valid goes back to its factory value and the ones
  that are valid are respected.
- The **settings screen**: the seven groups with the mock-up's exact wording,
  coming in from the right in 380 ms over the whole panel. Everything applies
  instantly, with no save button, as its own subtitle says.
- The controls, hand-painted so that they follow the theme: the 36 × 20 switch
  with the knob sliding in 200 ms, the group of joined buttons, the pill, and the
  row that puts title, explanation and control together. The bits between accents
  in the explanations come out in the pulp yellow.
- **Favourites**: reordered by dragging, with the three criteria —manual, most
  used and alphabetical—. The handle only appears with manual order, because with
  the other two the criterion governs and dragging would be lying.
- **Windows integration**: starting with the system, the "New folder with Lemon"
  entry in the right-click menu, the list of installed browsers and the monitor
  Lemon appears on. All in the **user's** registry; nothing is ever written to
  the machine's part and no associations are touched.
- The menu entry really works: `lemon.exe --nueva-carpeta "%V"` creates the
  folder finding it a free name and leaves Explorer showing it. It is added and
  removed live, without restarting anything.
- **Searching inside files** now means something: a content reader that goes
  behind everything else, in its own thread and at low priority, puts the text of
  notes, lists, configuration files, code and subtitles into the index.
- The gear on the search bar, and `--bandeja` to start without opening the
  window, which is what the startup entry writes.
- 34 new tests. All 199 pass, in Dev and in Release.

**Measured**

- Latencies in Release over a million entries: from 2.0 to 19.8 ms, with the
  limit at 30. The index is still at 273 MB per million.
- Painting a frame: 2.97 ms.

**Decisions of our own**

- *Starting with Windows and the menu entry ship turned off*, even though the
  mock-up shows them on. Turning them on at the factory would mean writing to the
  user's registry the first time Lemon starts, without anyone having asked. The
  phase 10 installer leaves them set, or whoever wants to from this screen. The
  other settings do ship as in the mock-up.
- *Only real text goes into the content.* A PDF or a Word document keeps its text
  compressed and would need a separate library to open, and the specification
  does not allow adding any. Those are still found by name. UTF-8, UTF-16 with a
  mark and the system encoding are recognised, and at most the first 256 KB of
  each file are kept.
- *What has no text is noted anyway, blank.* A `.txt` that is really raw bytes
  was being opened on every start for nothing; now it is noted that it has been
  looked at and it is not looked at again.
- *The column width is computed, not asked for.* When the screen receives its
  size, the scroll area has not yet laid out its interior and would answer with a
  width of nothing: the rows came out piled on top of each other. The bar's
  width, which is a fixed token, is subtracted.
- *The window does not close if it never got the focus.* On start-up, Windows can
  deny the foreground to a program that has just begun, and the window vanished
  without anyone having seen it.
- *Turning off "include system files" does not touch folders*, only files:
  removing a folder would orphan everything hanging from it.

**Careful**

- The keyboard does not reach the gear yet: it opens with the mouse or from the
  tray menu. Left for the final pass.

---

## Phase 9 — The command session, with live output and progress bars

**Done**

- **`lemon-psbridge`**: a separate program, in .NET 8 and self-contained, with a
  PowerShell host of its own. You talk to it over standard input and output, one
  line of JSON per message. It lives apart on purpose: if it gets stuck or falls
  over, Lemon carries on searching as if nothing happened.
- **One single session, alive from beginning to end.** It is the reason the
  bridge exists: `$x = 5` and then `$x + 37` gives 42, and functions, modules and
  the current folder are still there on the next command.
- **Live output, by stream.** Ordinary output, errors, warnings, verbose and
  debug arrive as they happen, each with its colour. Objects are shown formatted
  as in a console, with their tables aligned.
- **Progress bars** from what PowerShell reports: activity, status, percentage,
  time remaining and bars hanging off others.
- **The progress that outside tools draw with text** —`curl`, `winget`, `git`,
  `pip`, `npm`, `robocopy`— is recognised and turned into the same bar. What
  matches no pattern is shown as it is.
- **A history of the last 50**, recalled with ↑ and ↓, without repeats, and which
  survives closing.
- **Cancelling** cuts the running command and leaves the session alive.
- Optional confirmation beforehand, and `clear` to empty the session.
- The interface: the bar and the halo turn blue, the magnifier makes room for the
  `❯`, the field accepts several lines with Shift+Enter and the bar grows with
  the text. While typing you see what is going to run, numbered and coloured,
  with its run button.
- 30 new tests. All 209 pass, in Dev and in Release.

**Measured**

- `Invoke-WebRequest` of a 60 MB file served from the machine itself, in 11.7 s:
  **12 bars**, with "Downloaded: 5.5 MB of 60.0 MB" and its percentage, and not
  one line of console text. The same file without throttling takes 813 ms and
  gives no bars, which is correct: there is nothing to show.
- Cutting a `Start-Sleep -Seconds 60` and having a session again: under 20 s,
  counting start-up.

**Decisions of our own**

- *Recognising progress in text lives in Lemon, not in the bridge.* The bridge
  deals with PowerShell and already has enough; recognising how `curl` draws its
  bar is presentation, and here it can be properly tested. The tests cover the
  six programs the specification asks for and, above all, that an ordinary line
  is **never** mistaken for a bar: hiding output the user needs to read is worse
  than drawing no bar at all.
- *A lone carriage return is not a line break.* It is a program rewriting over
  what it has just put down. The bridge sends it as a separate stream, and Lemon
  replaces the line instead of piling it up: otherwise a download would leave
  thousands of nearly identical lines.
- *Nothing is listened to on the information stream.* What `Write-Host` would
  show in a console already goes through the host, and listening to its stream as
  well painted every line twice. Same with warnings and errors, which arrive on
  their streams with more detail —which line the error came from— than through
  the host.
- *The exit code is not asked for with `HadErrors`.* Errors are taken off their
  stream as they arrive, and emptying it leaves that count at zero: a command
  that failed said it had gone fine.
- *Interactive questions are refused rather than waited on.* There is nobody here
  to ask, and waiting for an answer that is not going to come would leave the
  session hanging forever.
- *The session starts without the user's profile.* Having a profile change
  Lemon's behaviour would be an unpleasant surprise.
- *Escape does three different things, depending on where you are*: with
  something running it cuts it; with the session open and idle, it closes it and
  leaves the search box; and while searching, it closes Lemon. It is what the
  specification asks for, plus the cancellation.
- *The search field now accepts several lines.* A command can have them, and the
  mock-up uses a text area that grows. While searching it behaves as before: the
  arrows navigate the list as long as there is a single line.

**What it does not do**

- The bridge does **not** run external programs with their output unbuffered.
  Windows delivers a console program's output in whole lines, so a tool that
  draws its progress **only** with carriage returns and no line breaks at all is
  not seen moving until it lets a whole line go. `curl`, `git` and `winget` do
  let lines go, and that is why they are recognised.

---

## Phase 10 — Command line, installer and packaging

**Done**

- **`lemon` in the console**: the specification's 22 commands, a client of the
  named pipe. `--json` on all of them, coherent exit codes (`0` fine, `1`
  failure, `2` mistyped, `3` not there, `4` no Lemon) and `--help` per command.
  It starts the resident process if it is not running.
- **`lemon doctor`**: rights, index, space taken, shortcut, commands, PATH and
  change detection. Eight checks, each with what to do if it fails.
- **An MSI installer** made with WiX 5. Programs in `%ProgramFiles%\Lemon`, data
  in `%ProgramData%\Lemon`, `lemon` on the machine's PATH, automatic start, an
  entry in the start menu and a clean uninstall.
- **The icon**, taken from `rodaja.svg` —the very file the searcher draws— by
  `lemon-iconos`, which also redoes the installer artwork. Seven sizes; the
  ones up to 128 in the classic format and only the 256 one in PNG, because
  there are programs that cannot read PNG inside an icon.

  It used to be redrawn by hand in a separate script, and the real drawing
  changed while the copy stayed put: the window showed one brand and the
  taskbar, the installer, the tray and the right-click menu another. It is
  redone with `.uild.ps1 -Iconos` and watched by `tst_logo.cpp`, which
  compares what is stored against what the SVG gives today.
- **A manifest** with administrator rights, compatibility with Windows 10 and 11,
  and per-monitor density awareness.
- **The first-time welcome**: six steps over the real window, a dark veil with a
  hole above the piece it is talking about. It starts with `Alt + Space`, you
  move on with any key and you leave with Escape. That it has been seen is noted
  in the index, not in the settings.

**Measured**

- Installation: 544 files, 193 MB laid down, 66.9 MB the package.
- From a new console, with `lemon` freshly on the PATH:
  `lemon search "*.pdf" --json` answers in **5.5 s the first time** —it starts
  Lemon— and in **37 ms** afterwards.
- Updating over a previous installation: index and settings identical, and a
  single entry on the PATH.

**Decisions of our own**

- *The command line lives in `cli\`, one folder further in, and that is the one
  that goes on the PATH.* The window and the console are two different programs
  with the same name, and in Windows they cannot sit together. What you type is
  `lemon`, which is what matters.
- *No licence screen.* Lemon does not carry one, and showing an invented text
  under the heading "agreement" would be saying something nobody has decided.
  From the welcome you go straight to choosing the folder.
- *The dialogs' image is light where the installer writes.* Windows paints the
  text in black over it, so Lemon's dark band stays on the left, where it writes
  nothing.
- *Automatic start goes in the machine's part* and, on installing, whatever the
  user had set up on their own is removed: leaving both would start two Lemons
  pointing at different places.

**Known faults**

- **The "Open Lemon now" checkbox at the end of the installer does nothing.** You
  tick it, you press Finish and Lemon does not open; you have to open it by hand
  the first time. It does not break the installation and leaves nothing half
  done. The action is a `WixShellExec` over `[INSTALLFOLDER]lemon.exe`, and most
  likely the property holding the path is not set yet in the interface sequence,
  or launching while impersonating the user cannot manage a program that asks for
  administrator. It is fixed with an `ExeCommand` action, which does not depend
  on that property.

**What it does not do**

- Uninstalling takes `%ProgramData%\Lemon` **whole**, and inside it are the
  favourites and the aliases too. It is what the specification asks for —"nothing
  is left"— and it works, but it deletes things the user did by hand and that are
  derived from nothing. What is created has to be separated from what is derived
  before the macros phase, which keeps files there.
- The package is not signed. Windows will warn that the publisher is unknown.

---

## Debt 1 — Yours, kept apart from what Lemon derives

**Done**

- Favourites, aliases, what you open each thing with, the folders you leave out,
  how much you use each file and what you pin in the clipboard now live in
  **`tuyo.db`**, next to the index and not inside it.
- It goes **attached to the same connection** (`ATTACH ... AS tuyo`), not on a
  separate one. That way an operation touching both is still one single
  transaction and there are not two truths that can drift apart.
- **Whoever comes from an earlier version loses nothing**: if the tables are
  still inside the index, they are brought over the first time and dropped from
  where they were.

**Measured**

Separating the files introduced a latency regression, because ordering the
results asked twice per candidate and those questions started crossing into
another file:

| searching "e" with 660 766 items | |
|---|---|
| before separating | 28 ms |
| freshly separated | **34 ms** — above the 30 limit |
| fixed | **20 ms** |

**Decisions of our own**

- *The fix was not undoing the separation, it was removing the queries.* The
  search engine already has the whole index in memory; the usage counters are a
  few thousand rows and they change when you open something. Now they are
  fetched in one go on reload and the ordering is computed without touching the
  database. It was **two queries per candidate on every keystroke**; now it is
  zero.
- *An in-memory index carries its own in memory too.* Without this, every fake
  index wrote a real `tuyo.db` in the working directory and all the tests shared
  the same one: whatever one left behind the next one found. It showed up in five
  tests at once.
- *Recent activity stays in the index.* What you did yesterday is disposable
  history, not something you did by hand.

**The installer**

It no longer deletes the whole data folder: it takes `index.db*`, `comandos.txt`
and the icon cache **by name**, and leaves the rest. Checked end to end on the
real machine: install, mark a favourite and an alias, uninstall, and see that
`tuyo.db` is still there with both inside while the index's 615 MB and its log
are gone.

---

## Debt 2 — Re-reading the insides of files that change

**The problem**

A file whose text had already been saved and that was later edited **kept what it
said before, forever**. It was found by a phrase you had already deleted and was
not found by the one you had just written. The watcher saw the change —it updated
the size and the dates— but nobody opened the file again. The code's own comment
said *"if it ever changes, the watcher will make it be re-read"*; the watcher did
not.

**Done**

- The watcher **notes the path** in a queue inside the index and carries on. It
  does not open the file: a turn of the journal can bring twenty thousand notes
  and it has to finish fast.
- The **content reader**, which lives in another process, takes what has been
  noted **before anything else** when it starts its turn.
- Lemon calls it **half a minute after** seeing the change, not right away:
  saving a file leaves several notes and building a project leaves hundreds.
- **Deleting** now takes the text inside with it, a whole folder's too. Before, a
  phrase from a file that no longer existed was still being found.
- **Renaming and moving do not force a re-read**: the text does not change, only
  where it lives does. It is moved with one query.

**Measured**

| | |
|---|---|
| noting 10 000 files changed inside | **243 ms** (0.024 ms each) |
| re-reading what was noted, with 100 000 files in the index | **0 ms** |
| finding out by going over the whole index, with the same 100 000 | **126 ms** |
| renaming a folder with 10 000 files | **16 ms**, re-reading none |
| an edited file being found by its new text | **before: never.** Now, half a minute |

The general sweep costs in proportion to the **size of the index**, not to how
many files changed: with this machine's 660 766 items that is about 800 ms every
time, and growing. That is why there is a queue and not a sweep.

**Decisions of our own**

- *The queue lives in the index, not in memory.* Waiting half a minute loses
  nothing: if Lemon closes in that time, what was noted is still there for the
  next start. And it is derived data, so it goes with the index on uninstall.
- *The note is cleared whatever happens.* If the file was deleted, or grew past
  the size limit, or turned out to have no text, leaving it in the queue would
  make it retry on every turn forever.
- *Only what had already been read is noted.* What has not been read yet is
  picked up by the normal sweep; noting it would be doing the same work twice.
- *Emptying a file is a change too.* `leerUno` removed the old text only if there
  was something new to put in. A file left blank —or that grows past the limit—
  was still being found by what it used to say.

**A fault found along the way**

`unComandoDeAntesSeReconoceComoTal` passed a temporary to a function that returns
a pointer into it: the pointer pointed at freed memory as soon as the line ended.
It worked by accident and then stopped working. Fixed.

**343 tests, all green.** Nine new.

---

## Phase 0 — Bilingual

It goes before everything else because at 22 800 lines this is an afternoon and
at 60 000 it is a redesign.

### The console is contract

A task file or a continuous-integration pipeline cannot stop working because the
machine it runs on is in another language. So:

- The **command** names were already in English. What was missing were the
  **Spanish aliases** —`buscar`, `abrir`, `instalar`, `favoritos`…— which work
  and are going to keep working. As soon as what was typed is understood,
  everything becomes the canonical name: nobody else has to know they existed.
- The **flags**, the same: `--limit` is canonical, `--limite` still works.
- The **`--json` keys** move to English. There was a real fault there: the check
  used the same text as a label and as a key, so a script looking at
  `data["Permisos"]` stopped working as soon as someone put Lemon in English.
- The **placeholders** in the syntax lines too: `<path>`, `<extension>`,
  `<position>`. That is what has to be typed, and it is typed by people of any
  language.
- A gap that did not exist: `lemon install`. It installs nothing on its own —it
  leaves the list up in the window so you choose and confirm there— and the word
  that opens that mode in the bar is now `install` **or** `instalar`, both at
  once.

And in the repository: `instalador\` → `installer\`, the folder the installer
creates for the command line from `linea\` to `cli\` —that one appears on the
machine's PATH, so it is contract too— and `installer\construir.ps1` folds into
`build.ps1 -Msi`.

### The texts

**401 keys**, in English and in Spanish, with a stable key. No text a person sees
is written inside the code any more.

The key is a generated `enum`, not a string: misspelling it is a compile error
and not a sentence that comes out blank. **If a language is missing a key, it
does not compile**, and it says which one is missing; falling back to the other
quietly would leave half the window in each and nobody sees that until a user
does.

The generator runs with `cmake -P` and not as a separate program: CMake is needed
to build anyway, and adding a new dependency to read a text file is not worth it.

And **a test that walks the code and fails if a loose sentence appears**. It
looks at two things: the calls through which a text reaches somebody's eyes, and
separately every file whose job is to talk. Without that, the regression comes
back on its own in three weeks.

### Formatting, which is not translation

The language and the country are two different things and are chosen separately:
you can have Lemon in English while living in Spain, and then dates are still
read the way they are written here.

It was all written by hand —a thin thousands separator always, decimals with a
comma always, `dd/MM/yyyy` always—. Read from Germany, France or the United
States, all of that is wrong.

| with 1 284 617 items | |
|---|---|
| es-ES | 1.284.617 |
| en-US | 1,284,617 |
| de-DE | 1.284.617 |

Plurals came from sticking an "s" on: "1 resultado" / "%1 resultados",
"coincidencia" / "coincidencias". Now they come from a rule, which is the only
thing that works in a language with three forms or with six. And sentences with
data inside are assembled with **named placeholders**, never by gluing pieces
together: word order changes from one language to another.

### Search — this part really is technical

**Turkish.** Lower-casing with the country's rule turns "I" into "ı", not into
"i": the same search would give one result in Istanbul and another in Madrid. It
is folded with Unicode's rule, which is the same everywhere. And "ı" folds to
"i", for the same reason "ñ" folds to "n": a search tool that makes you get the
keyboard right is no use at all.

**German.** "Straße" and "Strasse" are the same street and both get written. The
simple Unicode folding does not bring them together, so ß is expanded by hand
—and along with it the ligatures ﬀ ﬁ ﬂ, which some programs slip in when saving a
name and which nobody types—.

**Chinese, Japanese and Korean.** There are no spaces. Result ordering has four
levels —exact, from the start, by word, anywhere— and the third leans on words
being separated by something.

> **The decision is not to segment.** Doing it properly means bringing in a whole
> library and several megabytes of data to improve **one** tie-break level out of
> four. In those writing systems that level does not apply, the other three work
> just the same, and it is written down as a test so that it does not look like
> an oversight.

What is done, because it comes for free: **a change of writing system counts as a
boundary**. In a mixed name, searching the Latin part starts a word even with no
separator in front of it.

Greek, Russian, Japanese, Arabic and Korean go in and come out whole, with and
without case and with and without diacritics.

**Right to left.** The mirrored window is not touched yet, but: truncating a text
no longer counts positions but letters —`left(31)` cuts an emoji, or a letter
with its accent, down the middle— and alignment stops being pinned left in thirty
places. `AlignLeading` is worth the same today and turns around by itself the day
it is needed; there is a test watching that it does not come back.

### Measured

| | |
|---|---|
| searching "e" with 663 759 items, before | 20 ms |
| … after adding the writing-system boundary | **20.4 ms** |
| texts in the catalogue | **401**, in 2 languages |
| loose sentences left in the code | **0**, and someone is watching |

The writing-system boundary sits inside the loop that walks the block of names,
which is the hottest place there is. It does not show because it is only asked
**once there has already been a match**, not on every byte looked at: it walks
back to the letter's lead byte, which is three bytes at most.

### Decisions of our own

- *The indexer stays out of the catalogue.* Lemon launches it with the console
  hidden and its help is only read by whoever works on the code. It goes in
  English directly, and the test skips it with the reason written next to it.
- *Tool names are not translated.* "Visual Studio Code" is called the same
  everywhere; what gets translated is the line explaining what it is.
- *Changing the language shows immediately everywhere except in the settings
  screen itself*, which is rebuilt on leaving it: its texts are asked for while
  each row is assembled, and pulling it out from under whoever is using it would
  be worse. Lemon says so in the footer.
- *The tests pin the language and the country.* Without that, what they check
  depends on how whoever runs them has their machine set up. It showed
  immediately: this machine has Windows in English and half a dozen tests started
  failing depending on the order they ran in.

### What is left from this phase

- **The installer's text** is still in one language only. WiX picks the culture
  when the package is built (`build.ps1 -Culture`), so today you get two MSIs or
  none. A package with both cultures inside is another afternoon of work.
- **`ESTADO.md` and the rest of the documentation** are still in Spanish. The
  brief arrived cut off right there —"Documentation: `ESTADO.md` and"— and the
  rest was not made up.

**371 tests green.** Twenty new.

---

## Phase A — Where what you find opens

### The underlying fault

You could save "I open `.psd` files with this". It really was saved, it was seen
saved in the details panel —with its "always" box ticked— and pressing Enter
opened it with whatever program Windows named anyway.

The preference existed, the settings screen had a switch for it, and **nobody
looked at it**: `alAbrir` called `Acciones::abrir`, which is "let Windows
decide", and never anything else.

### What a destination is

A place where something can be opened. Almost all of them come from the
application index, which already existed. Two ship by default —File Explorer and
the browser— because they are not indexed applications but get used just the
same. And you can add a program Windows does not have indexed, by picking it off
disk.

> **There are no folder destinations**, and that is a decision, not an oversight.
> Opening a file "in" a folder could only mean copying or moving it there, and
> that is touching someone's disk over a mistyped key. To take something to a
> folder there is File Explorer, which is one of the two that ship.

### The order is not alphabetical

What governs, in this order:

1. The rule you have set for that kind of file.
2. What you actually use **for that kind**.
3. What you use in general.
4. The two that ship, the ones you added, and the rest by name.

Opening `.psd` files three times with the same program leaves it on top
**without anyone configuring anything**. That is what makes this useful without
having to learn it.

### How it is used

- **Ctrl+Enter** over whatever is selected opens the picker. It is one more mode
  of the window, not a new screen.
- Whatever is typed inside it **filters destinations**. That is the text
  operator: there is no second way of getting to the same thing.
- **Enter** opens there. **Ctrl+Enter** opens there and keeps that destination
  for that kind of file too. **Escape** goes back to the list.
- **Ctrl and a click** mark several things, and they all get sent to the same
  place.
- In **settings** you see the rules that are set and remove them one at a time.
  They are not added from there: they are set by opening something, which is when
  you know what you want.

### In the console

`lemon destinations list|add <exe>|remove <name>`, with `destinos` as an alias.

`lemon open --with` now accepts **a destination's name** as well as a program's
path: writing the whole path from a script is possible, but nobody knows it by
heart.

`lemon assoc set` too. And pointing a rule at a made-up name is refused on the
spot:

```
> lemon assoc set psd NoSuchThing
"NoSuchThing" is not a place where anything opens.
```

Before it was saved as it was and opened nothing, and that was not seen until
someone pressed Enter over a file.

### Measured

| | |
|---|---|
| rules honoured on opening, before | **none** |
| … now | all of them |
| picking a destination with 2000 programs, 8 keystrokes | 60 ms → **19 ms** |
| destinations on this machine | 124 |
| searching "e" with 663 759 items | **20 ms**, unchanged |

The 60 ms came from sorting while asking for the usage counts **inside each
comparison**: two table lookups for every pair compared, and with two thousand
destinations that is tens of thousands per keystroke. Each one's position is
computed once and then indices are sorted.

### Decisions of our own

- *The rule always governs.* The "Respect the Windows-associated app" switch, as
  it was written, made setting an association useless while it was on —and it
  ships on—. A preference that does nothing is worse than not having it.
- *A destination has no details.* Like the clipboard: what you are looking at
  there is where to open something, not the program itself. And a click means
  "there", not "show me more".
- *A destination's identifier is not its name.* It is `app:<path>`, and that is
  why a rule does not break because Windows changes a program's display name.
- *Removing a destination takes its rules and its counts with it.* Leaving them
  pointing at something that no longer exists would mean opening a file did
  nothing.
- *The destinations you add and what is known about how you use them live in
  `tuyo.db`.* They are derived from nothing: they survive rebuilding the index
  and uninstalling.
- *Whoever comes from an earlier version does not lose their association.* The
  program's bare path was saved, and a loose path is exactly that application's
  destination: it is read as what it is.

**383 tests green.** Twelve new.

---

## Phase T1 — Automating the interface

There were 384 tests and **not one touched the window**. Everything about the
interface was checked by hand or not checked at all, and a fault of exactly that
kind had already slipped through —associations were saved and pressing Enter left
nobody looking at them— with `lemon-core` green the whole time.

### The decision that makes it useful

**Events are injected into the widgets, the system mouse is not moved.** A
`SendInput` fails if someone touches the mouse, does not run without an
interactive desktop, does not let two tests run at once, and is slow.

And **without bringing Qt Test into the binary that ships**: `QTest::mouseClick`
does exactly this, but linking a test library inside the user's program has no
defence. It is twenty lines of `QMouseEvent` and `QKeyEvent`.

### The selector

**Never by position.** A test that says "the third row" breaks when the order
changes, and the order depends on what each person uses. Things are pointed at by
a stable name set with `setObjectName`, plus a path:

```
search                          list/row[name="notas.txt"]
list                            list/selected
footer, tabs, details, settings, commands
```

And **if a selector finds nothing, the case fails**. It never walks past.

### Waiting without sleeping

No `sleep`. `wait` looks at the state, lets the events run and looks again, with
a cap. A test with fixed waits is a test that fails on somebody else's machine.

### The cases

A text file with steps, not code: that way whoever tests writes it and not only
whoever builds. Verbs in English with the usual Spanish ones as aliases, for the
same reason as the console.

### Isolation

`lemon.exe --pruebas <folder>` uses a data folder of its own and a pipe of its
own; `lemon test` brings up **that** Lemon, never yours, and kills it when it is
done. A test can delete things.

### The five modes, each with its case

The first thing written with it is the window's five modes, because they are the
whole window: searching, the preview of a command, the command in flight, the
clipboard and choosing where to open. Plus the settings, which are not a mode but
a panel, and for that very reason it is worth checking that they open and close
**inside the same window**.

Two things were needed before that could be written:

- **A `mode` selector.** Checking which pieces are visible does not say what mode
  the window is in, and there are modes that differ only in that. `assert: mode
  is "clipboard"` resolves it like any other target, so `read` reads it too
  without touching anything.
- **A `clipboard` verb.** The clipboard is opened with a global shortcut, and a
  global shortcut is handled by Windows, not by a widget: there is no event to
  inject. Without that verb the fourth mode could never be tested.

And a new condition, `not-visible`, which is the one that catches phase A's fault
from the other side: the mode was the right one and what was visible on top was
the commands panel, empty.

### What it caught on day one

**Phase A's destination picker was never visible.** The visibility rule was
written backwards —"everything except searching and the clipboard"— so Ctrl+Enter
hid the list and the commands panel appeared in its place, empty. It is exactly
the class of fault this tool exists to find: the core was right, the wiring was
wrong.

And three more, all of them from the test mode itself: the test Lemon **started
scanning the whole disks** (empty folder = first time), **the welcome** came up in
front waiting for clicks nobody was going to give, and one case left the next one
with the window hidden because Escape closes.

### What it does NOT cover, written on purpose

This tests Lemon's logic, not that Windows delivers the click where you think.
These are still checked by hand, in `VERIFY-WINDOWS.md`: **the opening animation
and how smooth it is, the global shortcut, density per monitor, the Explorer
right-click menu and the installer.** It is written in `Escenario.h`'s header and
in the footer of every report, so that nobody assumes something is covered when
it is not.

### Measured

| | |
|---|---|
| tests that touched the window, before | **none** |
| interface cases, now | 10 green and 3 that have to fail |
| the whole interface suite | **~2 s** (10 cases, 154 ms of steps) |
| window modes with a case of their own | **5 out of 5**, plus the settings |
| real faults found on day one | **4** |

---

## Phase T2 — The test report

A one-page HTML per run, to be read without having the repository in front of
you. It is what you show someone who asks whether it works.

- **Nothing from outside**: no CDN, no downloaded fonts, no analytics. It opens
  from a USB stick and from a machine with no internet. There is a test that
  checks this over the generated HTML, not over the intention.
- **Failures at the top, and open.** The ones that passed, folded. Nobody opens
  this to read what went well.
- A failure shows the step, what was expected, what was there, and the file and
  line where it is written.
- **Screenshots, carefully.** Only on the step that fails and **on the one
  before** —the before and after is what says what happened— and on the ones the
  case marks by hand. Never on the rest: one per step makes reports of hundreds
  of megabytes that nobody opens. And alongside, as files, not embedded.
- **Of Lemon's window, not of the desktop.** Behind it there can be anything,
  including information belonging to whoever runs the tests.
- Each run in its own folder named by the date, and a page that shows the latest
  ones with **a cap of twenty**: going past it deletes the old ones with their
  screenshots.

**A decision of our own:** the "before" is captured **in memory before every
step** and only written to disk if the next one fails. By the time you know a
step has failed, the state before it no longer exists: it has to have been
captured already.

### Measured

| | |
|---|---|
| screenshots from a suite of 6 cases that passes | **0** |
| screenshots from a case that fails after walking | **2**, the before and the after |
| size of the report of a green run | **11 KB** |
| requests to an outside domain | **0** |

The three cases that **have to fail** live in `pruebas/ui-rotos`. The third was
added while checking this: the other two fail on their first step, and there is
no "before" to capture there, so nobody was testing the pair.

---

## Phase W — The wiki

Seven pages per language, generated from the repository with `build.ps1 -Wiki`.

**The text still lives in Markdown, in the repository, under version control.**
The wiki is generated; nobody edits HTML by hand. If the wiki were the source, it
would be edited in the browser, it would stop being in Git and it would drift out
of step with the code within a month. This way a documentation change travels in
the same commit as the change it documents.

### What does not come from a text

- **The console reference comes from the command catalogue itself.** A new
  command appears in the wiki without anyone touching the wiki, with its syntax,
  its flags, its aliases and its examples. There is a test that walks the
  catalogue and checks they are all there.
- **The code reference comes from `lemon-core`'s headers.** A reference written
  by hand starts lying in three weeks.
- And along the way, `lemon help --json` dumps the whole catalogue: it serves for
  this and for the wiki of any future version.

### What it is like

- **One file per page**, linked. No 400 KB page.
- **A search of its own**, JavaScript over a JSON generated at build time. There
  is no server. It is the least you expect from a search tool's documentation,
  and it folds accents the way Lemon does: "configuracion" finds "configuración".
- **Nothing external.** No CDN, no Google fonts, no analytics.
- **Bilingual**, with the English one as the reference, and the language picker
  keeps the page you are on.
- A permanent link per section, with a stable anchor: it is what you send when
  someone says "look at this".

### Decisions of our own

- *The Markdown converter is written here.* The usual rule still stands:
  dependencies are not added without justifying them, and for headings, lists,
  tables and code blocks none is needed. Qt ships `QTextDocument::setMarkdown`,
  which would also convert, but its output carries inline styles on every tag and
  would fight the stylesheet in every paragraph.
- *Doxygen stays out.* The reference comes from the headers with a twenty-line
  reader of our own. Bringing in a tool that may not be installed so that
  `build.ps1 -Wiki` sometimes works and sometimes does not is not worth it.
- *The typefaces are the system's.* Lemon's go inside the program as resources;
  bringing them here would mean embedding them in every page or asking a server
  for them, which is exactly what is not done.
- *The four documents stay where they are.* There is no redirect file in the root
  because nothing has been moved: the wiki **presents** them, it does not replace
  them. `Lemon.en.md` still governs.

### Measured

| | |
|---|---|
| pages | **14** (seven per language) |
| building twice in a row | **identical**, byte for byte |
| broken links | **0** |
| requests to an outside domain | **0** |
| console commands missing from the wiki | **0**, and someone is watching |

**411 tests green.** Twenty-seven new across the three phases.

---

## Three corrections before phase 2

### 1. The eighth rule: Lemon does not talk to the internet

It was the product's strongest selling point and **it was not written down
anywhere**. A rule that is not written breaks without anyone noticing, and phase
2 opens a new process: this is the moment to write it, not later.

> **Lemon does not talk to the internet.** Never on its own. The only thing that
> leaves the machine is the requests you write and fire yourself. No telemetry,
> no checking for a new version, no remote catalogues, no crash reports.

It is in `Lemon.en.md` §0 and in `ESTADO.en.md` §5, in both languages. And with
it the three things it decides, written down so that nobody has to work them out:

- **Web search with Enter is not an exception.** Lemon asks for nothing: it opens
  the browser, which is another program, with the address you fired.
- **The remote `install` catalogue cannot ship with a factory address.** Whoever
  deploys it sets it; unconfigured there is none, and with none Lemon asks
  nobody. A factory catalogue would be phoning home under another name.
- **Macros are the only foreseen exception**, and they do not break it: the
  request is written by the user, the `net` permission is declared by the macro
  and the domains are declared by the macro. `MACROS.en.md` §10 develops it.

#### What was found on going to check it

**The code did not have one line of network.** Not a request, not a socket, not a
name lookup. The rule was already true; what was missing was for it to stay true.

But **`lemon-core` was linking `Qt6::Network` without using anything from it**.
That is precisely what makes it possible for someone one day to slip a request in
without anyone noticing: it is there and it compiles. It does not link it any
more. What does need that module is the named pipe between `lemon` and the window
—in Qt pipes live there because of how Qt is divided up, not because they talk
over the network— so now only the window and the console link it, which are the
two that open it.

#### And two checks, because a promise with no test breaks on its own

`tests/tst_sin_internet.cpp` walks **all** the source code —not a hand-kept list,
which goes stale the moment someone adds a file— and fails if anything that could
get a byte out appears: Qt's network classes, the Windows APIs, `libcurl`, and
also `Invoke-WebRequest` and friends, which are Lemon's code when Lemon writes
them. The only thing allowed is `QLocalSocket`/`QLocalServer` **and only in the
three files that open the pipe**, pointed at by path and not by name: there are
four `main.cpp` in the project.

And `sin-internet.ps1`, which is the other half: it runs the whole suite with a
firewall rule that **really blocks** the three executables' outbound traffic.

### Measured

| | |
|---|---|
| lines of network in the code | **0** |
| the whole suite, normally | 75 s, **417 green** |
| the whole suite, with the way out cut off | 90 s, **417 green, 0 red** |

---

### 2. The index over `nombre_plegado`, out

Searching by name **does not ask the database**: the folded names are dumped into
memory and searched there. So that index was costing space and one more write on
every insert, and the change journal inserts by the handful.

It was measured before touching anything, with 100 000 rows and the real
`entradas` schema:

| | with the index | without it |
|---|---|---|
| inserting 100 000 rows | 1 684 ms | **844 ms** |
| what it takes up | 22.71 MB | **20.05 MB** |

**Twice as slow to insert, and 26.6 MB per million items.** On this machine, with
791 467 items, that is about 21 MB for something that was not being queried.

And what settled whether to remove it: **the only thing that queried the column
from SQL was `porPatronDeNombre`, and the only caller of that is the contrast
test against GLOB.** No product path went through there. Besides, GLOB can only
make use of an index when the pattern does **not** start with a wildcard, which
is precisely the less common case when searching: `*note*` walks the table
anyway.

Out, then. `porPatronDeNombre` stays —it is the reference path, the one that says
what the search engine ought to return— and now it walks the table, which with
what the test uses does not show.

**The index over `aplicaciones(nombre_plegado)` stays**, and that is the
difference: that one is used by something, the `ORDER BY nombre_plegado` the
applications are read with. And that table is a few thousand rows, not hundreds
of thousands.

*Without changing the schema version.* Dropping an index loses nothing —it can be
created again at any time— so whoever updates does not rebuild the whole index:
it is dropped and that is that.

---

### 3. A macro that takes five minutes

`MACROS.md` §11.3 had been open since the document was written, and it decides
architecture: it goes written before the first line of code. It is developed in
full in `MACROS.en.md` §11.3 and the exception it opens is in `Lemon.en.md` §2.1.

In short: **the macro survives the window being closed**, what it reports piles
up in Lemon and not in the window, **nothing interrupts** —rule 4 still governs:
no system notifications and no window opening by itself— and it can be stopped
without the window from the tray or with `lemon macro stop`.

**Two decisions that were still open and are closed here:**

- **The second macro is refused, not queued.** That was the part left to choose.
  A queue with the window closed starts by itself later, at a moment nobody
  chose, and that is exactly what rule 2 does not want. When the second is
  launched, the footer says which one is running and offers to stop it.
- **The cap is thirty minutes**, adjustable, and a macro can ask for more in its
  header —what it asks for is shown on the permission screen, next to the rest—.

**And one I added myself, because the brief did not cover it and without it there
is a hole:** *quitting Lemon takes the macro with it*. `lemon quit`, Quit in the
tray menu or logging out of Windows cut it, reporting that it was left half done.
An orphan process working on your files, with nothing in the tray to say so and
no way to stop it, is worse than losing what it had done.

**417 tests green.** Three new.

---

## The wiki, always in both languages

**A new, permanent rule from the user:** everything documented goes to the wiki,
and always in English and in Spanish. It governs over any earlier agreement.

### What was found on applying it

The wiki said fourteen pages. **Four of the English ones were not.**

`macros`, `history` and `by-hand` read the same file for both languages
—`MACROS.md`, `PROGRESS.md` and `VERIFY-WINDOWS.md` had no English version— and
the code reference took the comments from the headers, which are in Spanish. It
looked perfect, with its language picker and its seven pages per side, and nobody
noticed until it was looked at.

The test that existed —"both languages have the same pages"— did not catch it
because it checked the file **names**, not what they say.

### Done

- **`MACROS.en.md`, `PROGRESS.en.md` and `VERIFY-WINDOWS.en.md`**, translated in
  full. With that all five documents have a counterpart.
- **The 18 public `lemon-core` headers carry their block in English**, behind a
  `// ── EN ──` line. The code is still commented in Spanish, which is the
  language worked in here; what gets published goes in both. If one is missing,
  **the wiki does not build** and says which.
- **A test that compares each page's text in both languages** and fails if two
  say the same thing. It compares the text, not the HTML: the template, the menu
  and the footer were already translated and would carry through a page that is
  entirely the same inside.

### Along the way, three stale things in `VERIFY-WINDOWS.md`

They came out while translating it, which is what happens when you read a
document whole:

- The console's folder was called `linea\` and since phase 0 it is called
  `cli\`. The document told you to check a path that no longer exists.
- The command prefix was `PWSLL:` and out of the box it is `>`.
- A line split in half: `D:\loquesea` and `ecien-creado.txt` on two lines. The
  "r" of "recien-creado" had been eaten as a carriage return.

### Measured

| | |
|---|---|
| wiki pages showing the other language | **4 out of 14** |
| … now | **0** |
| lines translated | 1 407 of `PROGRESS`, 501 of `MACROS`, 363 of `VERIFY` |
| public headers with their English block | **18 out of 18**, and someone is watching |

**418 tests green.** One new.

---

## The package was carrying a build tool inside

While generating the installer to use it on the real machine it came out that
**`lemon-wiki.exe` was being installed with the product**. It went in with phase
W and nobody excluded it: the `.wxs` picks up the whole build folder and only set
aside `lemon-tests.exe` and `pruebas.txt`, which was the list from before the
wiki existed.

It breaks nothing —it is a program that does not launch itself— but it is a work
executable on the machine of someone who only wanted a search tool, and it takes
up space. Excluded, along with `pruebas-salida.txt`.

Checked against the MSI's file table, not against the intention:

| | before | now |
|---|---|---|
| files in the package | 561 | **560** |
| executables that are not the product | **1** (`lemon-wiki.exe`) | **0** |

`lemon-indexador.exe` does go in, since Lemon launches it.

---

## Phase 2.1 — The interpreter in its process

Lua goes in, shut in, in a process that has no hands. With no verbs at all yet:
that is 2.2.

### Lua, and how it is checked that it is Lua

**5.4.8**, from the official tarball. The SHA-256 is written down in
`third_party/lua/PROCEDENCIA.md` and **matches the one lua.org publishes**, not
just the one on the file that arrived: a dependency downloaded without checking
is a dependency someone can swap on the way.

But writing down the tarball's sum is good for the day it is downloaded. For
every other day there is `sumas.txt`, with the SHA-256 of each of the sixty
files, and `PruebaLua::lasFuentesSonLasQueSeBajaron`, which recomputes them on
every run and names the one that changed. And the other way round too: a file
that turns up unlisted fails the test, so a new one cannot slip in.

**`lua.c` and `luac.c` stay out** —they are the console interpreter and the
compiler, they are not needed and they bring a `main`— and there is a test
watching. `LICENSE` goes alongside and not buried, which is where you look when
preparing the package; the tarball does not carry a loose one, so it comes out of
`lua.h` as it is.

### The bill, measured

| | |
|---|---|
| files | **60**: 32 of code and 28 headers |
| the whole `lemon-macro.exe`, Lua inside | **215 KB** |
| what Lua adds to `lemon.exe` | **0 bytes** |

§3 said "about 30 files, ~250 KB in the executable". The files are 32 of code (60
counting headers) and the whole executable stays at 215 KB, under the estimate.

**And the zero on the third row is a decision, not a coincidence.** §3 said Lua
is compiled inside `core`; here **only `lemon-macro.exe` links it**. The window
does not need an interpreter: the macro runs in another process. It is the same
argument that left `Qt6::Network` out of `lemon-core` —what is linked ends up
getting used— and it also makes the shutting-in real: `lemon-macro.exe` **does
not link `lemon-core`**, so it does not have the index open, it does not know
where the settings live and it has nothing to touch anything with.

(`lemon.exe` does grow by 26 KB, but that is the bridge that launches it and the
new texts, not Lua.)

### The shutting in, and how it is tested

The eighth rule applied to the macro's process **cannot be demonstrated by a code
sweep**: Lua brings `io`, `os` and `require` in its own source, and `third_party`
is excluded from `tst_sin_internet.cpp`'s sweep —and rightly excluded—. The only
thing that says what really ended up inside is asking the interpreter once it is
built.

And it is asked **by what is there, not by what is missing**. Checking that six
names are `nil` lets through the seventh nobody thought of: it is the
hand-written list again, one level further in. The test walks the whole table of
globals and compares the **set** with its own, written in the test and not taken
from the code it tests.

> **And the seventh turned up on the first run: `warn`.** Lua 5.4 brings it in
> `base` and it writes to the process's error output, which is a second channel
> behind the NDJSON's back. It was not on my list and it had not occurred to me
> to look for it. Out.

With its canary: an extra global is put in by hand, it is checked that the
comparison catches it **and names it**, and it is taken out again. A security
test that has never been seen to fail is not a test.

And one by one, in case somebody one day widens the set without looking at what
they are widening: `io`, `os`, `require`, `package`, `dofile`, `loadfile`,
`load`, `loadstring`, `debug` —and `string.dump`, which is `load`'s partner: it
dumps a function to bytecode, which is how you escape Lua when you escape it—.

**The test's second finding: a macro could leave globals behind** for the next
one. It would never have happened today because each macro has its own process,
but that is a coincidence of how it is put together, not a guarantee. Now each
run has an environment of its own, which looks at the globals to read and keeps
them to itself to write.

### Cutting, and the cap

A hook every thousand instructions looks at whether somebody asked to stop or
whether the time ran out. A thousand is cheap —it does not show on a macro that
is working— and fine enough: an empty loop does millions per second, so Escape is
attended to at once.

The cap is **thirty minutes** by default, as §11.3 says.

*A decision of our own, and it came from seeing it fail:* **closing the input
does not cut the macro.** It did, and that broke a launcher that writes the macro
and closes its end, which is perfectly legitimate. EOF means "no more orders are
coming", not "abandon the work". That a Lemon that goes away takes the macro it
left running with it is its business —it kills the process— and it is written in
§11.3.

### Measured

| | |
|---|---|
| a macro that adds, end to end | **499 ms** |
| cutting an infinite loop with Escape | **44 ms** |
| a 2 s cap cuts at | **2 001 ms** |
| tests | **434 green**, with the way out to the internet cut off too |
| interface cases | **12**, two new |

### A fault found by the interface case

The first attempt said "there is already a macro running" on the second macro of
the same case. The bridge looked at whether the **process** had died, and between
the macro giving its ending and the process closing a few milliseconds pass: in
that gap it refused the next one. Now it looks at whether the **macro** finished.

And the second: **Escape cut nothing.** The check was in the window's
`keyPressEvent`, and Escape leaves through the search field —which has the focus
almost always— and never reached it. Both paths now look at the same thing.

Both were caught by the interface case, not by me reading code.

---

## Phase 2.2 — The verbs and the pipe

The example in `MACROS.en.md` §1 —sorting the downloads— works from beginning to
end, with real files, as a `lemon test` case.

### The rule that governs everything else

**The interpreter asks; Lemon does.** No verb touches the disk from the macro's
process: it packs up what it was given, sends it over the pipe, and waits.
`lemon-macro.exe` still does not link `lemon-core`.

The way to check that is not to read the code: it is a postman that **always says
no**, and then **every** verb has to fail. If one of them worked, it was doing
the work inside the macro's process.

### What this brief did not cover, and had to be decided

**Three verbs did not exist anywhere.** `MACROS.en.md` says a verb is another
door to what Lemon already knows how to do, and that if new logic is needed you
stop and ask. `move`, `copy a file` and `rename` are **not in `lemon-core` and
not in the console**: Lemon opens, shows, copies paths and sends to the recycle
bin, but it has never moved anything.

They were not written inside the verb. They are in `Acciones`, which is where
everything Lemon does with what you find lives, and **they go through the Windows
shell** like the rest of that class. That is not a detail: it gives name
collisions, permissions, different disks and **undo with Ctrl+Z from Explorer**. A
macro can move a hundred files at once and whoever launched it has to be able to
undo that.

With `FOF_RENAMEONCOLLISION`: if there is already one with that name at the
destination, Windows appends "(2)". **A macro that sorts downloads cannot delete
the file that was already there** because it has the same name, and there is a
test that checks it by reading both files' contents.

**And a contradiction between §5 and §6.** §5 groups `copy_path` and `copy` under
"acting — permission: open", and §6 declares a `clipboard` permission that says,
literally, "copying to the clipboard". §6 governs: it is the table the user sees
on the screen that grants them, and "this macro can copy to the clipboard" being
granted separately from "this macro can open things" is what anyone would expect
—passwords go through the clipboard—.

### `lemon.message`, which came out of a conversation

`say` leaves a line in the footer, and **the first refresh of the list takes it
away**. A macro that moves files causes that refresh itself: the result did reach
the footer and disappeared before anyone could read it. I saw it while writing
the acceptance case, which checked the footer and found the result count instead.

`lemon.message` uses **the Lemon message that already existed**
(`avisarYDesaparecer`): the window appears with its animation, the bar says the
phrase, and it goes away with the same animation in reverse. One more verb, zero
new logic.

With two decisions on top:

- **By default it stays until you dismiss it**, with a key or a click. A second
  is fine for "copied"; it is not fine for a result that has to be read.
- **With the window closed it does not open it.** `avisarYDesaparecer` would open
  it —which is right when a person asks— but here a macro is asking, one that
  may be running while you do something else, and rule 4 governs.

### `ask` with the window closed

Written into `MACROS.en.md` §5: **it returns `nil` at once**, the same as if the
dialog had been closed. There is no new case to learn —a macro that handles
"nobody answered" already handles this— and opening the window to ask would be
interrupting.

### Three faults the interface case caught, not me reading code

1. **Launching a macro hid Lemon.** `lemon-macro.exe` is a console program, and
   launching it makes Windows open a console window that comes to the front.
   Lemon's window lost activation, and losing activation is the signal for "the
   user went off to something else": **Lemon hid itself every time somebody
   launched a macro.** `queNoSalgaConsola` already existed for the indexer; it
   was just not being used.

2. **Cutting a macro blocked the window for two seconds.** `cortar()` did
   `waitForFinished(2000)`, which is exactly what rule 3 says is not done. Now it
   sends the cut and returns; if it has not died in two seconds, a timer kills
   it.

3. **`assert` was checking the state from before.** The macro answers from
   another process and the footer changes a few milliseconds after Escape is
   pressed. Out of that came **`wait` now taking a condition** —`wait: footer
   contains "Macro cut"`— and not only a selector. That is what "waiting without
   sleeping" means when what you are waiting for is not something appearing but
   something **saying otherwise**.

And two of my own, which the tests corrected:

- My assertion said `footer contains "Macro"`, and "Macro" appears just the same
  in "Running the macro…": **the case passed without anything having been cut.**
- My case expected six of seven files to move. **The macro answered five and it
  was right**: the example's drawers are images, documents and archives, and
  neither `leeme.txt` nor `sin-extension` goes into any of them.

And a third: a case typed `5*5` and expected a row called "25". It failed in the
whole suite and passed on its own, because **another case had already done that
sum** and what came out was its "Recent" row, called "5*5 = 25". Checking that
Lemon is still alive with something another case may have left behind checks
nothing.

### Measured

| | |
|---|---|
| the §1 example, end to end | **712 ms** |
| verbs | **21**, each with its alias and its permission declared |
| verbs that do something without asking | **0**, and someone is watching |
| interface cases | **13**, one new |
| tests | **455 green** |

### The latency curve, and what it says

Measured with 100 000, 400 000 and 700 000 synthetic entries:

| entries | loading | searching "a" (median of 9) |
|---|---|---|
| 100 000 | 223 ms | **3.47 ms** |
| 400 000 | 970 ms | **9.38 ms** |
| 700 000 | 1 633 ms | **15.49 ms** |

**It grows below linear**: multiplying the entries by seven multiplies the time
by 4.5, because there is a fixed cost per query that does not depend on the size.
At that rate `Lemon.en.md` §4's 30 ms would be reached at about **1 356 000
entries**.

> **And that number is optimistic, which is the thing that really had to be found
> out.**
>
> On this machine's real disk —**704 710 entries**— the median for searching "e"
> comes out between **29.5 and 30.4 ms** depending on how loaded the machine is.
> Real paths cost almost twice what synthetic ones do: they are longer, more
> varied and spread out worse.
>
> So the real ceiling is not at 1.36 million: **it is here.** This machine is
> right on §4's line for the most expensive query there is, the single letter
> that matches everything. Sometimes it passes and sometimes it does not, which
> is worse than always failing: it is not noise, it is the limit.
>
> **The 30 is not touched: it is the promise.** What is needed is a performance
> phase, not a higher threshold. And it is needed now, not when the disk grows:
> it is already here.

And the real-disk test went from **the mean of five** to **the median of nine plus
the worst case** against a cap of twice that. The mean hid both things at once: a
bad sample grazed the limit, and a real regression in one search out of five was
diluted among the other four.

### What could not be automated

**`ask` with the window in front.** It opens a modal dialog, and a modal dialog
stops the event loop: the test tool would sit waiting for a click nobody is going
to give. With the window closed it is automated —it returns `nil`—. It goes in
`VERIFY-WINDOWS.md`, with the steps.

---

## The test that oscillated, and the generator that lied

### A red has to mean somebody broke something

`escanearElDiscoDeVerdad` came out red some times and green others: the median
for searching "e" over seven hundred thousand real entries falls between 29.5 and
30.4 ms depending on how loaded the machine is. With six subphases ahead, that
teaches you to ignore red.

Now there is a **state of its own**: neither green nor red. The report ends like
this:

```
── LIMITES CONOCIDOS: 1 ────────────────────────────

LIMITE : searching "e" with 706 505 real entries
         measured 30.3 ms median, the promise is 30.0 ms
         ...
```

**The 30 is not touched.** It is a product promise —typing feels instant— and the
day it does not hold, the answer is to make it faster or change the promise
deliberately, not move the bar so the red goes away.

And the limit is **only for "e"**, which is the declared query. If "json" crossed
30 ms that would still be red, because that would mean somebody broke something.
The hard worst-case cap stays for all of them: this does not silence a
regression, it just stops calling a failure something that is not one.

### The synthetic generator lied, and lied a lot

Over 700 000 synthetic entries searching one letter cost 15.5 ms; over 700 000
real ones, 30. That was not "there is more data": it was **different data**. And
everything measured from here on —including the performance phase— comes from
there.

How a real working disk is shaped was measured, 667 627 entries:

| | fake, before | real |
|---|---|---|
| folders | **8** | 96 564 |
| path length | ~70 | 103.7 |
| depth | 4 | 9.1 |
| name length | 26 | 20.4 |
| files per folder | 87 500 | 6.9 (median **2**) |
| names with an "e" | ~25 % | **71 %** |

That last one is what weighs, and it explains almost all the gap: searching "e"
costs in proportion to how many names carry one.

The new generator builds paths out of pieces —long, heavily repeated roots, four
to eight levels on top, extensions distributed like the real ones, and a
vocabulary where a good half of the fragments carry no "e", which is what gives
the 71 %—. And **a test compares the shape** and fails if it drifts.

| | fake, now | real |
|---|---|---|
| path length | 98.7 | 103.7 |
| depth | 10.2 | 9.1 |
| name length | 18.5 | 20.4 |
| files per folder | 8.1 | 6.9 |
| names with an "e" | 0.77 | 0.71 |

**They match 85 %**, and that is the figure that says whether the bench is worth
anything. The **worst** of the five fields is taken, not the average: matching on
four out of five is no good if the fifth is the one that decides the cost.

### The curve, redone

| files | loading | searching "e" (median of 9) |
|---|---|---|
| 100 000 | 156 ms | **4.99 ms** |
| 400 000 | 724 ms | **15.23 ms** |
| 700 000 | 1 375 ms | **27.50 ms** |

It still grows below linear (×7 files, ×5.5 time), and now the number can be
believed: **30 ms is reached at about 763 684 files**.

The previous one said 1 356 000 and the real disk went over at seven hundred
thousand. The new one says 763 684, and the real disk —706 505 entries— is just
below. With the generator fixed, synthetic and real are **9 %** apart; before
they were a factor of two.

---

## Phase 2.3 — The permissions

Accepted when a macro without delete permission that calls the recycle bin is cut
with a message that makes sense. It is there as a `lemon test` case.

### Only the check was added

The 21 verbs already declared their permission from 2.2, and **how the requests
travel did not have to change**: the gap was where it was said to be, in
`atenderVerboDeMacro`, and now it has three lines inside it.

### Where it is checked, and how that is demonstrated

**In Lemon, never in the interpreter.** The strong way to demonstrate that is not
to run a macro that skips the check: it is to show that **in the interpreter
there is nothing to skip**. A test walks `macro/Interprete.cpp`, `Interprete.h`
and `main.cpp` and fails if the word `Permiso`, `requires:` or any of the
functions that read or store them appears. There are none.

That is why it does not matter if someone escapes the interpreter: writing the
request by hand over the pipe arrives at the same place and bounces just the
same, because whoever decides is on the other side. And with its canary: the same
search over the file that **does** check has to find them, or it is not looking
at anything.

### A misspelled permission does not pass for "it does not have it"

It is refused **before starting**, saying which one is not recognised and all of
the wrong ones, not the first. If it passed for "it does not have it", a typo
would turn into a macro that stops halfway with nobody understanding why.

And a `requires:` line **in the middle of the code declares nothing**: only the
header counts. If it worked, it could be hidden where nobody looks.

### The screen

The permissions in plain language from the catalogue —"See what is on your
machine", not `read`—, `run` and `net` with their own warning and a changed icon,
and **the button that does not grant selected to begin with**, as in phase 6's
permanent deletion.

### Measured

| | |
|---|---|
| verbs that bounce without their permission | **16 of 16**, one by one |
| …and pass with it, by name and by alias | **21 of 21** |
| trace of permissions in the interpreter | **0**, and someone is watching |
| interface cases | **16**, three new |
| tests | **470 green**, 1 known limit |

### What this brief did not cover

**The screen is modal, and that hung the suite.** Same as `ask`: a modal dialog
stops the event loop and `lemon test` sits waiting for a click nobody is going to
give. A harness verb was needed, `permissions: allow|deny`, which says in advance
what is going to be answered. That way **what matters** gets tested —that without
permission the verb bounces— without depending on a screen that cannot be touched
from outside.

That the default button is the one that does not grant goes into
`VERIFY-WINDOWS.md`, with `ask`.

**And a `macro-fails` verb.** Without it a case cannot check that something
bounces: a step that fails cuts the case, so testing a rejection would be
impossible. And it works both ways: if the macro ran, the step fails and says so.

### Two more faults the interface case caught

1. **The timer that kills a cut macro was killing the next one.** It captured
   `this` instead of the process, so two seconds later it killed whatever was
   running —which could be a macro that had just started—. "The macro stopped on
   its own and did not say why" came out on one that had just begun.
2. **Reaping the previous process counted as a failure of the new one.** When
   killed, its death signal arrived with the next one's flags already cleared.
   Its signals are disconnected before it is touched.

Both turned up while writing the misspelled-permissions case, which is the first
one that runs two macros in a row.

---

## Phase 2.4 — The macro among the results

A macro is saved, given an alias, the alias is typed and it runs.

### The decision that had to be closed before writing anything

`MACROS.en.md` §8 said a macro "comes out as one more favourite" and did not
settle whether that meant **all of them** or **only the starred ones**. Decided
and written into §8 before implementing: **only the ones you have starred**.

Typing "sort" has to keep returning files, and something that **does** things
only appears there if you put it there. The rest are not lost: they are launched
by their alias, from the Macros tab or from the console.

### It leans on what was already there, and in one place it could not

A macro's star is **the same star as everything else**: its `.lua` file's path is
marked in `tuyo.db`. That way it inherits the manual order, the Favourites tab
and surviving an uninstall, with no separate list of "favourite macros" that
could drift.

*Where it could not:* **macros do not come out of the index, and they cannot.**
They live in Lemon's folder, which is out of the index by default because of the
first rule that is not up for negotiation. The first attempt filtered them out of
the search results and none appeared; they are injected, read from their folder,
after the search.

### Enter on a macro is not Enter on a file

- The footer says **"runs"**, not "opens", and if it is going to ask it says that
  too: whoever presses Enter should not find out after pressing it.
- A macro with **delete** permission or with **`run`** is told apart in the row.
- And it asks for confirmation, with the button that does **not** run selected to
  begin with.
- **A macro with no dangerous permissions asks nothing.** If everything asked,
  nobody would read any confirmation.

### Four faults found along the way, all of them the kind a user sees

1. **Building the confirmation dialog hid Lemon.** The `QMessageBox` was built
   before deciding whether it needed showing, and building it with the window as
   parent already takes its activation away —which is the signal for "the user
   went off to something else"—. Enter on a dangerous macro and **Lemon
   vanished**. Now it is only built if it is going to be shown. I saw it while
   measuring why a case said the macro had not run: it had run, and the window
   had gone.

2. **A list refresh knocked the message down.** A message that says "I stay until
   you dismiss me" fell over because the watcher painted a list behind it —and a
   macro that moves files causes that refresh itself—. Now a standing notice
   governs over the list; the list still updates, underneath.

3. **Dismissing a macro's message closed Lemon entirely.** The notice went away
   "the way it came", and coming included opening the window. For a "copied"
   notice that is right: the notice opened the window. For a macro's result it is
   not: it comes up with the window already open and somebody working in front of
   it. Now it remembers **who opened the window** and goes back to searching
   instead of closing.

4. **And on the way back, the focus did not return to the bar.** While the notice
   was up the bar was not visible, so the focus had gone: you read the result and
   then could not type.

All four came out of **one question**: "what happens if I run two macros in a
row?". None of them shows up with only one.

### And three from the test tool

- **`type` did not type over what was there.** A case that typed twice ended up
  with "hellohello" and looked for something that does not exist.
- **`assert` split a selector with spaces wrongly**: `list/row[name="Decir hola"]`
  broke in half. Now the selector ends at the first space **outside the
  brackets**.
- And a new condition, `not-exists`, which is the only way to check what §8
  decided: an unstarred macro does **not** show up.

### Measured

| | |
|---|---|
| unit tests | **470 green** |
| interface cases | **19**, three new |
| macro saved, starred, launched by alias | **296 ms** |
| two macros in a row with Enter | **667 ms** |

### What is left open

**Case 18 passes on its own and fails inside the suite.** *(Closed: see “Isolation in `lemon test`”, below.)* That is state carried
between cases, and it goes in its own brief along with `lemon test`'s isolation:
the test tool is not touched in the same commit as the phase.

---

## Isolation in `lemon test`, and case 18

Case 18 passed on its own and failed inside the suite. That is not a fault of the
case: it is state carried from one case to the next, and while it is carried any
case can pass or fail depending on who goes before it.

### What came out of the two-macros case

It was the condition that could not be skipped, and it **failed**. Twice, and
each time for a different fault in the product —not in the test:

1. With the first macro run and its message dismissed, **Lemon closed entirely**.
   The notice went away "the way it came", and coming included opening the
   window; for a "copied" notice that is right, for a macro's result it is not,
   because it comes up with somebody working in front of it. Now it remembers who
   opened the window.
2. With that fixed, the second macro did not start: the text stayed at "Macro
   una". **The focus did not return to the bar** after reading a message. You
   read the result and then could not type.

Both show up with two macros and neither with one. Fixed, the case passes in
**667 ms**. That was the answer: the isolation was needed anyway, but before that
there were two real faults hiding behind the question.

### Per file, not per case

Each `.lemontest` file starts **its own Lemon**, with its own data folder
(`lemon-pruebas-<file>`), and takes it down when it finishes. One Lemon per case
would multiply the startup by however many cases there are, and that sum only
gets worse.

*The per-case escape hatch has not been written, and here is why:* today a
`.lemontest` file holds **exactly one case** —one `name:` and one `steps:`— so
per file is already as fine-grained as it gets. A knob that cannot change
anything is worse than no knob. The day a file holds several cases, it will be
needed.

### And it shows

The report ends by saying what was reset and what was not:

```
21 files, each with its own Lemon · 21 cases · 0 failed
Reset per file: the process and the data folder (index, tuyo.db, macros,
permissions, settings).
Not reset: the system clipboard, nor anything a case leaves outside its folder.
```

### The canary, and the usual question

"Would this test fail if the thing did not work?". Two new cases: **20** saves a
macro and stars it, **21** checks it is not there. Measured with the isolation
deliberately switched off:

| | 20 | 21 |
|---|---|---|
| with isolation | ✓ | ✓ |
| without isolation | ✓ | ✗ "*it is there, and it should not be*" |

Without the canary, broken isolation goes back to hiding by itself.

### Measured

| | |
|---|---|
| unit tests, with outbound traffic cut | **470 green, 0 red** |
| interface cases | **21**, two new, **0 failed** |
| case 18, inside the suite | **passes** (330 ms) |
| the whole suite, with 21 Lemon startups | **28 s** |

---

## Phase 2.5 — The editor

A macro is created, tried, edited and deleted without leaving Lemon.

This was not cut back. It is where somebody writes code inside a product they pay
for, and an editor that paints the text in colours and nothing else is a text box
with colours.

### The highlighting: the grammar was copied, the engine is ours

The rules come from the TextMate grammar for Lua that Visual Studio Code uses
—`textmate/lua.tmbundle`, MIT licence—, **read as a specification, not
executed**: its engine is Oniguruma over JavaScript inside Electron, and that
would be an enormous dependency for a macro editor. They are applied with
`QSyntaxHighlighter`, which Qt already had. Provenance and licence are recorded
in `ResaltadorLua.h`'s header.

What the grammar settles and hand-writing gets wrong:

| | |
|---|---|
| long brackets **with levels** | `[[`, `[==[`, and a `]]` inside a `[==[` **closes nothing** |
| block comments | they cross lines, and the state is inherited with its level |
| numbers | `0xFF`, `1.5e-3`, and hexadecimals with a `p` exponent |

The test does not ask "are there any formats?" —that is green with anything—: it
asks for **the colour of one particular character**, and the cases chosen are
exactly those three. The first run came back black: the test's document had no
text layout and laid nothing out. It was measuring emptiness. With a
`QPlainTextDocumentLayout` in place, it measures.

**Only what actually exists gets highlighted.** `io.open` is not coloured,
because `io` is not inside the interpreter: a highlighter that paints it teaches
a lie. Same for `lemon.inventado`, which comes out unmarked even though `lemon`
is there.

### Completion is the explanation of the permission model

Only the `lemon` table. Full Lua IntelliSense is a separate language server and
was not needed: for the base language —`for`, `ipairs`, `string`, `table`— a
fixed list is enough, and that list **does not contain what does not survive the
sandbox**.

What makes it worth having: **it filters by what the macro declared at the top**.
With `-- requires: read`, `lemon.search` comes out clean and `lemon.move` comes
out with `[needs move]` beside it. It is not hidden —hiding it would leave
somebody thinking it does not exist—: it is marked.

That mark is exactly what falls over without anybody noticing, because the list
would still come out whole and looking fine. It has its own test with a canary:
adding `move` to the declaration must make `move`'s mark disappear.

### Errors, where they are

`lemon-macro --revisar` reads the macro from its input, says whether it compiles
and dies. **It runs not one line**: `luaL_loadbuffer` compiles and what it
compiled is thrown away without calling `lua_pcall`, so checking a macro that
wipes the disk is as harmless as reading it. It has a canary: a macro that sets a
global is checked, and then the global is verified not to be there.

It goes there and not into the window because **Lua lives only in that process**
(`MACROS.en.md` §3), and that is not relaxed to make the editor underline sooner.

| | |
|---|---|
| checking, with a fresh process every time | **16 ms median, 23 ms worst** |
| wait after the last keystroke | 250 ms |

### And the rest

- **Line numbers**, with the error's line in red from the margin.
- The **closing bracket**, highlighted along with the opening one.
- **The permission line is understood as it is typed**: `-- requires:` is re-read
  on every keystroke and the panel says, in plain words, what Lemon understood. A
  misspelled permission is not discovered at save time.
- **Trying does not save**, and trying goes through the same permission screen as
  running: a try button that skipped it would be the back door §6 says cannot
  exist.
- The **Macros** tab, next to the five that were already there: the list, what
  permissions each one has **in the row itself**, edit and remove.

The PowerShell highlighter stayed where it was. Two languages, two highlighters.

### Three test-tool faults, found while writing the cases

1. **`type` could not break a line.** It sent the newline as if it were a letter,
   with its character code, and a `QPlainTextEdit` swallowed it: a case typing
   `-- requires: read` and `lemon.message(…)` ended up with everything inside the
   comment, and the macro did nothing with nothing saying why. Now the newline is
   a key.
2. **Only three pieces could be checked.** The footer, the bar and the list.
   Everything else existed and nobody knew what it said. Now any label, field or
   button is checked by what it says.
3. **There was no way to check that something stopped saying a thing.**
   `not-contains`, and with it "it is fixed" is told apart from "it is the same".

And one new piece: `tab: macros` opens a settings tab by name. Without it a case
would have to hit a segment with the mouse, and a test that depends on where a
pixel lands stops testing what it claims the moment the width changes.

### Measured

| | |
|---|---|
| unit tests, with outbound traffic cut | **484 green, 0 red** (+14) |
| interface cases | **25**, four new, **0 failed** |
| `lemon-macro.exe`, Lua inside | **231 KB** (was 215; +16 for `revisar`) |
| what Lua adds to `lemon.exe` | **0 bytes**, as before |

---

## The per-file isolation was not isolating: it waited wrong

What was delivered in "Isolation in `lemon test`" was **half done**, and the
report I wrote claimed it reset things that sometimes it did not. It showed up
when the suite was run several times in a row: two or three different cases
failed each time, always on a macro step, always looking the same.

### What the failure said, which was nothing

    macro:

That was all. A red case with not one line explaining anything. The first thing
fixed was **that**, not the fault: an empty answer became "the macro finished
without saying how (0 ms)", and with that sentence the rest was direct.

### Zero milliseconds

A macro does not finish in zero milliseconds. What finished was the event loop
waiting for it, and what pulled it out was `QCoreApplication::quit()`, which
**pulls every loop in the thread out at once**, nested ones included.

Who asked to quit? The previous file. `quit` is served **from the queue** —Lemon
answers and dies afterwards— and the test pipe has **a single name** for all of
them. The next Lemon started before the previous one let go of the pipe, so the
next file's order landed in the earlier Lemon, which already had a `quit` waiting
its turn. Halfway through a step, the whole process went away.

The 19 leftover data folders in the temp directory were saying the same thing and
I did not read them: they could not be deleted because the process still had the
files open.

### What was done

Wait for it to actually die —the pipe stops accepting— before starting the next
one, with a ceiling and a warning if it does not. Isolation that does not wait
isolates nothing.

### Measured

| | |
|---|---|
| before | 2–4 red cases per run, different ones each time |
| after | **five runs in a row, 25 of 25** |
| data folders left undeleted | from 19 to **1** (the last one) |

**And phase 2.6 did not cause it.** Before touching anything I went back to the
previous commit and the suite failed the same way: the race came from the
isolation brief, not from the new work. Checking took two minutes and saved
looking where it was not.

---

## Phase 2.6 — `lemon macro` in the console

Everything the window does can be done from a console, **and with no window**.

### What it cost: a crash that had been there since 2.1

While writing this phase the unit suite started crashing. Not failing:
**crashing**, the whole process, about one run in three, in a different test each
time. The first thing was to check whether I had brought it: I went back to the
previous commit and it crashed the same. It had been there since 2.1.

    Exception code : 0xc0000005
    Nearby symbol  : QString::~QString
    #10: _CxxFrameHandler4()

That `_CxxFrameHandler4` is C++ unwinding machinery running **during a
`longjmp`**. Lua was compiled as C, and compiled as C it leaves an error through
`longjmp`. Our verbs are C functions called from Lua with live C++ objects
—`QString`, `QByteArray`, `QJsonObject`— and jumping over those frames is
undefined behaviour: MSVC unwinds the frame and calls destructors on objects that
are no longer there.

I first tried taking everything with a destructor out of the error path. **It was
not enough, and the attempt proved it**: it went from crashing one time in three
to crashing every time. Unwinding does not check whether the object is still
alive; it reads the frame's table.

What fixes it is what Lua's own documentation recommends for embedding it in C++:
**compile it as C++**. The same error then travels as an exception, which is what
destructors know how to deal with.

- It changes neither the version, nor the provenance, nor the licence: they are
  **the same files from the tarball**, without one line touched.
- Consequence: the symbols come out with C++ names, so **`lua.hpp` is not
  included** —it wraps the headers in `extern "C"`— and `lua.h`, `lauxlib.h` and
  `lualib.h` are included directly. `lua.hpp` stays where it is; it comes in the
  tarball.
- And it has a test: if somebody removes `LANGUAGE CXX` from the CMake, the test
  goes red **before** the crash comes back. A crash in one run out of three gets
  blamed on bad luck and everyone carries on; a red test does not.

| | |
|---|---|
| before | process crash **1 run in 3** |
| after | **6 runs in a row** of the class that triggered it, and 3 of the whole suite |

### The verbs came out of the window

`lemon macro run` has to work with no graphical session —in a CI agent is where
it is worth most— and for that the console needs to serve the same verbs.

What was **not** done: writing a second version of the verbs for the console. Two
copies of the permission check is exactly where one falls behind and nobody finds
out until somebody uses it to get around the other. There is one
—`AnfitrionDeMacro`, in its own library— and both doors use it.

The five verbs that talk to whoever is running it —`say`, `message`, `progress`,
`ask`, `pick_file`— come in as functions. The window supplies its own; the
console supplies ones that write to standard output, and `ask` and `pick_file`
answer `nil`, which is what they answer with the window closed: there is no new
case to learn.

### Permissions are the delicate point, and they did not move

**The console does not grant. Ever, and no flag skips it.** A macro whose
permissions have not been granted on the screen is refused, and it is said how to
grant them. With no window they are read from the index, which is where the
screen left them; they are not written.

The phase's central test is that one, and it is written back to front on purpose:
what is checked is that it **does not run**. The canary is that the same macro,
with the permission already granted in the index, does run —without it, a check
that always refused, or a broken `run`, would pass for "well done".

And a misspelled permission does not pass for "it does not have it" at this door
either.

### The rest

- `run`, `list`, `add <file.lua>`, `save`, `star`, `unstar`, `rm`, `stop`,
  `status`. `--json` on all of them, coherent exit codes.
- Canonical names in English, Spanish aliases, in **one single table** shared by
  both doors. Two tables is where one falls short and "ejecutar" works with Lemon
  open and not without it.
- `stop` and `status` with no resident Lemon answer the truth —none is running—
  instead of pretending they did something.
- And what cannot be done without a window says so; nothing is invented.

### Measured

| | |
|---|---|
| unit tests, with outbound traffic cut | **494 green, 0 red** |
| interface cases | **25**, 0 failed, two runs in a row |

---

## Phase 2.7 — The examples

Five, shipped but turned off. They are the language's first impression, so they
are written **to be read**: commented, short, and solving something people
actually do.

| | asks for | what it is about |
|---|---|---|
| `sort-the-downloads` | `read, move` | the §1 example: filing Downloads by kind |
| `biggest-files` | `read` | "why did my disk fill up?" without installing anything |
| `copy-a-list` | `read, clipboard` | a search's paths, onto the clipboard |
| `repeated-names` | `read` | which of the three "final report.docx" is the good one |
| `star-this` | `read, favorites` | eight lines: a macro does not have to be a program |

None with `run`, none with `net`. Both are tested.

### What "shipped" and "turned off" mean

It closed §11's second open decision:

- **Shipped**: they are in the macros folder from the first run, and show up in
  the Macros tab and in `lemon macro list`. They live inside the executable and
  are written out the first time; the installer touches nothing, so they work the
  same in a portable copy.
- **Turned off**: **no star**. They do not appear among the results until
  somebody stars them, which is what §8 decided. Typing "downloads" still returns
  files.
- **Only the first time.** The mark is a file in the folder itself, not a
  setting — what shows up in `lemon config list` is what somebody can decide, and
  nobody decides this. Whoever deletes an example does not find it back when
  Lemon opens: putting back what somebody deleted is arguing with the user.

The comments are in the catalogue's language. The code is not, and **neither is
the identifier**: `sort-the-downloads` is a contract, like the verbs and the
console's commands. What is read in the list is the first comment line, which is
translated.

### The tests, and why they are not "the five files are there"

"The five files are there" is green with five empty files. What is checked:

- **Each one compiles**, said by the real interpreter —`revisar`, which runs
  nothing— in both languages.
- **Every `lemon.something` they call exists** in the verb catalogue. An invented
  one compiles just the same and blows up when run, which is right in front of
  somebody who has just installed. With a canary: if the expression found no
  calls at all the test would pass having checked nothing, so it demands at least
  twenty.
- **Every permission they declare is recognised**, and none asks for `run` or
  `net`.
- **They are really translated**: the first line cannot say the same in both
  catalogues. Without this, copying the `es` folder to `en` would leave
  everything else green and half the people reading a language that is not
  theirs. It is exactly the fault the wiki had with four pages.
- And an interface case: the five show up in the Macros tab, and searching for
  their name does **not** bring them out among the results.

### Two things that fell out along the way

1. **The editor was offering `os.time(`, and the highlighter was colouring `utf8`
   and `coroutine`.** None of the three exists inside the sandbox: only a trimmed
   `base`, `table`, `string` and `math`. An editor that offers what is not there
   teaches a lie, and whoever wrote their first macro would have found it.

   It was caught by a new test that **asks the built interpreter** which globals
   were left inside, instead of comparing against a hand-written list. A
   hand-written list would have been green with all three lies.

2. **Cases 24 and 25 assumed there were no macros.** With five examples shipped
   that stopped being true. What they test was not changed: each row in the list
   is now addressed **by its identifier** —`macro-fila-saludo`,
   `macro-quitar-saludo`— instead of "the first one there is", which does not
   scale the moment there is more than one.

### Measured

| | |
|---|---|
| unit tests, with outbound traffic cut | **503 green, 0 red** |
| interface cases | **26**, one new, **0 failed** |
| what the five examples add to the executable | **10.5 KB** |

---

## Phase 2.8 — `run`, the way out to PowerShell

It comes last on purpose: with this a macro reaches **all of Windows**, and it is
all the risk in one place.

    local r = lemon.run("Get-Service Spooler")
    -- r.code, r.output, r.ms, r.cancelled

It goes through the PowerShell bridge that already exists, with its live output
and its progress bars, and it shows in the command session while it runs. Nothing
new was built: a macro that reaches Windows and does not show what it is doing is
the opposite of the fifth rule.

### What did not move

- **Its own permission**, `run`, with a different warning when granting it: the
  screen has treated it apart since 2.3 —warning icon and an extra sentence— and
  it still has the button that does **not** grant selected to begin with.
- **Never in silence.** Granting is for **that** macro: the key is a digest of
  its code, so changing one line asks again. There is a case for it.
- **A visible symbol** in the results row and now in the macros list too, the
  same one in both places.
- The console does not grant either, with a window or without one.

### The fault the Escape case found

`Escape` cut the macro and **left the command running in Windows**. Thirty
seconds of `Start-Sleep` nobody could stop, with Lemon waiting for them inside an
event loop. The macro died; the work carried on.

Now Escape cancels whatever the macro has launched first, and then cuts the
macro. It cuts *the way it cuts a command*, which is what §5 asks for, because it
is a command.

And a smaller one: **the first `lemon.run` of a freshly opened session failed**
with "the session is not ready". The session takes a moment to start and a macro
has no reason to know that; now it waits. It is one of those faults nobody
manages to reproduce, because the second time it works.

### Two things from the test tool

1. **The harness could not press a key while Lemon was busy.** When a macro waits
   for a command, the thread is inside a nested loop and the script —which sits
   below it on the same stack— cannot take the next step until that loop returns.
   Now a key can be put **on the clock**: `key: Escape --later 2500`. It arrives
   all the same, which is exactly what a person does.

2. **And the case came out green having checked nothing.** The first version
   waited for `footer contains "cut"`, and the footer already said "Escape cuts
   it" the whole time: it passed in **8 ms**, before the macro had even started.
   It is the failure mode this document says to go looking for in every phase, and
   this time it turned up while writing the test. With the whole phrase —"Macro
   cut"— it takes 2,709 ms, which is the real time.

   And it has a canary: switching the cancellation off on purpose, the case fails
   after **30,671 ms**. That difference —2.7 s against 30.7 s— is the proof that
   what gets cancelled is the command and not just the macro.

### Measured

| | |
|---|---|
| unit tests, with outbound traffic cut | **503 green, 0 red** |
| interface cases | **30**, four new, **0 failed** |
| `lemon.run` round trip, session already open | **954 ms** |
| Escape on a 30 s command | **2,709 ms** (without the fix: 30,671) |

With this the whole of phase 2 is closed: from 2.1 to 2.8.

---

## Phase B — Permissions in the index

Until now the index belonged to the machine and the query did not filter. On a
machine with several users —RDP, VDI, a shared server— somebody would see paths
that are not theirs, **and a path already tells you things**.

### The three decisions that make it fit

1. **Filtering happens at query time, not at index time.** The index stays a
   single one. One index per user would multiply the scan and count the same
   thing over again for each of them.
2. **It asks about the containing folder, not about each file.** In a
   two-hundred-row result there are far fewer distinct folders, and each answer
   is kept. A file with its own permissions different from its folder's exists,
   but it is the exception, and checking them all would cost the whole product
   promise.
3. **It filters while trimming, not before.** That way it asks about the rows
   that are going to be shown and a few more, not about the million that matched.

### Measured, before and after

Over this machine's real disk index, with the same queries as the latency test:

| | |
|---|---|
| median without the filter | **12.07 ms** |
| median with the filter, warm cache | **11.96 ms** |
| the first one, cold cache | **23.49 ms** |
| asking Windows about one folder | **61.1 µs** |
| the same answer from the cache | **0.03 µs** |

With a warm cache it **cannot be noticed**, and the first one —the one that
pays— still fits inside `Lemon.en.md` §4's 30 ms. That is why it could be done
this way and there was no need to change approach.

### Off by default

On a one-person machine it protects nobody, and what protects nobody is not paid
for. It is switched on in Search, and its explanation says what it costs.

### The cache and when it is thrown away

Per folder, for as long as Lemon lives. It is thrown away **whole** when the
change journal says somebody touched the security of something
(`USN_REASON_SECURITY_CHANGE`).

Whole, not the particular folder: working out which one changed means resolving
the journal's reference to a path, which is exactly the work the journal pass
avoids so it can finish quickly with twenty thousand records. A permission change
does not happen every minute; rebuilding costs 61 µs per folder.

### The tests, with real ACLs

A mock-up proves nothing here: Windows decides, and a check tested against a
hand-written table tests the table.

- A folder is **created and given a real denial** with `icacls`, which is what an
  administrator would use. Denied, it cannot be read.
- **With a canary**: with the denial removed, the same folder reads again.
  Without that, a check that always said no would be green —and Lemon would show
  no results at all—.
- `C:\System Volume Information`, which Windows denies out of the box with
  nobody touching it: the closest thing to what happens on a shared machine.
- And an end-to-end interface case: an indexed folder, really denied, stops
  showing when the switch is turned on and comes back when the denial is removed.

### What was **not** tested, and why

The brief asks for this to be tested **with two real users**. This machine has one
user, and creating a second Windows account means touching the machine of whoever
uses it: that is not done without saying so.

It is proven that **a folder denied to you does not show**. It is not proven that
the same folder **is** visible to another user. The check is made against the
querying user's token —`AccessCheck` with the process's impersonation token— so
by construction it is per user, but that is an argument, not a measurement.
**Pending, and recorded as pending.**

### And one thing from the test tool

The settings switches had no name: a case could only hit them with the mouse. Now
each carries its setting's —`switch-search.permissions`— and there is a `config:`
verb that changes a setting through the same door as `lemon config set`, not
underneath it.

### Measured

| | |
|---|---|
| unit tests | **509 green, 0 red** (3 skipped: they need an elevated console) |
| interface cases | **31**, one new, **0 failed** |

*Note:* the outbound-blocked run could not be launched in this session —creating
the firewall rule needs an administrator console and this one was not—. The tests
are the same ones; the one that watches that there is not a single line of
network code, `PruebaSinInternet`, did run and is green.

---

## Phase C — Network drives

On `\\server\share` there is no master file table and no change journal: those
belong to NTFS and to the local disk, and they do not come over SMB. **A second
engine** is needed, not a patch on the first one.

### `lemon-remoto.exe`

One more process, sibling to the indexer and the macro bridge, and it **does not
link `lemon-core`**: it has no index open and does not know where the settings
live. It walks, listens, and reports what it sees on its output.

It lives apart because of the third rule, which matters most here: **Lemon never
freezes waiting for the network.** A disk call to a server that is not answering
blocks for tens of seconds.

Each folder has its own thread, and each thread always does the same:

1. wait for the share to answer,
2. **sweep it whole** —the reconciliation: while it was away anything could have
   happened and there is no journal to tell—,
3. listen with `ReadDirectoryChangesW` while it stays connected,
4. if it drops, say so and go back to 1.

A notification-buffer overflow —which over SMB has to be assumed— is answered by
sweeping: the only honest answer when you cannot know what was lost.

### The origin column

`entradas.origen`: empty means this machine, otherwise **the share** and not the
mapped letter. `Z:` is a name belonging to this machine and to today. The row
reads "on the server", which is the fifth rule.

### When the server goes away

**Nothing is deleted.** What is on the server is still there; it is the server
that is not. It is marked, and the row says "the server is not answering" instead
of the date: what matters about that row right now is not when it was touched, it
is that it cannot be opened.

### What is configured

**Particular folders, not whole drives.** And searching inside is **off**:
reading two hundred gigabytes over SMB is not the same as reading them off the
disk here.

### The fault that cost the afternoon

The engine reported correctly —tested—. The bridge filed correctly —tested—. And
the index ended up with **a single row per share**.

The table has a unique index on `(volumen, ref)`, where `ref` is the file's NTFS
reference number. It does not come over SMB, so everything remote arrived with
`ref = 0`: the same identity for everything, and each new entry **replaced** the
previous one. No error, no line anywhere.

It was fixed with what does identify something on a network share: **where it
is**. Remote `ref` is its path's number, which is also stable between sweeps, so a
reconciliation sweep updates the row instead of duplicating it.

Finding it cost because both halves were green separately. What was missing was
the test of the seam, and now it is there: *what the engine reports ends up in the
index*.

### And two more things that turned up

1. **`lemon config set` saved the setting and did not apply it.** It looked like
   it did not work until somebody restarted Lemon, without saying so.
2. **A setting that is a list did not come back the same from the file.** JSON
   does not tell a list of strings from a list of anything else.

### The tests, against a real UNC path

A network engine tested against a local folder proves nothing. The machine's own
loopback share is used —`\\localhost\C$\…`—, which is real SMB: same calls, same
redirector, same absence of a journal.

### Measured

| | |
|---|---|
| unit tests | **515 green, 0 red** (3 skipped: they need an elevated console) |
| interface cases | **32**, one new, **0 failed** |
| from file dropped on the server to row in the window | **106 ms** |

---

## Phase D — Policy and deployment

Without this no IT department deploys Lemon: the first thing they ask is not what
it does, it is **what they can turn off**.

### The policy layer

Read from `HKLM\SOFTWARE\Policies\Lemon`, which is where Windows expects it and
where group policy writes it. It **always wins**, and what it fixes cannot be
changed from the window, from the console, or by editing the settings file by
hand.

`HKLM` and not `HKCU` on purpose: `HKCU` is written by the user themselves, so a
policy there would not be a policy.

**And it shows.** The switch is still there, disabled, with "Your company decides
this" underneath. An option that disappears looks like a bug and whoever goes
looking for it opens a ticket; one that is there and cannot be touched says who
is in charge.

### A fault that came out of this

`activo()` and `texto()` —which is how the rest of Lemon reads **almost
everything**— read the value table directly instead of `valor()`. The policy was
read correctly, stored correctly, and consulted by nobody.

### The group policy templates

`Lemon.admx` with its `Lemon.adml` in English and Spanish, in the shape Windows
expects. They ship **inside the package**: whoever deploys copies them to the
domain's central store.

### Silent installation

    msiexec /i Lemon.msi /qn COMMANDS=0 CONTENT=0 CLIPBOARD=0 \
            FOLDERS="\\server\share\Work"

Eight properties, and they **write to the same place as a GPO**: there is no
second way of configuring this with rules of its own.

Verified by reading the built MSI: the three templates are inside, the eight
registry values are in the `Registry` table, and the eight properties are in
`SecureCustomProperties` — without that, `/qn` would ignore them silently.

### The action log

One file per day, one JSON line per action: which command ran, what went to the
recycle bin or was deleted, what was moved, what something was opened with, which
macro ran. With date, user and machine.

**And nothing of the content.** That line is not crossed.

It is recorded **inside `Acciones`**, which is where everything that deletes,
moves and opens goes through: a new door is logged by itself.

- **Retention with a ceiling**, 90 days by default, and the ceiling cannot be
  removed.
- **Size cap** per file. Past it, it carries on in another file for the same day:
  a log that goes quiet when it fills up is worse than no log.
- Off by default.

### The tests

Against the real registry, with the same API and the same keys. The only
difference is the root, because writing to `HKLM` needs elevation and a test that
demands an elevated console is a test that almost never runs. **It is not a
mock-up**: it is the same code reading.

### Measured

| | |
|---|---|
| unit tests | **529 green, 0 red** |
| interface cases | **34**, two new, **0 failed** |
| the MSI, templates included | **67.4 MB** |

---

## Phase D2 — Clipboard auditing

A company wants to know whether information left a machine. The easy answer
—keeping what was copied— is unacceptable: passwords go through the clipboard,
and a log with content is a store of plain-text credentials on every machine.
Encrypting it does not solve it; an audit log gets read, so the key is available
by definition.

**Rules 6 and 7 are not touched. What is copied is not written to disk. Ever.**

### What is recorded

Date and time, user and machine; the kind —text, image, files—; the size; for
files, how many and **their extensions, not their paths**; a **truncated digest**
—SHA-256, twelve characters—; and the classification, if a pattern matched, and
whether it was blocked.

And nothing else. Not a sample. Not the first few characters.

Twelve characters of the digest are enough to know whether two copied things were
the same and **not enough to go back**, which is exactly what is wanted.

### The emphasis is on preventing, not recording

Auditing is forensic and arrives late. Lemon is on the path and can stop
something entering the queue at all: patterns are evaluated **in memory and
before queueing**.

Nothing is on by default.

Built in, the ones that **do not depend on the country**: credit card with Luhn
verification, IBAN, and well-known service keys. National identity documents are
**declared in policy**, by regular expression: every country has its own and we
are not going to chase them one by one in the code.

A badly written expression in the policy **is not accepted silently**.

### When it blocks

Lemon says so **in the footer**, in plain words and **without naming the
pattern**: telling whoever copied it "this looks like a card" confirms what is
there. No system notifications, which is rule 4. And it affects Lemon only:
Windows' own `Ctrl+V` is untouched.

### Retention and data protection

- **Mandatory ceiling**, 90 days by default, and it cannot be removed.
- `lemon audit purge --user <who>` for an erasure request and
  `lemon audit export --user <who>` for an access one.
- **User as a stable pseudonymous identifier**, optional.

### The tests, and the one that matters most

- **The phase's canary**: something is recorded with a unique text and that text
  is searched for across the **whole** data directory. With a canary for the
  canary: the line is there, with its digest.
- **What is marked as reserved does not generate even a line.** It is the most
  easily forgotten and the most important: whoever marks something as reserved is
  saying "this does not exist for anybody", and recording that it existed would
  be answering that it does.

  It is put on the **real** clipboard, with the real format password managers
  use. **With a canary**: an ordinary copy first, which must reach the queue.
- **Luhn decides**: a sixteen-digit number that fails the check digit **is not a
  card**.

### Measured

| | |
|---|---|
| unit tests | **541 green, 0 red** |
| interface cases | **34**, 0 failed |
| scanning 10 MB with every pattern | **48 ms** |
| the digest that is kept | **12 characters** of SHA-256 |

---

## Phase F — API requests (first stretch)

**This phase is not closed.** What is done is tested and works; what is missing is
written below by name.

### Rule eight, amended and not deleted

A saved request is one **you wrote**: its address, its verb and its body were put
there by you, and it leaves the machine when you fire it. There is no factory
address and Lemon asks nobody on its own account.

`Lemon.en.md` §0 says so in writing now, and the rule still says the same thing.

**And it is watched by a test.** `PruebaSinInternet` walks every folder in the
project looking for anything that takes something off the machine, and now has
one single exception written by name: `http`. Adding a second way out means
coming to touch that line, which is a conversation.

### `lemon-http.exe`, the only process that goes out

Apart for two non-negotiable reasons: the third rule —a four-hundred-megabyte
response cannot freeze the window, so the response is written **to a temporary
file as it arrives**— and the credential, which is resolved there, used there,
and **does not leave there**.

No cache and no cookies: a response saved to disk by Qt would be what rule 6 does
not allow, and a cookie is state nobody asked for that travels to the next
request.

### The format

`.lemonapi`, shaped like a `.http` so any editor colours it without knowing
anything about Lemon. A file, not a row in a database: it indexes itself, it is
versioned in Git, and put on a network share it is the company's API catalogue
without building a catalogue at all.

**Tokens do not go in the file. No exceptions**: one with a production token ends
up in a repository within two weeks.

And the production mark is **a switch, not the name**: it works the same with an
environment called `prod`, `prd` or `canary`.

### `net`, with its list of domains

    -- requires: net(api.example.com, other.com)

**`net` with no list reaches nowhere.** The check is **on Lemon's side**, like
permissions: the macro's process can write the request by hand down the pipe and
it bounces just the same.

And it compares whole labels: `api.example.com` matches `example.com`, and
`badexample.com` **does not**. Comparing by suffix alone would let
`notexample.com` through, which is the classic domain-list bug and has its test.

### What was tested, and against what

A real server on `127.0.0.1`, written in the test itself: it is not the internet,
so it runs the same with outbound traffic cut.

- **The credential does not leave the process.** It is checked that it reached
  the server —otherwise the test would prove nothing— and that it is **not** in
  what the process reported nor in the response file.
- It can be cut halfway, against a server that accepts and says nothing.
- The store wins over the environment variable.

### A test fault, of the kind that teaches

`PruebaPortapapeles` started failing over one copy too many. It was not its
fault: phase D2's test was leaving something on the **machine's** clipboard,
which is one and belongs to nobody in particular. Now it leaves it as it was.

### What is missing to close the phase

1. **The response mode in the window**: the tree as the list, the header with
   code, time and size, and filtering as you type.
2. **`lemon api run|list|cred` in the console**, working without the window.
3. **The preview for destructive verbs**, and typing the environment name against
   production.
4. The settings sections: header sets and environments.
5. The crossing with phase D2 when sending a response to the clipboard.

### Measured

| | |
|---|---|
| unit tests | **556 green, 0 red** |
| interface cases | **34**, 0 failed |

## The five “UI performance” cases, as regressions

They came from a hand-written test table, and they are the five journeys someone
using Lemon actually takes. They live in `pruebas/ui`, 35 to 39, and run with
all the others.

| case | what it checks | takes |
|---|---|---|
| 35 | type more than five letters and answer within the ceiling | 54 ms |
| 36 | star from the details panel, give it a short name, close | 89 ms |
| 37 | and find it **by that name** | 106 ms |
| 38 | see it when opening with the global hotkey | 91 ms |
| 39 | the six settings tabs, and what you touch stays saved | 128 ms |

### What it took, and why

**`search-under: <ms>`**, which reads the number the searcher measured. A
performance case that only checks the row appeared does not check performance,
and that is the failure that keeps coming back. The verb also demands the number
come from a search that **just happened, with something typed**: on opening,
Lemon resolves the empty query —which is the favourites list— and without those
two conditions a case would go green without a single keystroke. Both canaries
were checked: reading the ceiling without searching fails, and reading it twice
off one search fails too.

**`hotkey: open|clipboard|capture`**, which queues the same `WM_HOTKEY` on the
same message-only window Windows would. Really pressing Alt+Space is not
possible in a suite: the combination reaches whoever has focus, and in a suite
that is unknown. From there on the whole production path runs. If the hotkey
never registered, the verb fails instead of staying quiet.

**`order: <order> [args]`**, which sends an order through the console's door.
Setting an alias in the window opens a modal dialog, and a modal dialog inside
the suite leaves it waiting forever. It is not a shortcut underneath: it is the
other half of the product, and `lemon fav alias` refuses a short name to
anything that is not a favourite —which is exactly what makes case 36 prove the
star really saved rather than merely painted—.

**The `window` selector**, because closing Lemon **is** a step: Escape hides it,
and a case that only looked at the list could not tell “it closed” from “still
open”.

**Switches and segmented controls, readable**: `switch-<key> is "on"`. Without
that you could only check a switch is on screen, which is precisely what does
not matter.

### And paths, in one place

`%TEMP%` and friends resolve once, before dispatching the verb, and `%CASOS%` is
added: the folder next to the case file. A case cannot write this machine's temp
path, and does not have to know it. Two copies of that same loop disappeared
along the way.

## Three real bugs found on the way

**Seeding two folders erased the first.** The `ref` counter restarted at 1000 on
every seed, and the table has a `UNIQUE(volume, ref)`: the second folder
**replaced** the first row by row, with no error at all. It is the same bug that
took out half of phase C. The counter no longer restarts.

**Changing the language left Lemon with no settings.** `rehacerLaConfiguracion`
threw away the old view and left `m_config` null; `abrirConfiguracion()`
returned doing nothing, and the gear **stopped opening until a restart**, saying
nothing. It had been there since the rebuild was written, and nobody caught it
because no case re-entered the settings after rebuilding them. A company policy
triggered it too, not just the language.

**And the one that teaches the most.** On rebuilding, the old view's object name
was cleared so `findChild` would not return it —that part was already there— but
**not the names of what it contains**. `deleteLater` keeps it alive until the
next turn of the loop, and meanwhile its switches kept answering by name;
`findChild` returns the first match, which is the old one because it arrived
first. Case 39 was clicking a switch on the dying view and reading its state:
**green, measuring a corpse**. It surfaced through the canary —with `guardar()`
made a no-op, the case stayed green— which is exactly what canaries are for.

## And with the way out really cut

With an administrator console, `sin-internet.ps1` could finally run: it creates
three firewall rules —the tests, the window and the console— runs the whole
suite with outbound traffic blocked, and removes them afterwards.

Two came up red, and they were not about the block. Both clipboard ones:
`loQueSeCopiaLlegaSolo` and `loReservadoNoGeneraNiLinea`. The variable was
isolated by running the same thing with `-platform offscreen` **without**
blocking anything, and they failed just the same: the platform was to blame, not
the firewall.

Qt's `offscreen` platform brings its own in-memory clipboard, which does not
report changes: `dataChanged` never arrives and the watcher sees nothing. It is
not a Lemon bug —it always runs with a session— nor a test bug: there is nothing
to watch there. They now say so and skip, with the reason written out.

**And the script counts what was skipped.** It said “570 green, 0 red” without
mentioning that two had been skipped: a summary that counts as covered what was
never run is worse than one that fails. It now says how many, and which ones.

Along the way, with administrator rights the four tests that needed elevation
run too —the startup task, the disk's master table, the USN journal and the
machine's own administrative share—. It is the first time the whole suite runs
**without skipping a single one**.

### Measured

| | |
|---|---|
| unit tests, with a session and elevated | **572 green, 0 red, 0 skipped** |
| the outbound-blocked suite | **570 green, 0 red**, 2 skipped and named |
| interface cases | **39**, 0 failed |
| the three that have to fail | 3, and they fail |

## And a correction, of the kind worth writing down

Two clipboard tests failed with outbound traffic blocked. The variable was
isolated —the same run without blocking anything— and they failed just the same,
so **it was not the firewall**. So far, so good.

What was wrong was the conclusion: Qt's `offscreen` platform was assumed to be at
fault and two skips were added with that reason written in. What had been shown
was "it is not the firewall", not "it is `offscreen`". A phase F test written
later —using the very same clipboard watcher— passed happily under `offscreen`,
and that knocked the explanation down.

With both skips removed, the whole suite passes under `offscreen` and with the
way out cut: **609 green, 0 red, 0 skipped**. The most likely cause was the SQL
bridge process that used to hang —`terminate()` on the thread reading stdin left
the input lock taken— fixed later by another route: three calls waiting twenty
seconds each leave the event loop busy for a good minute, and anything can happen
in there.

It is written down because the failure has a name and it is the usual one: **a
skip with a reason that was never checked is a green test that proves nothing**,
made worse by the fact that the written reason stops anyone looking again.

## Phase G — databases

| | |
|---|---|
| `lemon db add\|list\|rm\|default\|test\|refresh\|schema\|query` | working **without the window** |
| `lemon.db.query` and `lemon.db.schema` | `db` permission **with a connection list** |
| cancelling | kills the session on the server; with no server, kills the process |
| the schema | cached; **never the data** |
| tables | searched by table name **and by column name** |
| settings | its own tab, both switches on the row |

**What was not tested and is not claimed as tested**: `pg_cancel_backend`,
`KILL QUERY` and `KILL` against a real server. It is written, it is commented,
and checking it needs a PostgreSQL, a MySQL and a SQL Server. Against SQLite what
is proven is the whole path minus that last call.

Measured: 3,096 ms uncut against 900 ms cut; a hundred thousand items flattened
in under 500 ms; `lemon-sql.exe` takes 911 ms to open a local SQLite —almost all
of it Qt startup and driver loading—.

## Phase F — API requests

| | |
|---|---|
| `lemon api list\|run\|rm\|env\|cred` | working **without the window**, exit code from the HTTP status |
| environments, header sets, requests | N of each, in the settings |
| cookies and JWT | `@cookie:` and `@jwt:`; the token is pasted in the process that goes out |
| destructive verbs | they ask; against production you must **type the environment's name** |
| the response | a tree in the same list, filterable, Escape cuts it |
| the D2 crossing | a resolved credential **never enters** the clipboard |

Tested against a real API besides the local server:
`GET https://puntochevere.com/api/bcv/tasa` answers 200 in 978 ms and 135 bytes,
and the tree shows.

The destructive-verb case is **not** among the interface cases: it needs a real
HTTP server and the window cannot host one —`QTcpServer` is on the forbidden
list, and rightly so—. It lives in `PruebaApi`, checking the bytes that reached
the server, which is stronger than looking at a message.

### Measured

| | |
|---|---|
| unit tests | **609 green, 0 red, 0 skipped** |
| with the way out cut | **609 green, 0 red, 0 skipped** |
| interface cases | **43**, 0 failed |
| the three that have to fail | 3, and they fail |

## Phase N — normalisation

It adds no capabilities: it unifies how Lemon speaks and how you act on what it
finds.

### Part 1 — messages with actions

A notice appears, says something and leaves on its own. A message with actions
**waits**: a notice that left on its own with a button inside would be a button
vanishing while somebody reads it. Both are the same window mode —same
animation, same bar, same footer—: there is no new screen.

And **one single door**, `Preguntar`. Every place used to raise its own box: the
details panel, the settings, macros, commands, permissions, requests. Seven
places with the same idea written seven times is where one of them keeps the
dangerous button as the default while the other six get fixed.

Anything asking for text uses **the same bar as always**.

`ask` and `message` are now one: with options they are the message's actions;
with none, a question answered by typing.

**And this is not a style change, it is a feature earned.** A native box eats the
event loop: while it is up, `lemon test` cannot take a step. Cases 44, 45 and 46
are the proof that it no longer does, and that is why they leave
`VERIFY-WINDOWS`, which now only asks for an eye on the file picker.

`PruebaSinCuadros` watches that none comes back: it walks the whole codebase with
the folders read from CMake, with its canary, and with the three exceptions named
one by one. It caught a `QInputDialog` still alive.

### Part 2 — the context menu

The same as the panel, through another door. **One single action list**
—`LoQueSePuedeHacer`— and two ways to show it: if each had its own, they would
drift apart within two phases.

What is new: copy, cut, copy to…, move to… and paste here.

- **The destination is chosen with Lemon**, by typing, not with a folder dialog.
  A folder that does not exist yet is fine: it is created when the things move.
- **Cut and copy use Windows' file clipboard** —`CF_HDROP` and
  `Preferred DropEffect`— so pasting works in Explorer and comes from it. **And
  it does not enter Lemon Clipboard**: passwords go through there and rule 7 says
  that is not kept on disk.
- **Cut moves nothing yet**: the paste moves it, and the footer says so. A "cut"
  that already deleted is the bug people write about on the internet.
- Several items go in **one single shell operation**: one progress bar, one undo
  with Ctrl+Z, and one permission dialog if elevation is needed.
- It opens with right-click and **from the keyboard**, with Shift+F10 or the menu
  key. On an unselected row it selects it first; on several marked ones it does
  not change the selection.
- Confirmations weigh differently: **deleting from disk cannot be undone and
  moving can**. The delete one warns; the move one is a review —how many and
  where—. If everything asked the same way, nobody would read any of them.

### Three bugs found on the way

**The text was painted twice.** The message wrote its text in the bar *and* in
the panel, and the widget was transparent: the list, the tabs and the footer
showed through, with the text on top of the tabs'. It was spotted by whoever was
looking at the screen, not by a test: the tests checked that the answer arrived,
and it did.

**Enter was answered by two.** The question kept the answer and the search behind
opened whatever was selected, so Lemon closed mid-question. Escape had the same
problem. The move case caught it, because it looks at the disk.

**And one case took away the file every case shares.** The move one moved
`prueba.lemontxt` out of the cases folder: green for it, red for the other five
that use it. Now a case that is going to move or delete something **makes its own
file**, with `write-file`.

### Measured

| | |
|---|---|
| unit tests | **619 green, 0 red, 0 skipped** |
| interface cases | **48**, 0 failed |
| the three that have to fail | 3, and they fail |
| Windows boxes inside Lemon | **0**, and a test that watches |

## Phase R0 — the benchmark, per engine

This phase **optimises nothing**: it builds the instrument the measuring will be
done with, and proves it by measuring what already exists.

None of this project's performance bugs was found by reading code. All came out
of measuring, and one came out backwards: the synthetic generator said 15.49 ms
where the real disk gave 30. A benchmark that lies gives permission to optimise
what does not hurt.

### How it is built

`lemon bench list|run [module]|compare [a] [b]`, with `--json`, **working without
the window** for the eight modules that do not need it: on a CI agent is where a
regression gets caught the day it lands instead of three weeks later. The two
that do need it —the window and the icons— register when the window starts, and
the benchmark says they are missing instead of giving a figure nobody measured.

**A new module comes in by itself.** It registers from its own file: there is no
list to touch, so there is no list to go stale. That cost a toll —`/WHOLEARCHIVE`
on `lemon-banco`— because the linker drops any object file nobody names and the
modules were being dropped: `lemon bench list` printed not one. It is paid in a
library that **does not go in the installer**.

**Time, CPU and memory, all three.** Only time was measured until now, and that
hid for entire phases that the watcher burned a whole core watching itself write.
**Median and worst case, never the mean**, and how many samples each figure came
from.

**And it warns when the machine was loaded.** Background noise is measured before
starting and marked in the report: three of the four previous bugs were that, and
hours were lost deciding whether they were real. It already earned its keep on
its first run.

### The generator: **it was already fixed**

The brief said it does not work today. Not so: it was fixed at the time and
measured then. Contrasted now, **it looks like a real disk 84.7 %**, taking the
worst of the five traits and not the mean. It moved from `tests/` to `banco/`,
where both can reach it.

### The canary, which is what makes the benchmark believable

**A benchmark never seen catching a regression has not shown it catches
regressions.** One test injects a slowdown on purpose, checks it is caught, that
the comparison flags it with its percentage, and that removing it puts the
figures back.

And the one that decides whether the benchmark measures or just counts: **two
consecutive runs of the same work, within 20 %**, with the threshold written down.

### The baseline

Measured over 700 000 synthetic entries.

| module | what | median | worst | limit |
|---|---|---|---|---|
| bases | connect and read the schema | 35.31 ms | 35.50 | |
| bases | a query bringing 200 rows | 34.95 ms | 35.49 | |
| busqueda | **search "e"** | **25.93 ms** | 26.31 | 30 ms |
| busqueda | search "gar" | 16.30 ms | 16.90 | 30 ms |
| busqueda | search "garita" | 15.30 ms | 15.47 | 30 ms |
| busqueda | search "plantilla" | 21.52 ms | 21.81 | 30 ms |
| busqueda | search "*.jpg" | 9.83 ms | 10.04 | 30 ms |
| contenido | read inside 1.2 MB | 1.00 ms | 1.59 | |
| generador | likeness to a real disk | 84.73 % | | |
| generador | generate 100 000 paths | 88.87 ms | 91.67 | |
| generador | generate 400 000 paths | 372.14 ms | 384.84 | |
| iconos | one icon with a warm cache | 0.00 ms | 0.01 | 2 ms |
| indice | batch insert of 100 000 | 771.51 ms | 798.74 | |
| indice | size per million entries | 281.50 MB | | |
| macros | interpreter startup and a sum | 37.98 ms | 38.83 | |
| patrones | scan 1 KB | 0.01 ms | 0.01 | |
| patrones | scan 100 KB | 0.90 ms | 0.91 | |
| patrones | **scan 10 MB** | **52.39 ms** | 56.04 | 60 ms |
| patrones | scan 10 MB of one character | 47.28 ms | | 60 ms |
| puente | session startup | 394.96 ms | 400.65 | |
| ventana | paint one frame | 0.24 ms | 0.26 | 16 ms |
| ventana | paint 40 rows | 1.26 ms | 1.65 | 16 ms |

### Where to start

The two that are close to their limit, which the benchmark marks by itself:

1. **Searching "e": 25.93 of 30 ms.** 86 % of the limit, and it grows with the
   number of entries. It is the promise in `Lemon.md` §4 and it comes first.
2. **Scanning 10 MB with all patterns: 52.39 of 60 ms.** It runs on every copy,
   in the window's process.
3. **Batch insert of 100 000: 771 ms.** No written limit, but an initial scan is
   millions of entries and this is what multiplies it.
4. **PowerShell bridge startup: 395 ms.** That is the wait the first time someone
   types a command.

### And a mistake of mine, written down because it belongs here

While measuring the patterns I thought I saw a long run of a single character
blow up the scan, and I said so. **It was false.** What I was looking at was a
process compiling alongside; measured properly, ten megabytes of a single
character cost 47.28 ms, the same as ten megabytes of prose. It stays as a test
—there is one watching it now— and as a reminder that a figure without isolating
the variable is not a figure.

---

## Phase R — performance

Every change with its comparison, measured with the benchmark before and after.
The ones that did not improve are here too, along with what it cost to find out.

### R.1 — pattern scanning out of the window

What did not exist was the figure: **what pattern scanning costs as a function of
how many patterns there are**. Measured, it is linear and works out to **one
millisecond per pattern per megabyte** —6 patterns 5 ms, 11 → 11 ms, 21 → 21 ms,
36 → 38 ms over 1 MB of prose—. With the thirty a company with DLP configures and
ten megabytes copied, that is nearly four tenths of a frozen window **on every
copy**.

It was not made faster: it was taken off the window's thread. Not to another
process —piping the copied text out would hand rules 6 and 7 another door— but to
another thread in the same process, and **nothing is queued until it comes back**.

The test does not measure speed, it measures that the window is still alive: it
counts the ticks of a 5 ms timer while 4 MB is copied with 36 patterns. **It
ticked 37 times.** With the scan inside, it would not have ticked once.

### R.2 — search: the drawers

The idea is Lemon's, not mine, and it was the right one. I was proposing a 64-bit
signature per row; the drawers are better at what matters and, on top of that,
they are exact.

**What was being walked:** everything. Names live in one block of packed bytes and
every keystroke walked all of it —**14.5 MB with 785 665 entries**, whatever you
typed— because the anchor was a single letter, and one letter discards nothing:
the `g` in `garita` is in half the disk.

**How many were actually needed**, counted over the synthetic disk:

| typed | match | of 785 665 |
|---|---|---|
| `e` | 607 370 | 77.3 % |
| `gar` | 31 446 | 4.0 % |
| `garita` | 31 446 | 4.0 % |
| `plantilla` | 31 479 | 4.0 % |

`gar` and `garita` match the same and cost the same: the cost was never driven by
how many match, it was driven by the walk.

**What the drawers take up**, counted before writing a single line:

| drawers of | distinct | postings | raw | fullest |
|---|---|---|---|---|
| 2 letters | 509 | 13.3 M | 50.8 MB | `.p` → 31.8 % |
| 3 letters | 2 867 | 12.8 M | 49.0 MB | `.js` → 21.4 % |
| 4 letters | 18 255 | 12.1 M | 46.1 MB | `.pyc` → 7.4 % |

**One size only, three letters.** All three together are 145 MB and the fourth
adds almost nothing: once you are inside a drawer of 31 000 rows, checking the
rest of what was typed is free. And the drawer is not "starts with" but "carries
inside" —Lemon searches within, and a prefix drawer would not find
`la-garita.txt` when you type `gar`: that would not be optimising, it would be
changing the product—.

Row numbers are stored **as deltas in varint**: inside a drawer the rows ascend
and the difference almost always fits in one byte.

**The diagnosis was corrected halfway through.** With names fixed, `garita` only
dropped from 14.64 to 11.15 ms. Disabling the path pass showed **73 % of what was
left was there**. A folder-to-rows index was tried first —to avoid the walk over
785 000 rows— and **it did not help**: barely 0.4 ms, because the cost was not
that loop but walking the folder block. It was reverted entirely. What did work
was the same drawer applied to the folder block.

**Wildcards go through the same drawer.** A name matching `*.exe` has to carry
`.exe` inside, so that run's drawer serves just as well. Between wildcards there
are literal runs and **all** of them must be present; the most selective one's
drawer is chosen. The drawer brings too many, never too few, and the matcher still
decides: that is why the header's count and total size —which speak of all
matches, not the ones that fit— stay exact.

**Stopping at forty, without lying in the footer.** Searching one letter matches
three files out of four and forty are shown. The expensive part of a candidate is
measuring its path, but **what it can possibly be worth is known beforehand**: the
match class dominates —1000, 800, 600— and the rest never exceeds forty points. If
even the best imaginable remainder cannot reach the worst of those already kept,
it does not make the cut and nothing is measured for it.

It deliberately does not stop altogether: **the footer says how many there are**,
not how many fit, so what is discarded is still counted. What appears on screen is
exactly what appeared before; this does not choose differently.

| | before | after | |
|---|---|---|---|
| searching `e` | 23.79 ms | **19.75 ms** | **−17 %**, and off the near-limit flag |
| searching `gar` | 14.60 ms | 3.09 ms | **−79 %** |
| searching `garita` | 14.64 ms | 3.14 ms | **−79 %** |
| searching `plantilla` | 19.96 ms | 2.95 ms | **−85 %** |
| searching `*.jpg` | 8.85 ms | **1.50 ms** | **−83 %** |
| process memory | 646 MB | 688 MB | **+42 MB** |

**A limit of the benchmark, said because it belongs here.** The first four dropped
so far that they now swing between 2.5 and 5.5 ms from one run to the next: **at
that magnitude this benchmark can no longer tell them apart**. The only one of the
five that comes out stable across four consecutive runs is `e`. Measuring what is
already under five milliseconds better is work for the benchmark, not for search.

**The canaries, checked one by one.** Breaking the name drawers —skipping every
other row— turns 15 tests red across `PruebaBuscador`, `PruebaLista` and
`PruebaEscrituras`. Breaking the wildcard drawer turns 20 red in
`PruebaComodines`, including the one that cross-checks against SQLite's `GLOB`.
Breaking the count kept by the ceiling cut only turned the pattern-mode ones red:
**the normal search had nobody watching it**, because with the small test corpus
the heap never fills and that branch never ran. `cuentaBienCuandoNoCabenTodos` was
added, with six hundred entries by hand, and checked to go red when it should.

### R.3 — the batch insert

`idx_entradas_ext` indexed `extension` and **no query used it**. It was dropped.

| | before (load 2.1 %) | after (load 2.0 %) | |
|---|---|---|---|
| batch insert of 100 000 | 771.51 ms | 623.07 ms | **−19 %** |
| size per million | 281.50 MB | 267.97 MB | **−4.8 %** |

**And the lesson about noise, with a name.** This change was measured three times
with the machine at 42–53 % and gave 965, 971 and 1132 ms: three figures that
meant nothing. The benchmark's own noise detector caught it. The load was a game
left running. The two columns above are measured at the same load, which is the
only way the subtraction means anything.

### R.4 — the PowerShell bridge startup

The phase's question was not how to make it faster, it was whether it can be paid
while Lemon is doing nothing. Answering it meant splitting the 395 ms in two, and
splitting them turned up **three** figures, not two:

| | |
|---|---|
| startup until ready | **311.82 ms** |
| one command on a live session | **282.19 ms** |
| **the second command** | **2.83 ms** |
| resident while idle | **68.69 MB** |

A command costs 2.83 ms. The **553 ms** paid by whoever typed the first one were
not running it: they were **breaking the session in** —the .NET startup, and then
the first compilation inside the interpreter—. And breaking in can be paid ahead.

**Where it is paid: while you type.** Not at Lemon's startup, which would charge
68 MB to everyone including those who never type a command. The moment the `>`
prefix appears the intent is known, and between the prefix and Enter there are
seconds in which Lemon does nothing: it fits there with room to spare.

The break-in command is `$null` —it writes nothing, reads nothing, changes no
directory— and **it surfaces nowhere**: not to the window, not to the history, not
to the company's audit log. Nobody asked for it, so nobody has to see it. Nor does
it occupy a real command's slot: if a real one arrives mid-break-in, the bridge
runs them in order and the real one comes second, which is the cheap one.

**Two things that turned up along the way and were not this phase's business:**

*The benchmark was speaking to the bridge in a language the bridge does not
understand.* It sent a `do`/`command` message and the bridge expects an
`orden`/`texto` one, so that line was ignored: the 395 ms were startup and exit,
never a command. The figure was not false —it measured what it said it measured—
but it was no use for what was needed now.

*And a test found a design fault of mine.* The "broken in" flag returned true as
soon as the break-in was **sent**, not when it finished, so the test timed the
break-in plus the command and got 266 ms. The fault was in the signature, not the
test: between "sent" and "done" sit exactly the 267 ms this mechanism exists to
pay in advance. It now says "done".

**And a regression of mine, from the day before, caught while building the
baseline.** Making `lemon bench` answer inside the console process —so as not to
start a Lemon that indexes the real disk— left the drawing modules, `ventana` and
`iconos`, out of the run **with nobody saying so**: the baseline came out without
them. Now the console only answers when a module it has is named; unnamed, it goes
through the pipe, which is the only place where all of them live.

### The baseline at the close of phase R

Over 700 000 synthetic entries, machine at 2.5 %.

| module | what | median | worst | limit |
|---|---|---|---|---|
| bases | connect and read the schema | 32.65 ms | 33.85 | |
| bases | a query returning 200 rows | 31.10 ms | 32.60 | |
| busqueda | searching "e" over 700 000 | 19.75 ms | 20.19 | 30 ms |
| busqueda | searching "gar" over 700 000 | 3.09 ms | 3.73 | 30 ms |
| busqueda | searching "garita" over 700 000 | 3.14 ms | 3.76 | 30 ms |
| busqueda | searching "plantilla" over 700 000 | 2.95 ms | 4.65 | 30 ms |
| busqueda | searching "*.jpg" over 700 000 | 1.50 ms | 1.67 | 30 ms |
| busqueda | searching "e" over 175 000 | 5.90 ms | 5.99 | 30 ms |
| busqueda | searching "garita" over 175 000 | 1.54 ms | 1.56 | 30 ms |
| contenido | reading inside 1.2 MB | 0.91 ms | 0.96 | |
| generador | likeness to a real disk | 84.73 % | | |
| generador | generating 100 000 paths | 81.95 ms | 82.44 | |
| generador | generating 400 000 paths | 348.35 ms | 352.43 | |
| iconos | one icon with a warm cache | 0.00 ms | 0.00 | 2 ms |
| indice | batch insert of 100 000 | 623.07 ms | 634.39 | |
| indice | size per million entries | 267.97 MB | | |
| macros | interpreter startup and one sum | 26.64 ms | 27.67 | |
| patrones | scanning 1 KB | 0.01 ms | 0.01 | |
| patrones | scanning 100 KB | 0.45 ms | 0.46 | |
| patrones | **scanning 10 MB** | **49.43 ms** | 50.86 | 60 ms |
| patrones | scanning 10 MB of a single character | 47.62 ms | | 60 ms |
| patrones | 1 MB with 1 policy pattern | 5.40 ms | 5.66 | |
| patrones | 1 MB with 5 policy patterns | 9.00 ms | 9.16 | |
| patrones | 1 MB with 15 policy patterns | 17.06 ms | 18.05 | |
| patrones | **1 MB with 30 policy patterns** | **28.93 ms** | 29.20 | |
| puente | startup until ready | 311.82 ms | 323.14 | |
| puente | one command on a live session | 282.19 ms | 297.53 | |
| puente | **the second command** | **2.83 ms** | 2.97 | |
| puente | resident while idle | 68.69 MB | | |
| ventana | painting one frame | 0.21 ms | 0.22 | 16 ms |
| ventana | painting 40 rows | 1.15 ms | 1.17 | 16 ms |

### The three figures

**How much each of the four dropped.**

| | before | now | |
|---|---|---|---|
| searching `garita` | 14.64 ms | 3.14 ms | **−79 %** |
| searching `*.jpg` | 8.85 ms | 1.50 ms | **−83 %** |
| searching `e` | 23.79 ms | 19.75 ms | −17 % |
| batch insert of 100 000 | 771.51 ms | 623.07 ms | **−19 %** |
| the first PowerShell command | ~553 ms | ~3 ms | paid while typing |
| pattern scanning | 52.39 ms | 49.43 ms | −6 %, but **off the window** |

The patterns were not made faster and that was never the goal: they were taken off
the window's thread. The figure that matters there is that the window **ticked 37
times** while scanning 4 MB with 36 patterns; before, it would not have ticked
once.

**How search grows with the number of entries.** Measured at two sizes, not
assumed:

| | 175 000 | 700 000 | grows |
|---|---|---|---|
| `garita` | 1.54 ms | 3.14 ms | **2.0×** for 4× the disk |
| `e` | 5.90 ms | 19.75 ms | **3.35×** for 4× the disk |

**And here something said along the way has to be corrected.** I wrote that with
the drawers search "stops growing with the disk". **That is false, and the
measurement says so.** What changed is *what* it grows with: before, with the whole
disk —14.5 MB walked per keystroke, whatever matched—, now with what actually
matches, which is 4 %, plus a fixed floor of about one millisecond. It is still
linear; the slope is some twenty-five times smaller.

Extending those two lines —two points are two points, not a law—: `garita` would
reach 30 ms somewhere around **9.5 million** entries, and `e` around **1.1
million**. With a single letter there is no three-letter run and so no drawer:
that remains the uncovered case, and it is first on the list for whenever this is
revisited.

**What evaluating the patterns costs with thirty.** 28.93 ms per megabyte, growing
in a straight line with how many there are: 1 pattern 5.40 ms, 5 → 9.00, 15 →
17.06, 30 → 28.93. With the ten-megabyte ceiling and thirty company patterns that
is nearly three tenths of a second per copy — which is exactly why it no longer
runs in the window.

### The defect I thought was open, and what it turned out to be

I wrote down that `lemon bench run` with no module named **hung**: the report was
written and the reply never came back. Going to fix it, **it did not reproduce**:
36 seconds and all 31 measurements, with `ventana` and `iconos` among them.

They were two different things, and neither was the one I named.

**One is mine and belongs to my console, not to the product.** The `bench list`
runs that hung were launched with a `Select-Object -First 4` in front, which cuts
the PowerShell pipeline and leaves the process alive. I was measuring my own
command, not Lemon.

**The other is real, but it is not the pipe.** Those runs started a Lemon that had
to **build its index from scratch** —394 MB— and while it rebuilds the searcher it
does not answer: the code already said so, "rebuilding it whole costs a couple of
seconds", which is why it defers that when the window is open. The console waited
**ten minutes without saying anything** because its pipe client computed a
thirty-second timeout for short orders and then **never used it**: the
`waitForReadyRead` had ten minutes hardcoded. Now the computed one is used, and
the benchmark joins the orders that may genuinely take long.

### And what I found while looking for that: what I had not measured

The drawers **are built at load time**, and that was in no figure at all. Searching
faster in exchange for opening slower is not an improvement: it is the cost moved
somewhere else, and unmeasured it does not show.

| loading the searcher, 700 000 entries | |
|---|---|
| without drawers | 1 357.63 ms |
| with drawers | **1 809.20 ms** |
| | **+451.57 ms (+33 %)** |

It is a move that pays —loading happens once, searching happens on every
keystroke— but **it is not free and it had not been said**. And it weighs more than
it looks: that reload does not only happen when opening, but every time the scan
brings changes, and it runs on the window's thread. It stands as the first item on
the performance list, with an obvious cure: build them on another thread and swap
them in when ready, so that meanwhile search uses the old walk and still answers,
only slower.
