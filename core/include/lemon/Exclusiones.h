// Qué se deja fuera del índice.
//
// Lemon indexa todo tipo de archivo, incluidos los del sistema de Windows: las
// exclusiones son elección del usuario, no del programa. Hay dos formas de
// dejar algo fuera:
//
//   por ruta     D:\Proyectos\atsol\node_modules   (esa carpeta y lo que cuelga)
//   por patrón   node_modules · *.tmp              (por nombre, con comodines)
// ── EN ─────────────────────────────────────────────────────────────────────
// What is kept out of the index.
//
// Lemon indexes every kind of file, Windows system files included: exclusions are
// the user's choice, not the program's. There are two ways to leave something out:
//
//   by path      D:\Projects\atsol\node_modules   (that folder and all under it)
//   by pattern   node_modules · *.tmp                (by name, with wildcards)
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

    // Las que Lemon trae de fábrica.
    //
    // La especificación decía que no hubiera ninguna, que todo se indexara y
    // que excluir fuera cosa del usuario. Se cambió por indicación expresa: la
    // carpeta de Windows queda fuera desde el principio. Ahí dentro no hay
    // nada que el usuario busque —son archivos del sistema, y muchos de ellos
    // enlaces duros a copias del almacén de componentes— y dejarlos fuera
    // quita cientos de miles de resultados que solo estorban.
    //
    // Sigue siendo una regla como cualquier otra: se puede quitar.
    static Exclusiones porDefecto();

    // Dónde está instalado Windows, preguntándoselo al sistema en vez de dar
    // por hecho que es C:\Windows.
    static QString carpetaDeWindows();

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
