# Checks that have to be done with administrator rights

Lemon always installs elevated, and there are parts that only work that way:
reading a volume's master file table, following the change journal, touching the
Explorer context menu and writing to `%ProgramData%`.

This document collects what **could not** be checked in the development session,
which ran unelevated, and the exact steps to check it in an administrator
console.

The rest of the project —schema, paths, wildcards, ranking, exclusions, sizes,
progress parsing, settings— is tested with doubles and runs without rights:
`./run-tests.sh Release` runs them all.

---

## What the test tool does **not** cover

`lemon test` drives the real window —ten cases, one per mode— but it injects the
events into the widgets: it tests Lemon's logic, **not** that Windows delivers
the click where you think. This is what stays outside and is still checked by
hand, below:

| | why it cannot be automated | where |
|---|---|---|
| The opening animation and how smooth it is | You measure it by looking, not by counting | §6 |
| The global shortcut | Windows handles it before anyone else; there is no widget to inject into | §6 |
| Density per monitor | It needs more than one real monitor, at different scales | §6 |
| The Explorer right-click menu | It lives in the registry and Explorer draws it | §3 |
| The installer | It installs, and a test installs nothing on the machine of whoever runs it | §5 |
| Scanning a whole disk | It reads the master file table: it asks for administrator and takes seconds | §1 |

Its being written down here is the point: with ten green cases it is easy to
assume something is covered when it is not.

---

## Getting ready

Open **PowerShell as administrator** and go to the root of the repository:

```powershell
cd D:\Lemon
.\build.ps1 -Config Release
```

---

## 1. Disk scan (phases 3 and 4) — **checked**

> Checked on 18/08/2026 on this machine, with an elevated console:
> C: 415 480 items in 5.8 s and D: 375 987 in 4.8 s; 791 467 in total,
> 234 MB of index (296 MB per million) and searches from 6.4 to 19.8 ms.
> The steps stay here so it can be repeated on another machine.

The tests carry the phase's acceptance criteria already written. Unelevated they
skip and say so; elevated they really run.

```powershell
$env:Path = "C:\Qt\6.8.3\msvc2022_64\bin;$env:Path"
$env:QT_PLUGIN_PATH = "C:\Qt\6.8.3\msvc2022_64\plugins"
.\build\Release\bin\lemon-tests.exe
Get-Content .\build\Release\bin\pruebas.txt
```

What has to come out:

- `PruebaIndiceGrande::escanearElDiscoDeVerdad` as **PASS**, not `SKIP`.
- On that test's `QINFO` line: under **60 000 ms** for the whole volume and
  under **350 MB per million** items.

**Contrast with Explorer.** The number of items the test reports has to look
like the one Explorer gives. To compare:

```powershell
# What Windows counts in C:\ (takes several minutes)
(Get-ChildItem C:\ -Recurse -Force -ErrorAction SilentlyContinue |
  Measure-Object).Count
```

They will not match exactly, and that is normal: the master file table includes
NTFS's internal files (`$MFT`, `$LogFile`, `$Extend\…`) that Explorer does not
show, and in turn `Get-ChildItem` misses what it cannot open. A difference under
2 % is what to expect. If Lemon counts *many fewer*, something is being orphaned
while the paths are built.

**Eyeballing the tree.** With the index freshly built:

```powershell
# that the paths are built right and no intermediate folder is missing
# (uses the CLI from phase 10)
lemon search "kernel32.dll" --json
lemon index status
```

The path has to come out whole (`C:\Windows\System32\kernel32.dll`), not
truncated and not with the drive letter repeated.

---

## 2. Live changes (phase 7) — **checked**

> Checked on 18/08/2026 with an elevated console: a new file shows up in the
> index in 99 ms and disappears on deletion in 103 ms; renaming a folder with
> 10 000 files costs 5 ms.

The test `PruebaVigilante::enElDiscoDeVerdadApareceEnSeguida` does it on its own:
it creates a file, waits for the journal to report it and checks that it reached
the index in under a second. Without rights it skips and says so.

To see it by hand, with Lemon running:

```powershell
# Create a file in any indexed folder
Set-Content D:\whatever\just-created.txt 'hello'
# Open Lemon with Alt+Space and type "just-created": it has to be there already,
# and in the top right you read "noticing changes…" for an instant.
```

If a volume has no change journal, Lemon says so on start-up and that disk gets
no notifications until "Check the index" is used. To find out which ones have
one:

```powershell
fsutil usn queryjournal C:
fsutil usn queryjournal D:
```

Lemon **does not** create it when it is missing: that would change the settings
of the disk.

---

## 3. Windows integration (phase 8) — **checked**

> Checked on 19/08/2026: the settings screen opens over the panel, the three
> figures for what is indexed came out as 529 884 files, 96 525 folders and
> 246.3 MB, and among the chips `C:\WINDOWS` appeared struck through.

Lemon writes **only** to the user's registry (`HKEY_CURRENT_USER`) and **only**
when asked from the settings. It never touches the machine's part and never
changes file associations. To check it at a glance:

```powershell
# Start with Windows. Empty = off.
reg query "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v Lemon

# The right-click menu entry.
reg query "HKCU\Software\Classes\Directory\Background\shell\Lemon.NuevaCarpeta" /s

# And that nothing is written in the machine's part: both have to fail.
reg query "HKLM\Software\Classes\Directory\Background\shell\Lemon.NuevaCarpeta"
reg query "HKLM\Software\Microsoft\Windows\CurrentVersion\Run" /v Lemon
```

By hand, with Lemon open:

1. Press the gear on the search bar. The settings come in from the right.
2. Turn on **"Add «New folder with Lemon» to the right-click menu"**. Without
   restarting anything, right-click on the background of any folder: the entry
   is already there. Press it and a new folder appears, selected so you can name
   it.
3. Turn it off and check that it disappears from the menu.
4. Change the **theme** and the **monitor**, close Lemon completely and open it
   again: both are respected.
5. In **Favourites**, drag a row with the order set to "Manual" and check that it
   stays where you left it when you come back. With "Most used" or "Alphabetical"
   the handle is not shown, because there the criterion governs.

The `PruebaConfiguracion` tests do this on their own against the real registry,
and leave every key as it was when they finish.

---

## 4. The command session (phase 9) — **checked**

> Checked on 19/08/2026: a 60 MB download served from the machine itself, in
> 11.7 s, drew 12 bars and not one line of console text.

With Lemon open, type `>` and a command —`PWSLL:` still works. The bar turns
blue and the magnifier makes room for a `❯`: that means what you type no longer
searches, it runs. Before you press anything you see the command numbered and
coloured.

To check that the session **remembers**, which is what makes it a session:

```
> $x = 5
$x + 37          → 42
```

And that the bars work, without going out to the internet:

```powershell
# In a separate console, serve a file slowly
$l = [System.Net.HttpListener]::new()
$l.Prefixes.Add('http://127.0.0.1:8759/')
$l.Start(); $c = $l.GetContext()
$c.Response.ContentLength64 = 60MB
$t = New-Object byte[] 65536; $n = 0
while ($n -lt 960) { $c.Response.OutputStream.Write($t, 0, $t.Length); $n++
  if ($n % 8 -eq 0) { Start-Sleep -Milliseconds 90 } }
$c.Response.OutputStream.Close(); $l.Stop()
```

And in Lemon:

```
> Invoke-WebRequest http://127.0.0.1:8759/ -OutFile $env:TEMP\test.bin
```

A bar has to be seen moving, with the megabytes and the percentage, without a
single line of console text. `Esc` cuts it; `Esc` again closes the session and
leaves the search box; `Esc` a third time closes Lemon.

The `PruebaPuente` tests bring up the real bridge and check all of this on their
own; `PruebaProgreso` covers text progress from `curl`, `git`, `winget`, `pip`,
`npm` and `robocopy`.

---

## 5. Installation (phase 10) — **checked**

The package is assembled from whatever has been built, and it needs the bridge
published:

```powershell
.\build.ps1 -Config Release
.\build.ps1 -Config Release -Msi
# -> installer\Lemon-<version>.msi
```

Installing and uninstalling **ask for administrator**: the installation is for
the whole machine. With `/qn` it has to be launched already elevated, or you get
error 1925.

```powershell
# Install, with a log in case something fails.
Start-Process msiexec -Verb RunAs -Wait -ArgumentList `
  '/i "D:\Lemon\installer\Lemon-0.1.0.msi" /qn /l*v "C:\Temp\lemon.log"'

# 1. The programs where they belong, and without the tests inside.
Test-Path "$env:ProgramFiles\Lemon\lemon.exe"                       # True
Test-Path "$env:ProgramFiles\Lemon\cli\lemon.exe"                   # True
Test-Path "$env:ProgramFiles\Lemon\psbridge\lemon-psbridge.exe"     # True
Test-Path "$env:ProgramFiles\Lemon\lemon-tests.exe"                 # False

# 2. On the machine's PATH, pointing at the command-line folder.
[Environment]::GetEnvironmentVariable('PATH','Machine') -split ';' |
  Where-Object { $_ -match 'Lemon' }                # ...\Lemon\cli\

# 3. Automatic start is NOT set by the installer: this has to come out empty.
#    A `Run` entry does not launch a program that asks for elevation, so Lemon
#    sets itself a scheduled task when you turn it on in its settings. If
#    something comes out here, somebody put it there by hand.
(Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Run' -Name Lemon -EA SilentlyContinue).Lemon
```

> **Checked on 22/08/2026** on this machine: the four programs where they
> belong, `lemon-tests.exe` and `lemon-wiki.exe` out, `C:\Program
> Files\Lemon\cli\` on the machine's PATH, an entry in the start menu, and
> automatic start empty, which is correct. Installing took **7 s**.
>
> And one thing **not** to do: launch `lemon.exe` with no flags with the index
> due for a check. It hangs and Windows kills it (§7 of `ESTADO.en.md`). The
> start-menu entry launches it the right way.

**The check the specification asks for.** In a **new** console, so that it has
the new PATH:

```powershell
lemon search "*.pdf" --json --limit 3
```

It has to answer JSON. The first time takes about five seconds because it starts
Lemon; after that, tens of milliseconds.

```powershell
lemon doctor    # the eight checks green
```

**Updating without losing anything.** It installs on top and you compare before
and after:

```powershell
(Get-Item "$env:ProgramData\Lemon\index.db").Length
# ...install again...
(Get-Item "$env:ProgramData\Lemon\index.db").Length   # the same number
```

**Uninstalling without a trace.** By the product code, not by the file: every
build of the MSI generates a different code and `/x <file>` would give 1605.

```powershell
$c = Get-ChildItem 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall' |
     ForEach-Object { Get-ItemProperty $_.PSPath } |
     Where-Object { $_.DisplayName -eq 'Lemon' }
Start-Process msiexec -Verb RunAs -Wait -ArgumentList "/x $($c.PSChildName) /qn"

# And that nothing is left:
Test-Path "$env:ProgramFiles\Lemon"                                      # False
Test-Path "$env:ProgramData\Lemon"                                       # False
[Environment]::GetEnvironmentVariable('PATH','Machine') -match 'Lemon'   # False
Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Run' -Name Lemon -EA SilentlyContinue
```

> **Careful.** Uninstalling deletes `%ProgramData%\Lemon` **whole**: the index,
> the settings, **the favourites and the aliases**. If you are going to try this
> on a machine where you really use Lemon, copy `index.db` somewhere else first.

**The welcome.** It only comes up with a freshly built index. To see it again:

```powershell
lemon quit
Remove-Item "$env:ProgramData\Lemon\index.db*" -Force
# and open Lemon again
```

It is not seen if there is an exclusive full-screen game in front: that goes on
top of everything, including windows that ask to be always in front.

**Known fault:** the "Open Lemon now" checkbox at the end does nothing. You have
to open it by hand the first time.

---

## 6. What you can only see by looking

These three cannot be checked by `lemon test`, and not for want of trying: the
shortcut is handled by Windows before there is a widget to inject anything into,
and the other two are by eye. They do not need administrator rights; they need a
while and, for the third, two monitors.

**The opening animation.** With Lemon closed, press the shortcut. The window has
to come in all at once, with no jumps and no blank frame, and the cursor has to
be in the bar already: you type without touching anything else. Repeat it ten
times in a row, and another ten with the machine loaded (a build in the
background will do). If it ever flickers or arrives late, note down how many out
of the twenty.

**The global shortcut.**

1. From Explorer, from a full-screen browser and from another application with
   the focus: the shortcut opens Lemon in all three.
2. With Lemon in front, the same shortcut closes it and **the focus goes back to
   where it was**, not to the desktop.
3. With an exclusive full-screen game in front it does not come up, and that is
   what is expected: nothing comes up there.
4. Change it in the settings, check that the new one works and the old one does
   not. Give it one another program already uses: Lemon has to say in its footer
   that it could not take it, and keep the one it had.

**The permission screen.** It is a modal dialog, so `lemon test` cannot touch
it: the cases say in advance what to answer. What it looks like has to be looked
at.

1. `lemon macro run --source "-- requires: read, move\nreturn 1"`.
   The screen comes up with **"See what is on your machine"** and **"Move and
   copy files"**, in plain language and with no permission names.
2. **The default button is "No, thanks"**: pressing Enter without looking grants
   nothing. Same as phase 6's permanent deletion.
3. With `-- requires: run`: the warning icon comes up and the line saying that
   permission lets it do anything on the machine.
4. Grant, and launch the same macro again: **it does not ask again**. Change one
   of its permissions and launch it: **it asks again**.

**A macro that asks, with the window in front.** `lemon.ask` opens a modal
dialog, and a modal dialog stops the event loop: `lemon test` would sit waiting
for a click nobody is going to give. With the window **closed** it is automated
—it returns `nil` at once—; with the window in front you have to look at it.

1. With Lemon open: `lemon macro run --source "return lemon.ask('Carry on?', {'yes','no'})"`.
   The dialog comes up with the two options. Pick one: the macro returns it.
2. Repeat and **close the dialog without picking**. The macro returns `nil` and
   does not hang.
3. The same with `lemon.pick_file()`.
4. And with the window hidden —`lemon hide` first—: no dialog comes up, the macro
   carries on and returns `nil`. **The window does not open by itself**, which is
   rule 4.

**Density per monitor.** With two monitors at different scales —100 % and 150 %,
for example—:

1. Open Lemon on one and on the other. On both, the text reads and the icons are
   not blurry.
2. Drag the window from one to the other with Lemon open: it readjusts itself.
3. Change the scale in Windows with Lemon open and open it again.

---

## If something fails

- **`escanearElDiscoDeVerdad` still comes out `SKIP` while elevated.** The
  console is not really elevated. Check it with:
  ```powershell
  ([Security.Principal.WindowsPrincipal] `
    [Security.Principal.WindowsIdentity]::GetCurrent()
  ).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
  ```
- **It counts far fewer than expected.** Almost always it is the root folder's
  reference number: in NTFS a reference carries a sequence number in the high
  bits, so the root is not plain 5. Lemon works it out with
  `GetFileInformationByHandle` on `C:\`
  (`core/src/plataforma/VolumenesWin.cpp`, `referenciaDeLaRaiz`).
- **It takes more than 60 s.** Look at which phase the time goes into with the
  progress signal: if it is `LeyendoDisco`, the disk is not fast; if it is
  `Guardando`, check that the transaction is still a single one.
