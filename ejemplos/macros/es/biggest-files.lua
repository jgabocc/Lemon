-- Los archivos más grandes
--
-- Dice cuáles son los veinte archivos más grandes de una carpeta. Sirve para
-- responder «¿por qué se me llenó el disco?» sin instalar nada.
--
-- No toca ni un archivo: solo mira. Por eso pide únicamente permiso de leer.
-- requires: read

local carpeta = lemon.ask("¿En qué carpeta miro?", lemon.folder("downloads"))
if not carpeta then return end   -- se cerró la pregunta: no se hace nada

local cosas = lemon.search("*", { folder = carpeta, limit = 5000 })

table.sort(cosas, function(a, b) return a.size > b.size end)

local cuantos = math.min(20, #cosas)
for i = 1, cuantos do
    local mb = math.floor(cosas[i].size / 1048576)
    lemon.say(string.format("%6d MB  %s", mb, cosas[i].name))
end

lemon.message("Los " .. cuantos .. " más grandes, arriba")
return cuantos
