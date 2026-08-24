-- The biggest files
--
-- Tells you the twenty biggest files in a folder. It answers "why did my disk
-- fill up?" without installing anything.
--
-- It touches not one file: it only looks. That is why it asks for read alone.
-- requires: read

local folder = lemon.ask("Which folder shall I look in?", lemon.folder("downloads"))
if not folder then return end   -- the question was closed: nothing happens

local things = lemon.search("*", { folder = folder, limit = 5000 })

table.sort(things, function(a, b) return a.size > b.size end)

local howMany = math.min(20, #things)
for i = 1, howMany do
    local mb = math.floor(things[i].size / 1048576)
    lemon.say(string.format("%6d MB  %s", mb, things[i].name))
end

lemon.message("The " .. howMany .. " biggest, above")
return howMany
