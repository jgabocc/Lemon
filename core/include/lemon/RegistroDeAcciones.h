// Qué hizo Lemon, apuntado para que una empresa pueda responder por ello.
//
// Un archivo por día, una línea de JSON por acción. Lo que se apunta:
//
//   - qué comando se ejecutó,
//   - qué se borró o se mandó a la papelera,
//   - con qué destino se abrió algo,
//   - qué macro corrió.
//
// **Y nada del contenido.** Ni lo que decía el archivo, ni lo que se copió. Esa
// línea no se cruza: un registro con contenido es un almacén de lo que la gente
// tuvo delante, guardado en cada máquina, y eso hace más daño del que evita.
// Las reglas 6 y 7 no se tocan.
//
// Apagado de fábrica. Un equipo de una persona no tiene a quién responder.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// What Lemon did, recorded so a company can answer for it.
//
// One file per day, one JSON line per action: which command ran, what was
// deleted or sent to the recycle bin, which application something was opened
// with, which macro ran.
//
// **And nothing of the content.** Not what the file said, not what was copied.
// That line is not crossed: a log with content is a store of what people had in
// front of them, kept on every machine, and it does more harm than it prevents.
//
// Off by default. A one-person machine has nobody to answer to.
#pragma once

#include <QDate>
#include <QString>

namespace lemon {

class RegistroDeAcciones {
public:
    // Qué clase de cosa se apunta. El nombre sale tal cual en el archivo y es
    // contrato: quien lea el registro con otra herramienta cuenta con él.
    enum class Que {
        Comando,       // se ejecutó un comando
        ALaPapelera,   // se mandó algo a la papelera
        Borrado,       // se borró de verdad
        Movido,        // se movió o se copió
        Abierto,       // se abrió con algo
        Macro,         // corrió una macro
    };

    // Dónde vive. Junto al índice, en la carpeta de datos.
    static QString carpeta();

    void establecerEncendido(bool si) { m_encendido = si; }
    bool encendido() const { return m_encendido; }

    // Cuántos días se guardan. **Con tope**: un registro que crece sin límite
    // acaba siendo el problema en vez de la respuesta.
    void establecerCuantosDias(int dias);
    int cuantosDias() const { return m_dias; }

    // Apunta una acción. `que` es de qué va, `sobre` es sobre qué —una ruta, el
    // texto de un comando, el nombre de una macro— y `detalle` lo que haga
    // falta. **Nada de esto puede ser el contenido de nada.**
    bool apuntar(Que que, const QString& sobre, const QString& detalle = QString());

    // Tira lo que ya pasó del tope. Se llama al arrancar y al cambiar el tope.
    int limpiarLoViejo();

    // Los archivos que hay, del más nuevo al más viejo.
    QStringList archivos() const;

    static QString comoSeLlama(Que que);

    // **El registro del proceso.**
    //
    // Uno solo y global a propósito: lo que hay que apuntar pasa en sitios muy
    // repartidos —la ventana, la consola, una macro— y pasárselo a todos por
    // parámetro garantiza que alguien se lo deje. Que esté aquí es lo que
    // permite apuntar **dentro de `Acciones`**, que es por donde pasa todo lo
    // que borra, mueve y abre: una puerta nueva queda apuntada sola.
    static RegistroDeAcciones& elDelProceso();

    // Tope de tamaño por archivo. Al pasarlo se sigue en otro del mismo día
    // —`2026-08-24.2.jsonl`—, no se pisa lo de antes ni se para de apuntar:
    // dejar de apuntar en silencio es lo peor que puede hacer un registro.
    void establecerTopeMB(int mb) { m_topeMB = qBound(1, mb, 4096); }
    int topeMB() const { return m_topeMB; }

private:
    QString archivoDe(const QDate& dia) const;

    bool m_encendido = false;
    int m_dias = 90;   // el máximo de fábrica que pide el encargo
    int m_topeMB = 64;
};

}  // namespace lemon
