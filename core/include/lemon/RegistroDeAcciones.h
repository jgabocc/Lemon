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
        Portapapeles,  // entró algo al portapapeles
        Consulta,      // se preguntó algo a una base de datos
        Peticion,      // se disparó una petición a una API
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

    // ── el portapapeles ─────────────────────────────────────────────────
    //
    // Lo que se apunta de cada cosa copiada, **y nada más**: qué clase era,
    // cuánto ocupaba, de qué aplicación vino, y un resumen truncado. Para
    // archivos, cuántos y **sus extensiones**, no sus rutas.
    //
    // Ni una muestra. Ni los primeros caracteres. Si al revisar el código
    // apareciera cualquier fragmento de lo copiado, la fase estaría mal hecha.
    struct DelPortapapeles {
        QString clase;      // "text", "image", "files"
        qint64 tamano = 0;  // bytes, o cuántos archivos
        QString aplicacion; // de dónde vino, si se sabe
        QString resumen;    // SHA-256, doce caracteres
        QStringList extensiones;   // solo en archivos
        QString clasificacion;     // qué patrón casó, si alguno
        bool bloqueado = false;
    };
    bool apuntarDelPortapapeles(const DelPortapapeles& que);

    // El usuario como identificador seudónimo estable.
    //
    // Es lo que pide una empresa europea que quiera poder responder por el
    // registro sin llevar el nombre de nadie escrito en cada línea. El mismo
    // usuario da siempre el mismo identificador, y no se puede volver atrás.
    void establecerUsuarioSeudonimo(bool si) { m_seudonimo = si; }
    bool usuarioSeudonimo() const { return m_seudonimo; }

    // Quita del registro todo lo de un usuario. Es una solicitud de supresión.
    int quitarLoDe(const QString& usuario);
    // Y saca todo lo suyo, que es una de acceso.
    QString exportarLoDe(const QString& usuario) const;

    static QString resumenDe(const QByteArray& que);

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
    bool m_seudonimo = false;

    QString comoSeLlamaElUsuario() const;
};

}  // namespace lemon
