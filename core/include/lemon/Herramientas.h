// El catálogo de herramientas que Lemon sabe instalar.
//
// Está escrito aquí a mano, y a propósito. El instalador de Windows no sabe
// contestar en un formato que se pueda leer de fiar: devuelve una tabla
// alineada con espacios, con las cabeceras traducidas al idioma del equipo y
// los nombres recortados con puntos suspensivos. Parsear eso es frágil.
//
// Sabiendo de antemano cómo se llama cada cosa, ese problema desaparece: no
// hay nada que leer, solo una lista que Lemon ya trae. Más adelante puede
// venir de una dirección en la web; la forma de esta lista no cambiaría.
//
// Cada identificador de aquí está comprobado contra el catálogo de verdad.
// ── EN ─────────────────────────────────────────────────────────────────────
// The catalogue of tools Lemon knows how to install.
//
// It is written here by hand, and on purpose. The Windows installer cannot answer
// in a format you can read reliably: it returns a table aligned with spaces, with
// the headings translated into the machine's language and the names cut off with
// ellipses. Parsing that is fragile.
//
// Knowing in advance what each thing is called makes the problem disappear: there
// is nothing to read, just a list Lemon already carries. Later it may come from a
// web address; the shape of this list would not change.
//
// Every identifier here is checked against the real catalogue.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace lemon {

struct Herramienta {
    QString id;      // como la conoce el instalador de Windows
    QString nombre;  // como se lee
    QString que;     // una línea, sin jerga
    QString grupo;
};

// Todas, en el orden en que se enseñan.
const QList<Herramienta>& herramientas();

// Las que casan con lo escrito. Sin texto, todas.
QList<Herramienta> buscarHerramientas(const QString& texto, int limite = 0);

// Las palabras que abren el modo de instalar. La primera es la canónica.
QStringList palabrasDeInstalar();

// ¿Lo que se ha escrito pide instalar algo? Deja en `restoFuera` lo que va
// detrás de la palabra. Vale cualquiera de las de arriba.
bool pideInstalar(const QString& texto, QString* restoFuera = nullptr);

}  // namespace lemon
