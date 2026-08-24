# Phase 2 — Macros

The specification for Lemon's next phase, the first after the ten in the original
document. The same rule applies: if something is not here, you ask before making
it up.

This document describes **what is going to be built and why**. Subphase **2.1 is
done** —the interpreter in its process, shut in, with no verbs at all—; from 2.2
onwards there is no code yet.

---

## 1. What it is

A macro language so that everyone can automate their own things from Lemon.

You write a macro, you give it a name, and it shows up among your favourites. You
pick it and it runs: it moves files, opens a whole project, cleans a folder, sets
the machine up for work. Whatever you want, not what occurred to us.

Lemon already knows how to **find** things and to **act** on them. Macros are the
third leg: **chaining** what it already knows how to do, with a bit of logic in
between.

### The example that explains everything

The verbs are in English —they are contract, §5— and the comments are in the
language of whoever writes them, which are not.

```lua
-- Sort the downloads
-- requires: read, move

local drawers = {
  jpg = "Images", png = "Images", gif = "Images",
  pdf = "Documents", docx = "Documents", xlsx = "Documents",
  zip = "Archives", rar = "Archives", ["7z"] = "Archives",
}

local loose = lemon.search("*.*", { folder = lemon.folder("downloads") })
local moved = 0

for _, thing in ipairs(loose) do
  local drawer = drawers[thing.extension]
  if drawer then
    lemon.move(thing.path, lemon.folder("downloads") .. "\\" .. drawer)
    moved = moved + 1
  end
  lemon.progress(moved, #loose, "Sorting " .. thing.name)
end

lemon.say(moved .. " files put where they belong")
```

Forty seconds of work every week, done once and for good.

---

## 2. Rules that are not up for negotiation

These are Lemon's own, applied to a place where they matter far more: here the
user writes code that runs on their machine.

1. **A macro never runs inside Lemon.** A separate process, like the content
   reader and like the command session. An infinite loop, a macro that gets it
   wrong, one that opens a two-gigabyte file: none of that can freeze the window
   or bring Lemon down.

2. **A macro does not talk to Windows. It talks to Lemon.** There is no raw file
   access, no network, no processes. There is a list of verbs —the same ones the
   command line already has— and outside that list there is nothing. What Lemon
   does not know how to do, neither does the macro.

3. **Every macro declares what it needs, and the user is asked the first time.**
   Like an app on a phone. A macro that only reads cannot delete. One that wants
   to run commands says so right at the top, in plain words, and you have to give
   it permission while looking at it.

4. **Nothing is installed out of sight.** A macro that arrives from outside is
   shown whole before it is saved, with its permissions highlighted. There is no
   "trust me".

5. **The Windows folder is still out.** And everything Lemon already excludes. A
   macro cannot reach what the index does not reach.

6. **It can always be stopped.** Escape cuts the macro that is running, the same
   way it cuts a command.

---

## 3. Why Lua, and what it costs

**It is a new dependency.** The fourth, after Qt, SQLite and the .NET bridge. The
original document says dependencies are not added without justifying them, so
here is the justification and also the bill.

### What it costs

- **32 C files** —sixty counting headers—, with no build system of its own. MIT
  licence, in `third_party/lua/LICENSE`.
- **215 KB**: that is what the whole of `lemon-macro.exe` takes up, Lua inside.
- Nobody but Lemon sees it. The user does not read "Lua" anywhere in the
  interface, just as they do not read "SQLite" or "FTS5".

> **Amendment, 22/08/2026.** This document said "they compile inside `core` and
> that is that". **That is not what was done, and the change is for the better:
> only `lemon-macro.exe` links it.**
>
> The window does not need an interpreter —the macro runs in another process— and
> what is linked ends up getting used: leaving Lua inside `lemon-core` opens the
> door to someone one day evaluating a macro on the window's thread without
> anyone noticing. It is the same argument that took `Qt6::Network` out of
> `lemon-core`.
>
> And it goes further: **`lemon-macro.exe` does not link `lemon-core` either**. It
> does not have the index open, it does not know where the settings live, it has
> nothing to touch anything with. That is what makes "the process has no hands"
> (§4) true in the linker and not only in the intention.
>
> Measured: Lua adds **0 bytes** to `lemon.exe`.

### Why that one and not another

**It is not because it is small.** It is because it is the only one you can
**take things away from**.

A Lua interpreter starts with an empty table of globals if you want it to. You
put exactly the verbs you decide inside it and nothing else: there is no `io`,
there is no `os`, there is no `require`. A macro cannot get to where we did not
let it because **the path does not exist**, not because we are watching it.

The alternatives that were considered:

| | why not |
|---|---|
| **PowerShell**, which is already there | It cannot be limited. Any macro would have the whole machine from its first line, and that is exactly what we do not want. It also takes almost a second to start. |
| **JavaScript** (QJSEngine, which comes with Qt) | Zero new dependencies and it sandboxes well. But it drags in the whole Qt Qml engine, it weighs a lot more, and its run-time error handling is worse for someone who is learning. It is the **second choice** if Lua is ruled out. |
| **A language of our own** | Months of work to have something worse. And nobody wants to learn a language that is only good here. |

Lua also has an advantage that is not talked about much: **it is learned in an
afternoon**. Someone who has never programmed can copy the example above, change
the extensions and have something of their own working. That is the audience.

> **Decided: Lua.** It is a dependency and the rule says you ask; it was asked
> and the answer was yes. It stands as the fourth, alongside Qt, SQLite and the
> .NET bridge.

---

## 4. Architecture

```
   Lemon (the window)                     lemon-macro.exe
   ┌────────────────────┐                 ┌──────────────────────────┐
   │ Favourites         │                 │  interpreter             │
   │  ★ Sort downloads  │──── launches ──▶│   no io, no os,          │
   │  ★ Open project    │                 │   no network, no require │
   │                    │                 │                          │
   │ Command session    │◀─── NDJSON ────│  the `lemon` table:      │
   │  (live output,     │     over the    │   search, open, move,    │
   │   bars, Escape)    │     pipe        │   copy, say…             │
   └────────────────────┘                 └──────────┬───────────────┘
            ▲                                        │
            │                        every verb goes back and asks
            └────────────────────────────────────────┘
                  Lemon does the work. The interpreter only asks.
```

Three pieces, and the third is the one that matters:

**`lemon-macro.exe`** — one more process, sibling to the indexer and the bridge.
It receives the macro on its input, reports on its output in NDJSON —the same
lines `VistaComandos` already understands— and dies when it finishes or when it
is cut.

**The `lemon` table** — the only thing the macro can touch. Each verb does not
*do* the thing: it **asks for it**. The interpreter sends "I want to move this
there" over the pipe, Lemon checks the permissions, does it itself, and answers.
The macro's process has no hands.

This is what makes the sandbox real and not an ornament: even if someone managed
to escape the interpreter, the process they are in has nothing to do harm with.
It does not have the index open, it does not have administrator rights, it has
nothing.

**The permission catalogue** — it lives in Lemon, next to each macro. It is
checked in Lemon, never in the interpreter.

---

## 5. The surface: what a macro can ask for

The same verbs as the command line, with the same names. Whoever knows how to use
`lemon search` knows how to write `lemon.search`.

### This is contract

**The canonical names are in English.** A macro is code somebody writes once and
that is later copied to another machine, pasted into a ticket or shared with a
colleague. A macro written in Madrid has to run in Berlin, and that does not hold
if a verb's name depends on the language of whoever wrote it. It is exactly the
same problem as the console, and it is solved the same way (`Lemon.en.md` §4).

**The Spanish names stay as permanent aliases.** They are not deprecated: they
work and they are going to keep working. What appears in the documentation, in
the examples that ship, and in error messages is the canonical one.

A macro's **comments** are not contract: they are written in whatever language.

### Searching and looking — permission: **read**

```lua
lemon.search(text, options)   -- returns a list            alias: buscar
lemon.details(path)           -- size, dates, type         alias: detalles
lemon.exists(path)                                         alias: existe
lemon.folder(which)           -- "downloads", "documents", "desktop"…
                                                           alias: carpeta
lemon.favorites()                                          alias: favoritos
```

The fields of what they return too: `path`, `name`, `extension`, `size`,
`modified`, `type`, `favorite`. They are the same keys as `--json`.

### Acting — permission: **open**

```lua
lemon.open(path)                                           alias: abrir
lemon.open_with(path, destination)  -- a destination from Lemon.en.md §2.6
                                                           alias: abrir_con
lemon.reveal(path)                                         alias: mostrar_en_carpeta
lemon.copy_path(path)                                      alias: copiar_ruta
lemon.copy(text)              -- to the clipboard          alias: copiar
```

### Moving things — permission: **move**

```lua
lemon.move(from, to)                                       alias: mover
lemon.copy_file(from, to)                                  alias: copiar_archivo
lemon.make_folder(path)                                    alias: crear_carpeta
lemon.rename(path, name)                                   alias: renombrar
```

### Throwing things away — permission: **trash** (always asks the first time)

```lua
lemon.trash(path)                                          alias: a_la_papelera
```

There is no deleting without the recycle bin. The command line has it with
`--yes` because there is somebody typing there; a macro can run on its own.

### Talking to whoever runs it

```lua
lemon.say(text)                     -- in the window's footer     alias: decir
lemon.message(text, ms)             -- a Lemon message            alias: mensaje
lemon.progress(done, total, what)   -- the bar that already exists
                                                                  alias: avanzando
lemon.ask(text, options)            -- returns what was chosen, or nil
                                                                  alias: preguntar
lemon.pick_file(filter)                                           alias: elegir_archivo
```

**`say` and `message` are not the same, and the difference matters.**

`say` leaves a line in the footer. It is for reporting as you go: "moving the
third of twenty". It lasts until something else writes there, and a macro that
touches files makes the list refresh and the footer get rewritten. For what is
happening that is fine; for the result, it is not.

`message` is **the Lemon message** (`ESTADO.en.md` §2): the window appears with
its animation, the bar says the phrase in place of the box you type in, and it
goes away with the same animation in reverse. It is for **the result**, which is
what has to be read.

- The second argument is in milliseconds. **`0`, which is the default, means it
  stays until it is dismissed** with a key or a click. A second is fine for
  "copied", which is something you have just done and already know; it is not
  fine for a macro's result, which has to be read.
- **With the window closed it does not open it**, and it returns `false`. Rule 4
  governs: a macro running while you do something else (§11.3) does not drag you
  back.

### Asking with the window closed

`ask` and `pick_file` **stop the macro waiting for an answer**, and a macro
survives the window being closed (§11.3). One that runs with no window and asks
cannot wait forever.

> **With the window closed, `ask` and `pick_file` return `nil` at once**, which
> is exactly the same as if the dialog had been closed. There is no new case to
> learn: a macro that handles "nobody answered" already handles this.
>
> Opening the window to ask would be interrupting, and that is rule 4.

### Favourites and aliases — permission: **favorites**

```lua
lemon.add_favorite(path, alias)                            alias: anadir_favorito
lemon.remove_favorite(path)                                alias: quitar_favorito
```

### The emergency exit — permission: **run**

```lua
lemon.run("Get-Service | Where-Object Status -eq 'Running'")
                                                           alias: ejecutar
```

This is PowerShell, and with it a macro reaches all of Windows. It goes apart on
purpose, with its own permission, with a different warning when granting it, and
marked in the macro list with a symbol you can see. It is the difference between
"this macro sorts my downloads" and "this macro can do anything".

---

## 6. The permissions

They are declared at the top of the macro, in a comment. No odd syntax:

```lua
-- requires: read, move
```

**Permission names are stable and they are not sentences.** Whether the macro
starts depends on that line, so it cannot depend on the language it was written
in. The eight:

| permission | what it opens |
|---|---|
| `read` | searching and looking |
| `open` | opening things |
| `move` | moving and copying files |
| `trash` | sending to the recycle bin |
| `favorites` | adding and removing favourites |
| `clipboard` | copying to the clipboard |
| `run` | running PowerShell commands |
| `net` | network requests (§10; arrives in the APIs phase) |

The word `requires:` has its alias: `necesita:` works the same, and so do the
permission names —`leer`, `abrir`, `mover`, `papelera`, `favoritos`,
`portapapeles`, `ejecutar`, `red`—.

**What is shown to the user is translated**, from the phase 0 text catalogue. The
permission screen does not say `read`: it says what that means.

```
   Sort the downloads wants to:

     See what is on your machine
     Move and copy files

   [ No, thanks ]                [ Allow ]
```

Rules:

- **What is not declared cannot be done.** Calling a verb without its permission
  cuts the macro with an error you can read: "This macro tried to delete
  something and it does not have permission for that".
- **They are granted once** and stay saved with the macro. They can be taken away
  from the settings, in their own tab.
- **Changing the macro asks again** if the permissions change.
- **`run` and `net` are never granted quietly**, not even when re-editing.

---

## 7. Where they live

Loose files, one per macro:

```
%ProgramData%\Lemon\macros\
    sort-downloads.lua
    open-project.lua
    free-up-space.lua
```

In files and not in the index, for three reasons: they are edited with any
editor, they are copied to another machine, and **they survive a reinstall**.

> **Done.** This depended on separating what the user creates from what Lemon
> derives, because uninstalling took the whole data folder away. It is done now:
> `tuyo.db` and the settings stay, the index goes. See `PROGRESS.md`, "Deuda 1".

The granted permissions go in **`tuyo.db`**, next to the favourites: they are
state belonging to this installation and a person granted them while looking, so
they are derived from nothing and cannot be lost when the index is rebuilt.

---

## 8. What you see

Nothing new to learn. It all falls into pieces that already exist.

**In the results** — a macro comes out as one more favourite, with its name and
its own icon, in **a group of its own with a heading and a counter**: the groups
are kept strictly apart and a macro is not an application, nor a folder, nor a
file.

> **Decided (2.4): only the ones you have starred show up.**
>
> Whether every macro should appear when searching was left open. It should not:
> typing "sort" has to keep returning files, and something that **does** things
> only appears there if you put it there. It is also the literal reading of this
> section —it comes out as one more favourite— and the one that surprises
> nobody.
>
> The rest are not lost: they are launched **by their alias**, from the Macros tab
> in the settings, or from the console. Starring a macro is saying "I use this one
> so much I want it to hand", which is exactly what the star means for everything
> else.

**Enter on a macro is not Enter on a file.** Opening a `.txt` you did not mean to
is annoying; running a macro that deletes things is not. The footer already says
at all times what Enter will do, and that solves half of it. The other half:

- A macro with **delete** permission or with **`run`** is told apart at a glance
  in the row, with the same symbol that marks it in the macro list.
- And it **asks for confirmation before running**, with the button that does
  **not** run selected to begin with, as in phase 6's permanent deletion.
- A macro with no dangerous permissions **asks nothing**. If everything asked,
  nobody would read any confirmation.

**While it runs** — the command session, exactly as it is: the macro's name at
the top, what it is saying below, the bars from `lemon.progress` drawn as real
bars, Escape to cut it.

**When it finishes** — whatever the macro says with `lemon.message` comes out as a
Lemon message and **stays until you dismiss it**. That is what makes the result
readable: the footer gets rewritten by the first refresh of the list, and a macro
that moves files causes one.

**When typing** — a macro with an alias is launched by typing its alias, like any
favourite.

**In the settings** — a new tab, **Macros**, next to the five that already exist.
The list, what permissions each one has, a button to edit it and another to
remove it.

**When creating one** — a simple editor inside Lemon: the text, highlighted the
way commands already are, and a try button that runs it without saving it.

**From the command line** — `lemon macro run <name>`, `lemon macro list`,
`lemon macro add <file>`. The rule from the original document still stands: what
can be done in the window can be done in the console.

---

## 9. How the work is divided

Same as the previous ten: each one compiles, runs and is tested before moving on
to the next.

| | what | accepted when |
|---|---|---|
| ~~**2.1**~~ **Done** | The interpreter in its process, with no verbs at all. It reads a macro, runs it, reports over NDJSON, lets itself be cut. | ~~A macro that only adds numbers gives its result in the window. An infinite loop is cut with Escape and Lemon does not notice.~~ Both, as interface cases. `PROGRESS.en.md`. |
| ~~**2.2**~~ **Done** | The reading and acting verbs. The pipe there and back. | ~~The sort-the-downloads example works from beginning to end.~~ As an interface case, with real files. `PROGRESS.en.md`. |
| ~~**2.3**~~ **Done** | The permissions: declaring them, asking for them, saving them, enforcing them. | ~~A macro without delete permission that calls `trash` is cut with a message that makes sense.~~ As an interface case. `PROGRESS.en.md`. |
| ~~**2.4**~~ **Done** | Saving them, seeing them among the favourites, launching them with an alias. | ~~A macro is created, given an alias, the alias is typed and it runs.~~ As an interface case. `PROGRESS.en.md`. |
| ~~**2.5**~~ **Done** | The settings tab and the editor. | ~~A macro is created, tried, edited and deleted without leaving Lemon.~~ Four interface cases. `PROGRESS.en.md`. |
| ~~**2.6**~~ **Done** | `lemon macro` on the command line, with `--json`. | ~~Everything from the window can be done from a console.~~ And **with no window**. `PROGRESS.en.md`. |
| ~~**2.7**~~ **Done** | Four or five example macros that ship, turned off. | ~~Someone who installs Lemon can read one, understand it and change it.~~ Five, in both languages. `PROGRESS.en.md`. |
| ~~**2.8**~~ **Done** | `run`, the way out to PowerShell. It comes last: it is all the risk in one place. | ~~A macro with `run` does not run without somebody having seen the screen and granted it; re-editing asks again; `Escape` cuts it the way it cuts a command.~~ Four interface cases. `PROGRESS.en.md`. |

---

## 10. What is **not** done in this phase

Writing it down matters as much as the rest.

- **There are no macros that fire on their own.** Not on a schedule, not when a
  file appears, not when the machine starts. A macro runs because someone chose
  it. The other thing is another phase and another conversation about security.
- **There is no downloading macros from the internet.** No store, no repository,
  no updates. They are copied by hand, like any other file.
- **There are no third-party libraries inside a macro.** There is no `require`.
  What there is, is what Lemon gives.
- **There is no network in this phase**, and when there is it will not be network
  at will. Never raw sockets and never direct access: what there will be are
  **requests Lemon makes on the macro's behalf** —`lemon.api.run`,
  `lemon.api.request`— under the `net` permission, with the list of domains
  declared in the macro itself. The macro asks, Lemon does, same as with
  everything else. **It arrives in the APIs phase; until then it does not
  exist**, and if something has to be downloaded it is done with `lemon.run` and
  its permission, in plain sight.

  **The general rule this is the exception to** is the eighth in `Lemon.en.md`
  §0: *Lemon does not talk to the internet. Never on its own. The only thing that
  leaves the machine is the requests you write and fire yourself.* No telemetry,
  no checking for a new version, no remote catalogues, no crash reports.

  And this is **its only foreseen exception**, one that does not break it but
  keeps it: the request is written by the user in their macro, the `net`
  permission is declared by the macro, the domains are declared by the macro, and
  the permission screen shows them one by one before the first time. Lemon still
  does not talk to the internet on its own: the macro you wrote does, when you
  launch it. Any other door to the network —one Lemon opens by itself, a factory
  list of domains, a `net` permission that comes granted— breaks the rule and
  does not get in.
- **There is no interface of its own.** A macro does not draw windows. It speaks
  through the footer, through the progress bar and through `lemon.ask`, and
  nothing else.

---

### And it now exists: the network and databases

The above was written when neither existed. Both do now, in the same shape: **the
macro asks, Lemon does**, and the permission is declared with its list.

    -- requires: net(api.example.com), db(sales)

    local r = lemon.api.run("create-customer", { environment = "staging" })
    local rows = lemon.db.query("sales", "SELECT id, name FROM customers")
    local shape = lemon.db.schema("sales", "customers")

Both forms work —`lemon.db.query` and `lemon.db_query`— and lead to the same
place.

**With no list you reach nowhere.** Bare `net` reaches no domain and bare `db`
enters no database: a permission that does not say where is a permission to go
anywhere, and one of those databases holds the customers.

Writes obey the same rules as the console: if the connection is not writable, the
macro does not write either; an `UPDATE` or a `DELETE` with no `WHERE` never
runs, whoever asks; and against production the connection's name has to be passed
in `confirm`. A macro asking does not make it something else.

## 11. What has to be decided before starting

1. ~~Lua or JavaScript?~~ **Lua.** Decided, and noted as the fourth dependency in
   `Lemon.en.md` §7.
2. ~~Do the examples ship or are they installed separately?~~ **They ship,
   turned off.** Done in 2.7. *Shipped* means they are in the macros folder from
   the first run, and show up in the Macros tab and in `lemon macro list`.
   *Turned off* means **no star**, so they do not appear among the results until
   somebody stars them. They are written the first time and only the first time:
   whoever deletes one does not find it back, because putting back what somebody
   deleted is arguing with the user.
3. ~~What happens with a macro that takes five minutes?~~ **Decided: it keeps
   running.** See §11.3 below, which develops it in full. It is the only
   exception to "a click outside discards the session", and that is why it is
   also written in `Lemon.en.md` §2.1.
4. ~~Does `lemon.run` go in now, or in 2.8?~~ **In 2.8, the last one.** Done.
   Leaving it for last allowed having the safe macros working before that door
   was opened, and the case that tested it found that `Escape` cut the macro and
   **left the command running in Windows**. `PROGRESS.en.md`.

---

### 11.3 A macro that takes five minutes

This decides architecture, so it is written down before the first line of code.
The clash is real: today closing the window discards the session, and `Esc` is
what cuts a macro —with the window closed there is no `Esc` and nowhere to report
what is happening—.

**The macro survives the window being closed.** It already runs in its own
process; killing it on close would be throwing work away over a click outside.
And a macro that sorts downloads or frees up space is precisely the one that
takes time: the one you have most reason to leave running while you do something
else.

**What it reports is not lost.** It piles up in Lemon, not in the window. When
you open it again, what happened while you were not looking is there, from the
beginning and in order. This is an **explicit exception** to "a click outside
discards the session", and it is written in `Lemon.en.md` §2.1 so that it does
not stand as one more loose contradiction. Closing the window is looking away,
not cancelling.

**Nothing interrupts.** Rule 4 still governs: no system notifications, and no
window opening by itself when it finishes. The tray icon may say so discreetly
—it is Lemon's window in its own icon, not a system notification— and that is
all. If you have just gone off to something else, Lemon does not drag you back.

**It has to be stoppable without the window.** Three ways, and all three do the
same: an entry in the tray's right-click menu, `lemon macro stop`, and `Esc` when
the window is in front. A macro that cannot be stopped without opening a window
is a macro that is frightening to launch.

**One macro at a time, and the second is refused.** Several in parallel multiply
the possible states for nothing: there is no use case that asks for it and there
certainly are two macros touching the same folder. **It is refused, not queued**,
and this is the part that had to be decided: a queue with the window closed
starts by itself later, at a moment nobody chose, and that is exactly what rule 2
does not want. When the second is launched, the footer says which one is running
and offers to stop it; from the console, `lemon macro run` returns the "busy"
code and says which.

**And a cap.** A macro that has been running too long cuts itself off and reports
it: an infinite loop with the window closed is a process that stays there
forever. **Thirty minutes by default**, adjustable in the settings, and a macro
can ask for more in its header —what it asks for is shown on the permission
screen, next to the rest—. When it is cut, it says so like any other ending: in
what piled up, for when you open it again.

**And when you quit Lemon, it stops.** `lemon quit`, Quit in the tray menu or
logging out of Windows take the macro with them, reporting that it was left
half-done. An orphan process working on your files, with nothing in the tray to
say so and no way to stop it, is worse than losing what it had done.

---

## 12. Before this

**Nothing. The three things that were missing are done and measured.**

- ~~Re-reading files that change.~~ Done. The watcher notes the path and the
  content reader picks it up; before, a modified file was never read again.
  `PROGRESS.md`, "Deuda 2".
- ~~Separating what the user creates from what Lemon derives.~~ Done. `tuyo.db`
  survives uninstalling, checked end to end. `PROGRESS.md`, "Deuda 1". Section 7
  depended on this.
- ~~Writing phase 10 down in `PROGRESS.md` and in `VERIFY-WINDOWS.md`.~~ Done.

What is worth keeping in mind when starting: phase 0 left a text catalogue with
stable keys and a test that prevents writing loose sentences in the code. **The
permission screen and the macros' error messages come from there**, not from
hand-written strings.
