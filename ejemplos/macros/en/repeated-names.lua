-- Repeated names
--
-- Finds files with the same name in different folders. It does not compare
-- contents: it compares names, which is the question you actually ask yourself
-- once you no longer know which of the three "final report.docx" is the good one.
-- requires: read

local what = lemon.ask("What shall I look for?", "*.docx")
if not what then return end

local seen = {}
local repeated = 0

for i, thing in ipairs(lemon.search(what, { limit = 2000 })) do
    local name = string.lower(thing.name)
    if seen[name] then
        if seen[name] == 1 then
            lemon.say(name)
            repeated = repeated + 1
        end
        seen[name] = seen[name] + 1
        lemon.say("   " .. thing.path)
    else
        seen[name] = 1
    end
end

lemon.message(repeated .. " repeated names")
return repeated
