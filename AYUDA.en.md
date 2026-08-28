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
| `&` | your workflows |

Type just the symbol and you get the whole list of that kind. When a search finds
nothing, Lemon reminds you of them right there.

![The prefixes, when nothing is found](capturas/prefijos.png)

![Typing `/`: your macros, and nothing else](capturas/macros-prefijo.png)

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

![Before pressing Enter: what is about to run](capturas/comando-previa.png)

![And the session, with the command already run](capturas/sesion.png)

The session is broken in while you type, so the first command does not wait.
`Escape` cuts whatever is running without closing the session.

It is configured in **Settings → Commands**: turning it on or off, changing the
prefix, asking for confirmation before running, and keeping the history or not.

---

## Macros

A macro is a small piece of code that does something for you: the thing you do
by hand ten times a day, written once. You write them in **Settings → Macros**,
in the editor Lemon brings with it.

![The macros tab](capturas/macros.png)

### How to make one

1. **Settings → Macros → New.**
2. Give it a **name** —the one you will see when you type `/`— and, if you want,
   a **short name** so two letters are enough to call it.
3. The first line says **what it needs**. Without that it can do nothing:

   ```lua
   -- requires: read, clipboard
   ```

4. Write what it does. **Try runs it without saving it**, so you can get it
   wrong as many times as you need without leaving a half-written macro among
   the ones that work.
5. **Save.** From then on you call it by typing `/` and its name.

### The first one, three lines long

Copies today's date in the format you always use:

```lua
-- Copy today's date
-- requires: clipboard

lemon.copy(os.date("%Y-%m-%d"))
lemon.say("Date copied")
```

Save it, type `/date` and that is it. The first two lines are not decoration:
the top one is what you read in the list, and the `requires` one is the only
reason it may touch the clipboard at all.

### One that does real work

Sends the old installers in your downloads folder to the recycle bin, asking
first:

```lua
-- Clean installers out of Downloads
-- requires: read, trash

local loose = lemon.search("*.msi", { folder = lemon.folder("downloads") })

if #loose == 0 then
  lemon.say("Nothing to clean")
  return
end

if lemon.ask("Bin " .. #loose .. " installers?", {"Yes", "No"}) ~= "Yes" then
  return
end

for n, thing in ipairs(loose) do
  lemon.progress(n, #loose, thing.name)
  lemon.trash(thing.path)
end

lemon.say(#loose .. " sent to the bin")
```

What `lemon.search` gives back is a list, and every thing in it carries `name`,
`path`, `extension`, `size` and `type`.

### One that returns a value

A macro can **end by giving something back**, and then it is good for more than
itself: that value is what gets copied, what gets shown, and what something else
can use afterwards.

```lua
-- The customer code for today
-- requires: db(sales)

local r = lemon.db.query("sales",
  "SELECT code FROM customers WHERE active = 1 ORDER BY joined DESC LIMIT 1")

return r.rows[1][1]
```

**A macro that returns nothing cannot be chained.** That is on purpose: what
does not say what it gives cannot give anything to anyone.

### Asking whoever runs it

`lemon.ask` stops the macro and waits. And **you can say what kind of thing you
are asking for**, which is what keeps the sum from being done with rubbish:

```lua
lemon.ask("How many dollars?", { type = "number" })  -- 1.234,56 or 1,234.56
lemon.ask("How many boxes?",   { type = "int" })     -- no decimals
lemon.ask("From what date?",   { type = "date" })    -- 26/08/2026 or 2026-08-26
lemon.ask("Are you sure?",     { type = "bool" })    -- Yes / No, as buttons
lemon.ask("What is it called?",{ type = "text" })    -- anything
lemon.ask("Which currency?",   { options = {"USD", "EUR", "Bs"} })
```

| what you ask for | what is accepted | what comes back |
|---|---|---|
| `number` | `1234,56`, `1.234,56`, `1,234.56` | `1234.56` — always with a dot |
| `int` | `7` | `7`. A `7.4` **does not pass**: nothing is rounded behind your back |
| `date` | `2026-08-26`, `26/08/2026`, `26-8-2026` | `2026-08-26` |
| `bool` | the buttons | `true` or `false` |
| `options` | one of the ones you list | the one that was picked |

**What does not hold up does not even get typed.** When a number is being asked
for, the bar only lets you type digits and one separator: a letter never gets in,
and pasting goes through the same filter. The separator is **the one you use**
—comma or dot, both work— and what comes back always has a dot.

And what is halfway there does get typed: «-», «1,» or «12.3» are not numbers yet
and you have to be able to type them to reach one. What is refused is what can no
longer become one.

If what is there still does not hold up —an empty box, an impossible date— the
question **does not close**: it says what was needed and keeps waiting, with what
you typed still there.

And **what comes back is already in its final form**: the number with a dot and
no thousands separator, the date as `yyyy-mm-dd`. Returning the raw text would
leave that work to every macro, and the second one that forgets sends the value
wrong and nobody finds out.

With the window closed, `lemon.ask` returns `nil`: a macro can still be running
when nobody is watching, and waiting forever is not an option.

### The `lemon` object, in full

Everything a macro can ask for hangs off `lemon`. There is nothing else: if it is
not here, a macro cannot do it.

Each thing has **its English name and its long-standing Spanish one**, and both
work: `lemon.search` and `lemon.buscar` are the same. The two families —`db` and
`api`— can be written with a dot or an underscore: `lemon.db.query` and
`lemon.db_query`.

---

#### Talking to whoever runs it — no permission

Saying things does not reach anybody's anything, so it needs no permission. It is
what separates a macro that works in the dark from one that explains itself.

| you write | what it does | what it gives back |
|---|---|---|
| `lemon.say(text)` | one line in the window's footer | `true` |
| `lemon.message(text)` | **a Lemon message**, in the middle, until dismissed | `true` if shown |
| `lemon.message(text, ms)` | the same, but leaves on its own after `ms` | `true` if shown |
| `lemon.progress(done, total, what)` | the progress bar, the usual one | `true` |
| `lemon.ask(text, how)` | asks and **waits**; see the section above | what was answered, or `nil` |
| `lemon.pick_file(filter)` | the file chooser | the path, or `nil` |

**`say` and `message` are not the same, and the difference matters:**

```lua
lemon.say("Sorting…")             -- one line below, the next one overwrites it
lemon.message("34 files moved")   -- stays until you close it
```

`say` is for narrating; `message` is **for the result**. By default a message
**does not leave on its own**: what a macro produces is something to be read, and
vanishing after a thousand milliseconds is exactly what stops it being read. If
you want the short notice, ask for it: `lemon.message("Copied", 1000)`.

**With the window closed, `message` does not open it.** It returns `false` and
the macro carries on. That is Lemon's fourth rule: nothing interrupts, and a
macro can be running while you do something else. Same with `ask`: it returns
`nil` instead of waiting forever.

**And `return` is the fourth one.** What a macro returns comes out as a message
when it finishes, and it is also **what the next step of a workflow can use**. A
macro with no `return` does its work but hands nothing to anyone.

```lua
lemon.progress(3, 10, "march-report.pdf")   -- «3 of 10 · march-report.pdf»
```

---

#### Looking — permission `read`

| you write | what it gives back |
|---|---|
| `lemon.search(text, options)` | a list of what was found |
| `lemon.details(path)` | a table of what is known about it, or `nil` if it is not there |
| `lemon.exists(path)` | `true` or `false` |
| `lemon.folder(which)` | where that folder of yours is |
| `lemon.favorites()` | the list of what you have starred |

**What `search` brings back.** A list; every thing in it has:

```lua
{ name = "report.pdf",  path = "D:\Papers\report.pdf",
  extension = "pdf",    size = 20481,   type = "file" }   -- or "folder"
```

And it takes two options: `{ folder = "…" }` to search inside one folder only,
and `{ limit = 50 }` for how many it brings at most.

**What `details` brings back.** The same, plus the date:

```lua
{ name = …, path = …, extension = …, size = …, type = …,
  modified = "2026-08-26T14:03:11Z" }
```

**The folders `folder` knows**, by name in both languages:

`downloads` · `documents` · `desktop` · `pictures` · `music` · `videos` ·
`home` · `temp` — and `descargas`, `documentos`, `escritorio`, `imagenes`,
`musica`.

---

#### Acting — permission `open`

| you write | what it does |
|---|---|
| `lemon.open(path)` | opens it with whatever it opens with |
| `lemon.open_with(path, destination)` | opens it **with that destination** of yours |
| `lemon.reveal(path)` | opens the folder and points at it |

#### Copying — permission `clipboard`

| you write | what it does |
|---|---|
| `lemon.copy(text)` | puts that text on the clipboard |
| `lemon.copy_path(path)` | puts the path |

It goes through the same door as everything you copy, so **your patterns apply**:
if your company blocks card numbers or ID documents, what matches does not get in
even when a macro copies it.

#### Moving things — permission `move`

| you write | what it does |
|---|---|
| `lemon.move(from, to)` | moves |
| `lemon.copy_file(from, to)` | copies |
| `lemon.rename(path, name)` | renames |
| `lemon.make_folder(path)` | creates the folder |

#### Binning — permission `trash`

`lemon.trash(path)` sends it to the recycle bin. **There is no deleting without
the bin**: what cannot be undone is not handed to a macro.

#### Favourites — permission `favorites`

`lemon.add_favorite(path, alias)` and `lemon.remove_favorite(path)`.

---

#### Databases — permission `db(which)`

```lua
-- requires: db(sales)
local r = lemon.db.query("sales", "SELECT id, name FROM customers LIMIT 5")
```

What comes back carries `columns` —the names— and `rows` —the rows—, so
`r.rows[1][2]` is the second column of the first row.

`lemon.db.schema("sales", "customers")` gives back a table's columns with their
types.

**The permission carries the list, and with no list it enters none.** A bare `db`
would be permission to enter every configured database, and the customers are in
one of them. And the writing rules are the same as in the bar: if the connection
does not allow writing, neither does the macro.

#### Requests — permission `net(where)`

```lua
-- requires: net(api.example.com)
local r = lemon.api.run("create-customer")        -- a saved one
local s = lemon.api.request({ verb = "GET", url = "https://api.example.com/x" })
```

Both give back the same:

| field | what it holds |
|---|---|
| `code` | 200, 404… |
| `json` | the response already parsed, if it was JSON |
| `body` | the response as text |
| `headers` | the headers that came back |
| `ms` · `bytes` | how long it took and how big it is |
| `file` | where the whole thing landed, if it was large |

**Where it may go is checked on this side**, with the address already resolved —
and that holds for saved requests too: a request being saved does not make it
trusted.

#### Windows — permission `run`

```lua
-- requires: run
local r = lemon.run("Get-Service | Where-Object Status -eq 'Running'")
```

Gives back `{ code = 0, output = "…", cancelled = false }`.

**With this a macro reaches all of Windows**, and that is all of the risk at
once. Which is why it has its own permission, is marked in the list with a
warning, and **is never granted quietly**.

---

#### What it was given from outside

`lemon.input` is a table with whatever whoever launched it put there —a workflow
fills it—. Empty when you run it by hand, so `lemon.input.whatever` can always be
asked for without blowing up. It is also called `lemon.entrada`.

---

#### And what no macro can do

This is not a list of what is missing: it is what **is not going to be there**.

- **No deleting without the bin.** `trash` and nothing else.
- **No reading any file you like.** It searches, it looks at what is known about
  a file and it moves it; the contents are not read.
- **It does not reach where the index does not.** Excluded folders are excluded
  for everyone, and there is no separate list for macros.
- **No network without saying where**, no databases without saying which.
- **It does not fire on its own.** Lemon is not a scheduler: that is what the
  console and the Windows task scheduler are for, and that task belongs to them.

### The permissions

What the macro **does not declare, it cannot do**, however it is written.

| permission | lets it |
|---|---|
| `read` | look at the index and at folders |
| `open` | open things |
| `clipboard` | copy |
| `move` | move, copy, rename, create folders |
| `trash` | send to the recycle bin |
| `favorites` | star and unstar |
| `db(sales, stock)` | ask **those** databases, not the others |
| `net(api.example.com)` | go out to **those** hosts, not to others |
| `run` | run things on Windows, which is all of Windows |

The last two are never granted quietly. A macro that deletes or that reaches
Windows is marked in the list with a warning and asks before it runs.

---

## Databases

### How to add one

1. **Settings → Data → Add database.**
2. Give it a **short name** —`sales`, `staging`— which is how you will call it.
3. Paste the **connection string** you were given.
4. Decide the two switches, which is the part that really matters.

![Databases](capturas/datos.png)

The password is **taken out of the string and put in the Windows Credential
Manager**. It is not written anywhere in Lemon's settings.

| switch | what changes |
|---|---|
| **Allows writing** | without it that connection only reads: an `INSERT` is not even attempted |
| **Is production** | anything that writes asks you to **type the name of the connection**, and an `UPDATE` or a `DELETE` with no `WHERE` does not run, confirm it or not |

One more `Enter` is the same gesture again, and the gesture is exactly what has
to be broken. Outside production those two do run: emptying a table in
development is what people do every day.

### How to query

Type `#` and the query. **It is not fired as you type**: a row appears saying
what is about to be asked and against which database, and `Enter` sends it.

```
#SELECT id, name, city FROM customers ORDER BY id
```

![A query from the bar](capturas/consulta.png)

If you have several databases, `#sales: SELECT …` picks which one it goes to.
Without that it goes to the default one, set in **Settings → Data**.

### How to read what comes back

The answer opens as a **tree**: one branch per row and, inside each one, the
column name with its value next to it. No counting columns with your finger.

![The answer, as a tree](capturas/arbol.png)

| key | what it does |
|---|---|
| `↑` `↓` | move |
| `→` `←` | open and close a row |
| typing | filter: only the branches that match stay |
| `Ctrl + C` | copy: on a value, the value; on a row, the whole row |
| `Ctrl + Shift + C` | copy **the whole answer**, with the column names |
| `Escape` | back to the bar |

`Ctrl + Shift + C` takes all of it **as a table**: one line with the column
names and one per row, tab separated. That is what a spreadsheet understands
when you paste it, which is where a query ends up more often than anywhere
else. And every time you copy something, the footer says so.

**You see the whole answer, not a sample.** The row cap is in **Settings →
Data**; if you need many more than that, the usual thing is to narrow the query
itself —a `WHERE`, a `LIMIT`— because nobody reads ten thousand rows by hand.

### Writing

An `INSERT`, an `UPDATE` or a `DELETE` shows **beforehand** what it is going to
do and against which database. On a connection marked as production you have to
type its name for it to go out.

---

## API requests

A request is **created and saved inside Lemon**, with all of its parts. Then you
fire it by typing `@` and its name, as many times as you like.

### The simplest one there is

A `GET` and nothing else: **Settings → Data → Add request**, name `status`, verb
`GET`, address `https://api.example.com/health`, save. It now fires by typing
`@status`. No headers, no body, no credential: the parts you leave empty are not
sent.

### A real one, part by part

1. **Settings → Data → Add request.**
2. **Name**: `create-customer`. It is what you will type after `@`.
3. **Verb and address**: `POST` and `https://api.example.com/v1/customers`.
4. The tabs below are the parts; fill in the ones you need.

![The request editor](capturas/peticion.png)

| tab | what goes there |
|---|---|
| **Params** | what goes after the `?`, in pairs. You see it in the address as you type. |
| **Headers** | `Content-Type: application/json`, and whatever you were told to send. |
| **Auth** | the **name** of the credential, never its value. |
| **Cookies** | in pairs, like the headers. |
| **Body** | what gets sent. For JSON, JSON. |

5. **Save.** It now fires with `@create-customer`.

### Authentication

![In *Auth* goes the name, never the value](capturas/peticion-auth.png)

**No token lives here.** In *Auth* you pick the kind —basic, `Bearer`, a key in
a header— and write the **name** of the credential. The value is in the Windows
Credential Manager and is only resolved at the moment of the call.

Which means you can show your settings, copy them to another machine or keep
them wherever you like without handing out your credentials along with them.

### Environments

An **environment** holds the base address —development, staging, production—
and has its own production switch. The same request serves all three: you change
environment, not request.

**Header sets** are groups of headers you reuse: the same five, put in at once
on every request that needs them.

### How to read what comes back

Same as a query: a tree you filter by typing. At the top you get the response
code, how long it took and how big it is.

A large response **does not leave the window stuck**, and `Escape` really cuts
it: it stops downloading, not just being looked at.

---

## Chaining: a query, a call, and another call

What you actually need is almost never a query or a request on its own: it is
**the value from one going into the next**. The id that comes out of the
database goes in the body of the `POST`; the token the login call gives back
goes in the header of the one after it.

You write that **in a macro**. A macro can query a database, fire a saved
request and build another one out of what just came back, and it does it in the
order you wrote: there is nothing to guess.

### The whole example

```lua
-- Register in the CRM the customer that is missing
-- requires: db(sales), net(api.example.com)

-- 1. where the value comes from
local r = lemon.db.query("sales",
  "SELECT id, name FROM customers WHERE crm IS NULL ORDER BY id LIMIT 1")

if #r.rows == 0 then
  lemon.say("None left to register")
  return
end

local id, name = r.rows[1][1], r.rows[1][2]

-- 2. the token, from a request you already have saved
local session = lemon.api.run("login")
local token = session.json.access_token

-- 3. and the call that needed it
local made = lemon.api.request({
  verb = "POST",
  url = "https://api.example.com/v1/customers",
  headers = {
    ["Authorization"] = "Bearer " .. token,
    ["Content-Type"] = "application/json",
  },
  body = '{"external": ' .. id .. ', "name": "' .. name .. '"}',
})

lemon.say("Registered: " .. made.code)
```

### What you need to know to write one

**What a query gives back.** `lemon.db.query` gives a table with `columns` —the
names— and `rows` —the rows—. `r.rows[1][2]` is the second column of the first
row. If you are pulling out a single value, narrow it with `LIMIT 1`: taking the
first of seven rows and carrying on is the mistake nobody sees, because the
thing works, sends the `POST`, and goes with the wrong customer.

**What a call gives back.** `lemon.api.run` and `lemon.api.request` give a table
with:

| field | what it holds |
|---|---|
| `code` | the response code: 200, 404… |
| `json` | the response already parsed, if it was JSON |
| `body` | the response as text |
| `headers` | the headers that came back |
| `ms` · `bytes` | how long it took and how big it is |
| `file` | where the whole thing landed, if it was large |

A very large response does not arrive in `json` or `body` —it does not fit in
memory—: that is what `file` is for. Chaining is done with responses of
kilobytes.

**The permissions are the list, not the door.** `db(sales)` lets it ask `sales`
and no other database; `net(api.example.com)` lets it go to that host and no
other. And that holds for saved requests too: a request being saved does not
make it trusted, and if it points somewhere the macro did not declare, it does
not go out.

**What changes things still asks.** A saved `POST` or `DELETE` warns beforehand
just as it would if you fired it by hand, and against a production environment
you have to type its name. A macro asking for it does not turn it into something
else.

---

## Workflows: chaining without writing the order

The section above chains things by writing a macro. A **workflow** does the same
without writing code and, above all, **without writing the order**: you say
where each value comes from and Lemon works out what goes first.

You build them in **Settings → Data → Add a workflow**, and fire them by typing
`&` and the name.

### How to make one

1. **Settings → Data → Add a workflow.** Name it: `create-customer`.
2. Add a step. Every step has:
   - a **name** —`auth`, `customer`, `create`—, which is how the others call it;
   - **what it is**: a macro, a query or a saved request;
   - **which one**: the macro name, the SQL statement, or the request name;
   - and **what it puts in**, in pairs: `body.id`, `headers.Authorization`.
3. In any of those values you can write `{{otherStep.field}}`. That is the whole
   mechanism: you are not stating an order, you are saying where the value comes
   from.
4. At the top, at all times, you read **the plan**: the order things will happen
   in. It comes out of what you wrote.
5. **Try does not save.** And **Save will not save a broken one.**

### An example

| step | what it is | which | what it puts in |
|---|---|---|---|
| `auth` | request | `login` | |
| `customer` | query | `SELECT id FROM customers WHERE crm IS NULL LIMIT 1` | |
| `create` | request | `create-customer` | `headers.Authorization` = `Bearer {{auth.token}}`<br>`body.id` = `{{customer}}` |

The plan follows on its own: **auth → customer → create**. And if tomorrow
`create` stops needing the token, the order changes without you touching
anything.

### Where each value comes from

`{{step}}` on its own means «whatever that step gave back, if it is a single
thing». `{{step.field}}` goes inside: `{{auth.token}}`, `{{create.data.id}}`.

And three rules are what make this trustworthy rather than merely convenient:

- **A query that brings several rows does not give a value.** It stops and says
  how many. Taking the first of seven and carrying on is the mistake nobody
  sees: the workflow works, sends the `POST`, and goes with the wrong customer.
  If you want the first one, ask for it with `LIMIT 1`.
- **With no column named, it only works if the query brings one.** If it brings
  several, it stops and tells you which ones there are so you can pick.
- **A macro that returns nothing cannot be chained.** What does not say what it
  gives cannot give anything to anyone.

A workflow that breaks these **is not saved**, and it tells you what the problem
is —duplicate names, a step that does not exist, two steps waiting for each
other—. That is caught on save and not on the run: an error that shows up
halfway through has already made half the calls, and those do not come back.

### Running it

Type `&` and the name. The row says **how many steps it is before anything is
touched**.

Before each step, Lemon shows what is about to happen and against what —**with
the values already in place**, not with the braces— and waits. Asking while
showing `{{auth.token}}` would be no question at all.

If a step fails, **it stops**: the ones behind it depended on it. But they still
come out in the result, marked as not run: a report with three steps where the
workflow had seven lies by omission, and the first thing you want to know when
something fails is how far it got.

### From the console

```
lemon flow list                      what there is
lemon flow show create-customer      the plan, touching nothing
lemon flow run create-customer --yes run the whole thing
```

With no window there is nobody to ask, so `--yes` is needed in writing. And that
is how it is left running overnight: **the thing that schedules is your
company's task scheduler**, not Lemon.

---

## From nothing to a workflow: the whole example

The sections above explain each piece on its own. This one puts them all
together, step by step, with a real case: **turning dollars into bolivars with
today's rate**, which comes from a public API.

By the end you will have three things saved —a request, a macro and a workflow—
and one key that does all of it.

---

### 1. The request: fetching the rate

**Settings → Data → Add request.**

| field | what goes in |
|---|---|
| Name | `rate-bcv` |
| Verb | `GET` |
| Address | `https://puntochevere.com/api/bcv/tasa` |

Nothing else: no headers, no body, no credential. **Save.**

Try it by typing `@rate-bcv` and pressing `Enter`. It answers this:

```json
{
  "moneda": "USD",
  "fecha_valor": "2026-08-26",
  "bs_compra": 785.550801,
  "bs_venta": 787.5196
}
```

Note the name of the field you care about: **`bs_venta`**. You will need it in
step 3.

---

### 2. The macro: ask and multiply

**Settings → Macros → New.** Name: `dollars-to-bolivars`.

```lua
-- Turn dollars into bolivars with today's rate
-- requires: clipboard

-- The rate is **not fetched here**: the step before it in the workflow hands it
-- over, and it arrives in `lemon.input`. That way the same macro works for
-- today's rate, for one from a given date, or for one typed by hand: where the
-- number comes from is the caller's business.
local rate = tonumber(lemon.input.rate)
if not rate then
  return "This macro is a step: run it with  &dollars-to-bolivars"
end

-- A **number** is asked for: the bar will not let letters be typed, and it does
-- not matter whether you write it with a comma or a dot.
local howMuch = lemon.ask(
  "How many dollars?  (today: " .. string.format("%.4f", rate) .. " Bs)",
  { type = "number" })

local dollars = tonumber(howMuch)
if not dollars then return end

local bolivars = dollars * rate
local said = string.format("%.2f USD  x  %.4f  =  %.2f Bs", dollars, rate, bolivars)

lemon.copy(string.format("%.2f", bolivars))
return said
```

**Try** runs it without saving it. As there is no workflow yet, no rate reaches
it and it will tell you exactly that. **Save.**

Two things about that macro that hold for any other:

- **`return` is what the step gives back.** With no `return`, the macro does its
  work but hands nothing to anyone: it cannot be chained, and you will not see a
  result, only a «done in 12 ms».
- **`lemon.input` is what it was given.** Empty when you run it on its own, full
  when a workflow runs it.

---

### 3. The workflow: chaining them

**Settings → Data → Add a workflow.** Name: `dollars-to-bolivars`.

**First step:**

| field | what goes in |
|---|---|
| Step name | `rate` |
| What it is | Request |
| Which | `rate-bcv` |

**Second step:**

| field | what goes in |
|---|---|
| Step name | `sum` |
| What it is | Macro |
| Which | `dollars-to-bolivars` |
| What it puts in | name `rate`, value `{{rate.bs_venta}}` |

And there is **the whole mechanism**:

```
{{ rate . bs_venta }}
    │       └── the field of what it answered
    └────────── the name of the step
```

Nowhere did you say that `rate` goes before `sum`. You said it without meaning
to when you wrote `{{rate.bs_venta}}`: to hand that value over, it has to have
been fetched. Look above the editor: **the plan already says `rate → sum`**.

**Save.** If something does not add up —a name that does not exist, two steps
waiting for each other— it will not save and it tells you what the problem is.

---

### 4. Running it

Type **`&dollars`** and press `Enter`.

```
&dollars
  ▸ dollars-to-bolivars           2 steps
```

What happens, in order:

1. Lemon shows you **the first step** with its address and waits for a yes.
2. It fetches the rate.
3. It shows you **the second** and waits for another yes.
4. The macro asks you for the dollars. **Only digits can be typed.**
5. And the result comes out as a message: `100.00 USD x 791.3248 = 79132.48 Bs`,
   with the number already copied to the clipboard.

The first time it will also ask permission for the macro —the clipboard one—.
That is granted once; if you later change the macro, it asks again.

---

### What you would change for your case

| if you want… | change… |
|---|---|
| another API | the request's address, and the field inside `{{…}}` |
| the value to come from your database | step 1 becomes a **query**, and `{{step}}` with no field if it brings a single column |
| to send the result somewhere | add a third step, a request, with `body.total` = `{{sum}}` |
| to run it overnight, on its own | `lemon flow run dollars-to-bolivars --yes` from the task scheduler |

---

## Lemon Pie: test a web application and walk away with the evidence

A test case is a file. You write it, you run it, and out comes a report you can
send.

What sets it apart from the usual tools is not the browser: it is **everything
around it**. Preparing the data, verifying against the database, and producing
the evidence — today every team writes that by hand and throws it away on the
next project. Here all four live in the same file, with one report.

```lua
-- requires: browser(intranet.company.com), db(sales)

case({
  id     = "TC-A07",
  title  = "A duplicated toll is not processed twice",
  ticket = "US759581",
})

step("Sign in", function()
  expected("The panel opens")
  web.go("https://intranet.company.com/signin")
  web.type("@user", "qa_automation")
  web.type("@password", cred("intranet"))
  web.click("text:Sign in")
  web.wait("#panel")
  actual("It opened: " .. web.title())
end)

step("The toll shows up exactly once", function()
  expected("One row, in pending state")
  local rows = evidence.query("sales",
    "SELECT state FROM tolls WHERE id = ?", { "A-17" })
  assert_rows(rows, 1)
  assert_equal("P", rows[1].state)
end)
```

And you run it:

```
lemon pie run cases\toll.lua --report report.html
```

**The browser comes inside Lemon.** Nothing to install, and a suite runs the
same on your machine as on the CI agent — which is exactly where suites start
failing for reasons that are not the product.

### What you need to know to start

**The permission carries its list of sites**, and without a list it goes
nowhere:

```lua
-- requires: browser(intranet.company.com, api.company.com)
```

And the list is not enforced by trusting what you wrote: **requests are
intercepted**. If the permission names three sites, the browser does not reach a
fourth — not by navigating and not by loading an image.

**Selectors are detected by shape**, with no dialect to declare: `#user` is an
id, `.row` a class, `//div[…]` an XPath, `@save` the test attribute, and
anything else CSS. `text:Save` searches by what is read and `label:Email` by the
field's label. The one to push for is `@`: it is the only one that does not
break when somebody changes the layout.

**A step that fails does not bring down the rest.** Stopping is the default — a
sign-in that fails makes the next eight meaningless — and `step.soft` carries
on. The steps that no longer run **still show up in the report**, marked: one
with seven steps where the case had ten lies by omission.

**And a step that checked nothing does not come out as passed**, it comes out as
setup.

### What comes out at the end

A report **in a single file, with nothing from outside**: it opens from a USB
stick and from a machine with no internet. Also in JSON, so a CI agent can read
it without parsing HTML.

With the logo and colours you give it, failures first, one case per page when
printed, and in the header when it ran, on which machine, with which browser and
against which environment.

And the exit code, which is what an agent reads: **0** everything passed, **1**
something failed, **4** it could not run at all, **2** badly written. The four
are kept apart on purpose: whoever gets a 4 has to look at the machine, not at
the case.

### Three promises that are not negotiable

- **The browser starts with a throwaway profile**, never yours. Otherwise the
  case would inherit your open sessions from the bank, your mail and your work.
- **You can see it running.** Window visible; headless is a switch you turn on.
- **It does not stay standing.** If five minutes pass with nobody asking it for
  anything, it closes itself. A forgotten one keeps loading pages and burning
  data, and it is invisible.

> Everything else — the fifty verbs, the assertions, the evidence, the helper
> that hands you a selector when you point at the screen — is on the **Lemon
> Pie** page of this same wiki.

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

![Favourites](capturas/config-favoritos.png)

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
lemon flow run <name>     a whole workflow
lemon pie run <file>      a web test case, with its report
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

**Nothing leaves the window stuck.** A long query, a huge response or a
command that will not finish can always be cut with `Escape`.

**The log records what was asked, never what came back.** If your company turns
auditing on, what is kept is what was asked —with comments and query text
stripped— and not what it answered.
