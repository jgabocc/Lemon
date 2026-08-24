-- Star what I am working on
--
-- Stars whatever you tell it, to keep it at hand while the work lasts. It is
-- unstarred later from the Favourites tab like anything else.
--
-- It is the shortest example on purpose: it shows that a macro does not have to
-- be a program.
-- requires: read, favorites

local which = lemon.pick_file()
if not which then return end   -- the dialog was closed

lemon.add_favorite(which)
lemon.message("Starred")
return which
