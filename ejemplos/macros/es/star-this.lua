-- Marcar lo que estoy usando
--
-- Marca con la estrella lo que le digas, para tenerlo a mano mientras dure el
-- trabajo. Después se quita desde la pestaña Favoritos como cualquier otro.
--
-- Es el ejemplo más corto a propósito: enseña que una macro no tiene por qué
-- ser un programa.
-- requires: read, favorites

local cual = lemon.pick_file()
if not cual then return end   -- se cerró el diálogo

lemon.add_favorite(cual)
lemon.message("Marcado")
return cual
