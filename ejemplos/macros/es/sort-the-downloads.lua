-- Ordenar las descargas
--
-- Reparte lo que hay en Descargas en carpetas por tipo. Es el ejemplo de
-- MACROS.md §1, y lo que hace es exactamente lo que dice.
--
-- Para cambiarla: añade extensiones a la tabla de abajo, o cambia el nombre de
-- la carpeta donde va cada cosa.
-- requires: read, move

local descargas = lemon.folder("downloads")

local donde = {
    pdf = "Documentos", doc = "Documentos", docx = "Documentos",
    jpg = "Imagenes",   png = "Imagenes",   gif = "Imagenes",
    zip = "Comprimidos", rar = "Comprimidos", ["7z"] = "Comprimidos",
}

local movidos = 0
local cosas = lemon.search("*", { folder = descargas })

for i, cosa in ipairs(cosas) do
    lemon.progress(i, #cosas, cosa.name)

    local carpeta = donde[cosa.extension]
    if carpeta and cosa.type == "file" then
        local destino = descargas .. "\\" .. carpeta
        lemon.make_folder(destino)
        lemon.move(cosa.path, destino)
        movidos = movidos + 1
    end
end

lemon.message(movidos .. " archivos ordenados")
return movidos
