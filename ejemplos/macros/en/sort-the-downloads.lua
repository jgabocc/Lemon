-- Sort the downloads
--
-- Files what is in Downloads into folders by kind. It is the example from
-- MACROS.en.md §1, and it does exactly what it says.
--
-- To change it: add extensions to the table below, or change the name of the
-- folder each kind goes into.
-- requires: read, move

local downloads = lemon.folder("downloads")

local into = {
    pdf = "Documents", doc = "Documents", docx = "Documents",
    jpg = "Images",    png = "Images",    gif = "Images",
    zip = "Archives",  rar = "Archives",  ["7z"] = "Archives",
}

local moved = 0
local things = lemon.search("*", { folder = downloads })

for i, thing in ipairs(things) do
    lemon.progress(i, #things, thing.name)

    local folder = into[thing.extension]
    if folder and thing.type == "file" then
        local target = downloads .. "\\" .. folder
        lemon.make_folder(target)
        lemon.move(thing.path, target)
        moved = moved + 1
    end
end

lemon.message(moved .. " files sorted")
return moved
