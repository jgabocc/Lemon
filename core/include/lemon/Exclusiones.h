// Qué se deja fuera del índice.
//
// Lemon indexa todo tipo de archivo, incluidos los del sistema de Windows: las
// exclusiones son elección del usuario, no del programa. Hay dos formas de
// dejar algo fuera:
//
//   por ruta     D:\Proyectos\atsol\node_modules   (esa carpeta y lo que cuelga)
//   por patrón   node_modules · *.tmp              (por nombre, con comodines)
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "lemon/Entrada.h"

namespace lemon {

class Indice;

// Las reglas ya preparadas para preguntar millones de veces durante un escaneo.
class Exclusiones {
public:
    Exclusiones() = default;

    void limpiar();
    // Devuelve false si la regla está vacía o repetida.
    bool anadir(const Exclusion& regla);
    bool anadirRuta(const QString& ruta);
    bool anadirPatron(const QString& patron);
    bool quitar(const Exclusion& regla);

    QList<Exclusion> reglas() const { return m_reglas; }
    bool vacio() const { return m_rutas.isEmpty() && m_patrones.isEmpty(); }

    // ¿Queda fuera? `ruta` es la ruta completa y `nombre` el último tramo.
    bool excluye(const QString& ruta, const QString& nombre) const;

    // Guardar y recuperar del índice.
    bool cargar(const Indice& indice);
    bool guardar(Indice& indice) const;

    // Cuáles son las que trae Lemon de fábrica: ninguna. Se deja el método
    // para que quede claro que es una decisión, no un olvido.
    static Exclusiones porDefecto() { return {}; }

private:
    QList<Exclusion> m_reglas;
    // Preparadas: rutas plegadas con barra final, patrones plegados.
    QStringList m_rutas;
    QStringList m_patrones;
    void reconstruir();
};

// ¿Encaja el nombre con el patrón? `*` vale por varios caracteres y `?` por
// uno solo. La comparación no distingue mayúsculas ni acentos.
bool coincidePatron(const QString& patron, const QString& nombre);

}  // namespace lemon
