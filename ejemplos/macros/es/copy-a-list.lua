-- Copiar una lista de rutas
--
-- Busca algo y deja las rutas en el portapapeles, una por línea. Es lo que hace
-- falta para pegarlas en un correo, en un script o en un ticket.
--
-- Para cambiarla: cambia lo que se busca en la primera línea.
-- requires: read, clipboard

local que = lemon.ask("¿Qué busco?", "*.pdf")
if not que then return end

local cosas = lemon.search(que, { limit = 500 })

local lineas = {}
for i, cosa in ipairs(cosas) do
    lineas[i] = cosa.path
end

lemon.copy(table.concat(lineas, "\n"))
lemon.message(#cosas .. " rutas copiadas")
return #cosas
