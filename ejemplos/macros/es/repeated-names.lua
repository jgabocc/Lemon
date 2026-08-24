-- Nombres repetidos
--
-- Encuentra archivos que se llaman igual en carpetas distintas. No compara el
-- contenido: compara el nombre, que es la pregunta que uno se hace de verdad
-- cuando ya no sabe cuál de los tres «informe final.docx» es el bueno.
-- requires: read

local que = lemon.ask("¿Qué busco?", "*.docx")
if not que then return end

local vistos = {}
local repetidos = 0

for i, cosa in ipairs(lemon.search(que, { limit = 2000 })) do
    local nombre = string.lower(cosa.name)
    if vistos[nombre] then
        if vistos[nombre] == 1 then
            lemon.say(nombre)
            repetidos = repetidos + 1
        end
        vistos[nombre] = vistos[nombre] + 1
        lemon.say("   " .. cosa.path)
    else
        vistos[nombre] = 1
    end
end

lemon.message(repetidos .. " nombres repetidos")
return repetidos
