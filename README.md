# Lemon

**A desktop search for Windows that does more than search.**

Press <kbd>Alt</kbd> + <kbd>Space</kbd> anywhere. Lemon appears at the top of the
monitor you are looking at, finds what is on your computer as you type, and gets
out of the way when you click elsewhere.

*[Léeme en español](README.es.md)*

![Searching for Firefox and starring it](wiki/capturas/buscar-y-marcar.gif)

<sub>Typing narrows the list, the details open beside the result, and the star
sticks. Recorded by the same harness that tests the window — like every image
here, so none of them can quietly go stale.</sub>

---

## What it does

1. **Finds** applications, files and folders — by name, by what is written inside
   them, and by wildcards (`*.jpg`, `toll*.sql`, `D:\assets\*.png`).
2. **Acts** on the result: open it, open it somewhere else, see its details, jump
   to its folder, delete it.
3. **Runs PowerShell** with a `>` prefix, with the output live inside Lemon.
4. **Remembers what you copy** and **cuts out a piece of the screen**.
5. **Installs tools** from a hand-written catalogue by typing `install`.
6. **Does all of the above from the command line**, with the `lemon` executable.

And on top of that: **macros** you write yourself, **saved API requests**,
**SQL queries** against your own databases, and **Lemon Pie** — web testing with
a browser that ships inside.

---

## A look at it

### A PowerShell session, without leaving the window

Type `>` and a command. Press Enter with nothing after the prefix and the session
stays open, with history and live output.

![A PowerShell session inside Lemon](wiki/capturas/sesion.png)

### Answers come back as something you can walk

A SQL query or an API response is not a wall of text: it is a tree you can fold,
walk with the arrows and copy piece by piece.

![A query result as a tree](wiki/capturas/arbol.png)

### Macros, and what each one is allowed to do

Macros are written in Lua. Every macro **declares what it may touch** — read
files, move them, the clipboard, the network, a database — and Lemon holds it to
that. The permission is written at the top of the file and shown under its name.

![The list of macros, each with its permissions](wiki/capturas/macros.png)

### API requests you keep

Method, address, params, headers, auth, cookies and body. Tokens go to the
Windows Credential Store, never to a file.

![The saved request editor](wiki/capturas/peticion.png)

---

## Lemon Pie — testing a web application, and walking away with the evidence

A test case is a file. You write it, you run it, and out comes a report you can
send.

```lua
-- requires: browser(intranet.company.com), db(sales)

case({ id = "TC-A07", title = "A duplicated toll is not processed twice" })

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

```
lemon pie run cases\toll.lua --report report.html
```

What sets it apart from the usual tools is not the browser: it is everything
around it. Preparing the data, checking against the database and producing the
evidence normally live in three different places. Here they live in the same
file, with one report — a single self-contained HTML file that opens from a USB
stick, plus JSON for whatever reads it next.

The browser ships inside the installer, so a suite runs the same on your machine
as on the CI agent. It starts with a throwaway profile, never yours. And it does
not stay standing: five minutes with nobody asking it for anything and it closes
itself.

---

## Rules that do not bend

These are the ones that explain most of the decisions in the code.

- **Nothing touches your system on its own.** Starting with Windows and the
  right-click menu entry ship **off**, and only ever write to the user's own part
  of the registry.
- **Whatever can hang goes in another process.** Reading what files say inside
  and the command session are separate programs: if one gets stuck or dies, the
  window never notices.
- **No system notifications.** Lemon speaks in the footer of its own window, and
  if it is not in front of you it says nothing.
- **No technical jargon, ever.** Not SQLite, not the NTFS change journal, not
  indexes. It says "up to date · 1,284,617 items".
- **What a password manager marks as secret never enters the clipboard history.**
  And the clipboard is never written to disk — only what you pin by hand.
- **Windows' own folder stays out of the index**, and so does Lemon's.

---

## How it works

Lemon reads each volume's master file table and then follows the NTFS change
journal, so it knows about a file the moment it moves. What it keeps lives in
SQLite under `%ProgramData%\Lemon`, and a copy in memory answers the typing: a
search over 700,000 entries takes about 20 ms, measured, and the target it is
built to is under 30 ms with a million.

That is why it asks for administrator rights: the master file table and the
change journal are not readable otherwise.

Every string exists in English and in Spanish, and the build **fails** if one of
them is missing.

---

## Building it

Windows 10 21H2 or newer. C++20 · Qt 6.6+ (Widgets) · SQLite · CMake · MSVC 2022.

```powershell
.\build.ps1 -Config Release          # just build
.\build.ps1 -Config Release -Msi     # build and produce the installer
```

The installer carries the browser Lemon Pie uses. Fetch it once before building
a package:

```powershell
powershell -File third_party\chromium\traer.ps1
```

Other switches worth knowing: `-Test` runs the suite, `-Wiki` regenerates the
help that ships inside the product, `-Capturas` retakes the screenshots it uses,
and `-Iconos` redraws the Windows icon from the same SVG the searcher draws.

---

## Licence

MIT. See [LICENSE](LICENSE).
