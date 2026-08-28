# Lemon Pie

Automate journeys through a web application — tests or chores — and produce the
evidence of what happened.

> **This is not on the internet.** This page is generated on your machine, from
> the version you have installed. The browser comes inside too: Lemon downloads
> nothing.

---

## What it is, and what it is not

A test case is a file. You write it, you run it, and out comes a report you can
send.

**It is not another Playwright.** Playwright, Selenium and Cypress are free, they
have spent ten years solving the awkward cases, and there are people who already
know them. What is missing in that world is not the browser: it is **everything
around it**. Preparing the data, verifying against the database, and producing
the evidence — today every team writes that by hand and throws it away on the
next project.

Lemon Pie gives you all four in the same file, with one report:

    prepare data (db) → walk the web → verify (db, api) → evidence

---

## A whole case

```lua
-- requires: browser(intranet.company.com), db(sales)

case({
  id     = "TC-A07",
  title  = "A duplicated toll is not processed twice",
  module = "Tolls",
  ticket = "US759581",
})

selectors({
  user   = "@user",
  pass   = "@password",
  signin = "text:Sign in",
})

step("Sign in", function()
  expected("The panel opens")
  web.go("https://intranet.company.com/signin")
  web.type("$user", "qa_automation")
  web.type("$pass", cred("intranet"))
  web.click("$signin")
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

---

## How you run it

```
lemon pie run <file>
```

| option | what it does |
|---|---|
| `--report <file>` | where to leave the report. `.html` or `.json` |
| `--project <name>` | the name shown in the header |
| `--env <name>` | which environment it ran against |
| `--headless` | no window, for a continuous integration agent |
| `--json` | the answer in JSON, so a program can read it |

**The exit code is half the value**, because it is the only thing a CI agent
reads:

| | what it means |
|---|---|
| **0** | every case passed |
| **1** | it ran, and some case failed |
| **4** | it could not run at all |
| **2** | badly written |

The four are kept apart on purpose. A case that fails and a machine that could
not run it are different things: whoever gets a 4 has to go and look at the
machine, not at the case.

**Nothing fires on its own.** Lemon is not a cron: the scheduler is your
company's task scheduler or your CI agent, which is what they are for. Lemon
obeys.

---

## The permission

A browser driven by a macro **has hands**: it can reach any domain and upload
anything. So the permission is asked for separately, with its list of sites, and
**without a list it goes nowhere**:

```lua
-- requires: browser(intranet.company.com, api.company.com)
```

And the list is not enforced by trusting what you wrote: **requests are
intercepted**. If the permission names three sites, the browser does not reach a
fourth — not by navigating and not by loading an image.

Three more things that are not negotiable:

- **A clean profile, always.** The browser starts with its own throwaway profile.
  Never yours: otherwise the case would inherit your open sessions from the bank,
  your mail and your work.
- **You can see it running.** Window visible by default. Headless is a switch you
  turn on.
- **It does not stay standing.** If five minutes pass with nobody asking it for
  anything, it closes itself. A forgotten browser keeps loading pages and burning
  data, and it is invisible.

---

## Selectors

You do not have to declare which dialect you are using: it is detected by shape.

| you write | it is read as |
|---|---|
| `//div[@id='total']` | XPath |
| `#user` | an id |
| `.active-row` | a class |
| `[data-role='admin']` | an attribute |
| `@save` | the test attribute: `data-testid="save"` |
| `input[name=password]` | CSS |

And when detection gets it wrong, you say so: `xpath:`, `css:`, `id:`, `name:`,
`text:`, `text*:`, `attr:`, `testid:`, `label:`.

**`@` is the one to push for.** It is the only one that does not break when
somebody changes the layout, which is why it gets the shortest syntax. The
attribute name is configured per suite — some teams use `data-test`, `data-qa` or
`data-cy`:

```lua
selectors({ attribute = "data-qa" })
```

`text:` searches by visible text, which is how a case is written — "click Save".
`label:` finds the field by the label that names it, which is what the user sees;
it also pushes towards accessible forms, so it wins twice.

### Chaining and narrowing

```lua
web.click("#table >> .row:nth-child(3) >> @delete")
web.click("@save", { nth = 2 })
web.text(".total", { within = "#right-panel" })
```

`>>` narrows inside the previous one and works **mixing dialects**: an XPath to
reach the row and an `@` for the button inside it.

### Named

```lua
selectors({
  login_user  = "@user",
  tolls_table = "//table[@id='tolls']",
})

web.type("$login_user", "qa_automation")
```

Changing one identifier in the application is fixed **in one place, not in forty
cases**. That is the difference between a suite that survives two years and one
that gets abandoned in the third sprint.

### And what never passes silently

- A selector that **finds nothing** fails the step, saying what was searched for
  and **how it was read**.
- If it finds **several** where the verb expected one, it fails too, saying how
  many. Acting on the first one silently is the failure that turns up six months
  later, when somebody adds a row.
- If you really do want the second one, you say so with `nth`.

---

## The step

The unit. The file **is** the case, so `step` is written on its own:

```lua
step("Insert the transaction", function()
  expected("It ends up in pending state")
  ...
end)
```

**No numbers.** The order comes from the file; if the report says "Step 3", the
report puts it there. Renumbering by hand when you insert a step in the middle is
busywork.

And because the step wraps a function, three things come for free: the timing of
each one, the screenshot at the right moment, and that **a step that fails does
not bring down the rest**.

### If it fails, does it carry on or stop?

**Stopping is the default.** A sign-in that fails makes the next eight
meaningless.

```lua
step.soft("Check the total", function() ... end)
```

`step.soft` carries on. But a soft step that fails **still marks the case as
failed**: soft is about carrying on, not about forgiving.

And the steps that no longer run **show up in the report** as not run. A report
with seven steps where the case had ten lies by omission.

### Expected and actual

`expected` is declared **before acting**. That is not style: if the expected
result is written after seeing the actual one, it stops being a test and becomes
a record of what happened. A step that acts before declaring it leaves a warning.

`actual` can come from three places, in this order:

1. **Explicit**: `actual("State: P")`. Always wins.
2. **From the assertion**: if you did not declare one, the first assertion leaves
   what it found — "Expected P, got X" without writing anything.
3. **Nothing**: a step with no assertion and no `actual` is a setup step. The
   report marks it as such, **not as passed**. It does not invent an actual.

---

## The assertions

| | what it checks |
|---|---|
| `assert_equal(expected, actual)` | that two things are equal |
| `assert_true(condition, what)` | that something holds |
| `assert_contains(text, part)` | that a text contains another |
| `assert_match(text, pattern)` | that it matches an expression |
| `assert_rows(rows, howMany)` | how many rows came back |
| `assert_visible(selector)` | that an element is visible |
| `assert_options(selector, list)` | which options a dropdown has |
| `assert_selected(selector, list)` | what is selected |

Each one, on failure, leaves **what was expected and what was there** in the
report. One that only said "failed" would make you reproduce it by hand, and that
is half the job.

---

## The verbs

**Every acting verb waits implicitly** for the element to exist, be visible and
be usable, and scrolls it into view. You do not have to write `wait` and
`scroll_to` before every click.

### Navigating and waiting

`web.go` · `web.back` · `web.forward` · `web.reload` · `web.url` · `web.title`

`web.wait` · `web.wait_gone` · `web.wait_url` · `web.wait_idle`

**`wait` waits for a condition, it never sleeps.** A suite with fixed waits fails
on somebody else's machine. `wait_idle` waits for the page to load **and** for no
request to be in flight, which is what you need in a single-page application
where a selector's `wait` arrives before the data does.

### Acting

`web.click` · `web.double_click` · `web.right_click` · `web.hover` ·
`web.type` · `web.clear` · `web.key` · `web.check`

Clicks go through a real mouse and typing goes key by key — which is what half
the forms you will test actually need.

`web.key` sends Enter, Tab, Escape, the arrows. Without it you cannot test a form
that submits on Enter.

### Dropdowns

`web.select` (by value) · `web.select_text` (by what the user sees) ·
`web.select_index` (by position) · `web.select_many` · `web.deselect` ·
`web.options` · `web.selected`

The three ways of choosing are not interchangeable: by value is the stable one
but it is usually an identifier nobody writes in a test case; by text is what the
case says — "choose Venezuela"; by position, only for what is genuinely
positional.

**Choosing an option that does not exist fails saying which ones were there.**
That is the commonest failure of an ageing suite — an option the business retired
— and the message solves it without opening the browser.

**Dropdowns that are not a `<select>`** — the ones drawn with a `div` and a list,
which today is most of them — are not handled by these verbs. There you use
`click` to open and `click` to choose, the way a person would. Lemon does not
guess: it tells you.

### Reading

`web.text` · `web.value` · `web.attr` · `web.count` · `web.exists` ·
`web.visible` · `web.all_text` · `web.eval`

`all_text` returns the text of every match — which is what you need to verify a
table without writing a loop over indices.

`eval` is the emergency exit: it reaches what the other verbs do not cover, and
**what it does goes in the report**, so it is visible that something was done
outside the vocabulary.

### State, frames and captures

`web.cookie_set` · `web.cookie_get` · `web.cookie_clear` · `web.storage_set` ·
`web.storage_get` · `web.storage_clear` · `web.header` · `web.viewport`

`web.frame` · `web.frame_main` · `web.dialog`

`web.shot` · `web.shot_full` · `web.shot_element` · `web.pdf`

Injecting a session cookie is what lets you **skip the sign-in in the other
twenty cases**. Without it every case pays three authentication steps and the
suite takes three times as long.

`web.dialog` decides in advance what happens with an `alert` or a `confirm`.
Lemon always answers a dialog — an unanswered one leaves the browser stuck — and
this changes the answer, not whether there is one.

`shot_full` captures the whole page, not just what is on screen. For evidence of
a long table that is the difference between useful and useless.

---

## The evidence

This is what no browser tool gives you, and it is half the value.

```lua
evidence.note("This environment does not allow restarting the service")
evidence.table(rows, "Tolls found")
evidence.json(response, "Service response")
evidence.shot("Confirmation screen")
evidence.query("sales", "SELECT * FROM tolls WHERE id = ?", { id })
```

`evidence.query` **runs it and attaches both things**: the query as it was sent,
with its parameters already substituted, and the result as a table. And it
returns the rows, so it works for verifying too:

```lua
local rows = evidence.query("sales", "SELECT state FROM tolls WHERE id = ?", { id })
assert_equal("P", rows[1].state)
```

That line does three things at once — query, evidence and verification — and it
is the example that explains the product best.

Evidence goes **in the order it was produced**, not grouped by type: a query
before the action and another after it tell a story that, split apart, tells
nothing.

### Two things that are not negotiable

- **Credentials are never attached.** Not in the query, not in the result, not in
  a header. It does not rely on you remembering: it is masked before saving.
- **There is a row cap.** Evidence with forty thousand rows is evidence nobody
  opens. It is cut, and **it says how many were left out** — staying quiet would
  be showing twenty out of forty thousand as if they were all of them.

---

## The report

What gets shown to the client.

- **Self-contained HTML.** No stylesheet, no font, no image by URL: everything
  inside. It opens from a USB stick and from a machine with no internet.
- **JSON**, so a CI agent or a test management system can consume it without
  parsing HTML.
- **Failures first.** Nobody opens this to read what went well.
- Cases folded by default, and **one case per page when printed**, so you can
  send just one.
- **The client's logo and colours**, which you supply. It is what makes a report
  something you sign with pride instead of reformatting by hand.

And in the header, without asking: when it ran, on which machine, which user,
which browser and version, which environment, and how long it took. That is what
turns a report into something you can defend in a review.

---

## The selector helper

For people who do not write Lua:

```
lemon-web --ayudante https://intranet.company.com --sitios intranet.company.com
```

You point at an element in the browser and its selector comes out, with **why
that one**. It prefers the one that does not break: first the test attribute,
then an id a person put there, then the field's label, then the text if it is
unique.

And if there is nothing stable, **it proposes nothing**. That is an answer:
handing you `//div[3]/button[2]` would be handing you exactly the brittle
selector this exists to avoid, and you would not know you were given the bad one.
What it tells you instead is what actually needs doing: put a test attribute on
that element, which is cheaper than maintaining an XPath.

---

## What it does not do

- **It does not fire on its own.** Ever. That is what your company's scheduler is
  for.
- **It does not parallelise.** One case at a time.
- **It does not record journeys.** Recording produces brittle selectors — the
  seventh `div` of the third table — and people keep them as they are, so the
  suite breaks on the first layout change. That is what the helper is for.
- **There is no Firefox and no Safari.**
- **It does not guess with fake dropdowns.** It fails clearly and sends you to
  `click`.
- **It does not replace Jira or TestRail.** It produces the evidence you attach
  there.
- **It does not measure web performance.** That is another tool and another
  product.
