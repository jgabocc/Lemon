-- Copy a list of paths
--
-- Searches for something and leaves the paths on the clipboard, one per line.
-- It is what you need to paste them into an email, a script or a ticket.
--
-- To change it: change what is searched for on the first line.
-- requires: read, clipboard

local what = lemon.ask("What shall I look for?", "*.pdf")
if not what then return end

local things = lemon.search(what, { limit = 500 })

local lines = {}
for i, thing in ipairs(things) do
    lines[i] = thing.path
end

lemon.copy(table.concat(lines, "\n"))
lemon.message(#things .. " paths copied")
return #things
