# Lemon Help

Everything Lemon can do, and how to do it.

> **This is not on the internet.** This page is generated on your own machine,
> from the version of Lemon you have installed, and opens from your disk. There
> is no connection behind it, nothing is sent anywhere, and it works just the
> same with no network. Change version and the page changes with you.

---

## Opening Lemon

Lemon waits by the clock and comes up with a shortcut.

| shortcut | what it opens |
|---|---|
| `Alt + Space` | the search bar |
| `Ctrl + Alt + V` | what you have copied |
| `Ctrl + Alt + C` | grab a piece of the screen |

All three can be changed in **Settings → General**. `Escape` always closes.

![The bar, just opened](capturas/barra.png)

**The first run takes a while.** Whole disks have to be walked and that takes
minutes: Lemon says so with a notice and a bar, and meanwhile it will not let you
search. Searching half a list does not answer less, it answers **wrongly**. The
second time and every time after, it opens and searches straight away.

---

## Searching

Type and it appears. Nothing to press to begin.

![Typing](capturas/buscando.png)

| key | what it does |
|---|---|
| `↑` `↓` | move through the list |
| `Enter` | open what is selected |
| `Ctrl + Enter` | choose **where** it opens |
| `Ctrl + Click` | select several |
| `Tab` | change tab |
| `Escape` | close |

The **tabs** at the top split what there is: everything, apps, files and
favourites. Each number says how many there are, not how many fit on screen.

### Wildcards

If they are on in **Settings → Search**:

| you type | it brings |
|---|---|
| `*.jpg` | every image |
| `toll*.sql` | whatever starts with `toll` |
| `report?.pdf` | `report1.pdf`, `report2.pdf`… |
| `D:\assets\*.png` | only inside that folder and below |

In this mode the header says **how many there are and what they all weigh**, not
just the ones you can see.

![Searching with wildcards](capturas/comodines.png)

### Inside the files

With **Search inside files** on, Lemon also keeps what text documents say inside,
and finds them by their contents. What has been read is shown in **Settings →
Search**.

### Favourites and short names

The star marks what you use every day: with an empty bar, that is what shows up.
And a favourite can be given a **short name** —an alias— to call it with two
letters.

![Favourites](capturas/favoritos.png)

---

## The prefixes

A symbol in front of what you type takes you somewhere else. **They are symbols
and not words on purpose**: if `db` were a prefix, anyone searching for a file
called `db-backup.zip` would stop finding it.

| prefix | takes you to |
|---|---|
| `>` | a PowerShell command |
| `/` | your macros |
| `#` | a database query |
| `@` | your API requests |

Type just the symbol and you get the whole list of that kind. When a search finds
nothing, Lemon reminds you of them right there.

![The prefixes, when nothing is found](capturas/prefijos.png)

---

## What you can do with a result

Right-click —or `Shift + F10`— opens the list of what can be done with whatever
is selected: open, show the folder, copy the path, copy, cut, paste here, copy
to…, move to…, send to the recycle bin or delete.

![What can be done](capturas/menu.png)

**Copy to…** and **Move to…** pick the destination with Lemon, by typing, not
with a Windows folder box. Cutting moves nothing until you paste. And with
several files selected it is **one single operation**, not one per file.

Deleting and moving **do not weigh the same**: moving asks once, deleting from
the disk asks separately because there is no recycle bin behind it.

---

## Commands

Type `>` and the command. `Enter` with nothing opens a **session** that stays
open: variables are remembered between commands, `↑` brings back the previous
ones, and the folder follows `cd`.

![A command session](capturas/sesion.png)

The session is broken in while you type, so the first command does not wait.
`Escape` cuts whatever is running without closing the session.

It is configured in **Settings → Commands**: turning it on or off, changing the
prefix, asking for confirmation before running, and keeping the history or not.

---

## Macros

A macro is a piece of Lua that does something for you. They are written in
**Settings → Macros**, with the editor inside Lemon.

![The macros tab](capturas/macros.png)

Every macro **declares what it needs** on its first line:

```lua
-- requires: read, clipboard
```

And those permissions are what it is allowed to do: read, write, move, trash,
delete, clipboard, favourites, net or run. **What it does not declare, it cannot
do.** A macro that deletes or reaches Windows is marked in the list and asks
before running.

**Trying does not save**: you can run it while you write it without leaving a
half-finished macro among the ones that work.

To call it from the bar, type `/` and its name —or its short name—.

---

## Databases

Added in **Settings → Data**. What gets stored is the connection string; **the
password is taken out of it and goes to the Windows Credential Store**, never to
a file.

![Databases](capturas/datos.png)

Each connection carries two switches that decide a lot:

- **Allow writing** — without it, only reading.
- **Is production** — with it, anything that writes asks you to **type the name
  of the connection**, not one more `Enter`. One more `Enter` is the same gesture
  again, and the gesture is exactly what has to be broken. And there an `UPDATE`
  or a `DELETE` with no `WHERE` does not run, confirm it or not.

Outside production they do run: emptying a table in development is what people do
every day.

Type `#` and the query to run it from the bar. **It is not fired as you type**: a
row appears saying what is about to be asked and against which database, and
`Enter` sends it.

![A query from the bar](capturas/consulta.png)

Whatever comes back is shown as a tree you can filter by typing.

![The answer, as a tree](capturas/arbol.png)

---

## API requests

Also in **Settings → Data**. They are created inside Lemon, in parts: address,
verb, parameters, headers, authentication, cookies and body.

![The request editor](capturas/peticion.png)

**No token lives here.** In *Auth* you write the **name** of the credential; the
value is in the Windows Credential Store and is resolved in the process that goes
out, which is the only one that ever sees it.

**Environments** hold the starting address —development, staging, production— and
carry their own production switch. **Header sets** are groups reused across
requests.

Type `@` and its name to send it from the bar.

---

## What you have copied

`Ctrl + Alt + V` opens the list of what you have copied. Search it by typing, and
`Enter` puts it back on the clipboard.

![The clipboard](capturas/portapapeles.png)

**None of this is written to disk. Ever, not even encrypted.** It lives in memory
and goes with Lemon. And if your company configures patterns —cards, identity
documents, keys— whatever matches **never makes it into the list**.

---

## Grabbing the screen

`Ctrl + Alt + C` dims the screen so you can drag a rectangle. What you grab goes
to the clipboard and can be saved.

---

## Settings, one by one

Opened with the cog in the bar. **Everything takes effect right away**: there is
no save button.

### General

![General](capturas/general.png)

| setting | what it does |
|---|---|
| Start with Windows | Lemon waits in the tray |
| Tray icon | a click opens it, right-click gives the menu |
| Open Lemon | the shortcut; it warns you if another app already uses it |
| Theme | dark, light or whatever Windows says |
| Language | Spanish, English or whatever Windows says |
| Transparency | turn it off if it stutters over a game |
| Sound on opening | |
| Monitor | where it appears with several screens |

### Search

![Search](capturas/busqueda.png)

| setting | what it does |
|---|---|
| Show apps first | they head the list even if a file matches better |
| Accept wildcards | `*.jpg`, `?`, `folder\*.png` |
| Search inside files | finds documents by what they say |
| Search the web | `Enter` with nothing selected sends what you typed to the browser |
| Browser | which one opens the web |
| Notice changes right away | what is created or deleted shows up without waiting |
| Hide what you cannot open | files without permission do not show |
| Include Windows system files | the ones Windows marks as its own |
| Work out folder sizes | |
| Drives and folders | what gets indexed and what is left out |
| Network folders | specific folders, not whole drives |

**Leaving out** takes folders and also names: `node_modules`, `*.tmp`.

### Commands

![Commands](capturas/comandos.png)

Turning PowerShell on, the prefix, confirming before running, and keeping the
last 50 commands or not.

### Favourites

The order of the list, whether they show on opening, and each one's short name.

### Windows

![Windows](capturas/windows.png)

| setting | what it does |
|---|---|
| "New folder with Lemon" in the right-click menu | on the desktop and in any folder |
| Respect the Windows file association | turn it off and your rules win |
| What opens each kind of file | your rules per extension |

### Macros

The list, what permissions each one has, editing and removing. Removing takes
**two clicks**: the first one asks.

### Data

Databases, requests, environments and header sets.

### Help

This page. The button opens it in your browser, from your own disk.

![The help tab](capturas/ayuda.png)

---

## From the console

Lemon can also be driven by typing. `lemon --help` lists everything.

```
lemon                     opens the window
lemon search <text>       searches
lemon open #1             opens result number 1
lemon fav ...             your favourites
lemon clip ...            what you have copied
lemon index status        how the index is doing
lemon db query ...        a query
lemon api run <name>      a request
lemon macro run <name>    a macro
```

With `--json` it answers in JSON, for a program to read. And it works **with no
graphical session**: on a continuous integration agent, `lemon macro run` and
`lemon db query` work just the same.

---

## What Lemon does not do

These are not limitations: they are promises.

**What you copy is never written to disk.** Ever, not even encrypted.

**Passwords and tokens do not live in the settings.** What is stored is their
name; the value is in the Windows Credential Store.

**Lemon does not talk to the internet** except when you ask it to: a request to
an API or a query to a server. No telemetry, no version checks, nothing that goes
out on its own.

**Nothing interrupts.** With the window closed, Lemon asks nothing and does not
open itself.

**What takes time runs in another process**, so the window never sits frozen.

**The log records what was asked, never what came back.** If your company turns
auditing on, what is kept is what was asked —with comments and query text
stripped— and not what it answered.
