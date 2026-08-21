// El catálogo de órdenes: lo que se puede pedirle a Lemon desde la consola.
//
// Vive en el núcleo a propósito, porque lo usan los dos lados. El programa de
// consola lo usa para entender lo que se escribió y para escribir la ayuda; el
// proceso residente, para saber qué le están pidiendo. Un solo catálogo: si se
// añade una orden, las dos puertas se enteran a la vez.
//
// Lo que viaja entre uno y otro es una línea de JSON, igual que con el puente
// de comandos.
#pragma once

#include <QHash>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

namespace lemon {

// Cómo terminó. Son los códigos con los que sale el programa de consola, y
// tienen que poder distinguirse en un script.
namespace salida {
inline constexpr int bien = 0;
inline constexpr int fallo = 1;         // se entendió, pero no se pudo hacer
inline constexpr int malEscrito = 2;    // no se entendió lo que se pidió
inline constexpr int noEsta = 3;        // lo que se pedía no existe
inline constexpr int sinLemon = 4;      // no se pudo hablar con Lemon
}  // namespace salida

// Una opción que admite una orden.
struct Opcion {
    QString nombre;       // "limit", que en la consola se escribe --limit
    bool llevaValor = false;
    QString queHace;
    QString ejemploDelValor;
};

// Una orden del catálogo.
struct DefinicionOrden {
    QString nombre;         // "search", "index status"…
    QString queHace;
    QString comoSeUsa;      // "lemon search <consulta> [opciones]"
    int argumentosMinimos = 0;
    int argumentosMaximos = 0;  // -1 para "los que hagan falta"
    QList<Opcion> opciones;
    QStringList ejemplos;
};

// Lo que se pidió, ya entendido.
struct Peticion {
    QString nombre;
    QStringList argumentos;
    QHash<QString, QString> opciones;  // las que no llevan valor quedan vacías

    bool tiene(const QString& opcion) const { return opciones.contains(opcion); }
    QString valor(const QString& opcion, const QString& siNo = QString()) const {
        return opciones.value(opcion, siNo);
    }
    int numero(const QString& opcion, int siNo) const;

    QJsonObject aJson() const;
    static Peticion desdeJson(const QJsonObject& o);
};

// Lo que Lemon contesta.
struct Respuesta {
    int codigo = salida::bien;
    QString texto;      // para leer con los ojos
    QJsonValue datos;   // para --json

    bool bien() const { return codigo == salida::bien; }

    QJsonObject aJson() const;
    static Respuesta desdeJson(const QJsonObject& o);

    static Respuesta ok(const QString& texto = QString(),
                        const QJsonValue& datos = QJsonValue());
    static Respuesta error(const QString& texto, int codigo = salida::fallo);
};

// El catálogo entero, en el orden en que se enseña en la ayuda.
const QList<DefinicionOrden>& catalogoDeOrdenes();
// La definición de una orden, o nullptr si no existe.
const DefinicionOrden* buscarOrden(const QString& nombre);

// Entiende lo que se escribió en la consola. `argumentos` no incluye el nombre
// del programa. Devuelve false y explica por qué si no se entiende.
bool analizarOrden(const QStringList& argumentos, Peticion* fuera, QString* errorFuera);

// La ayuda: la general, o la de una orden concreta.
QString ayudaGeneral();
QString ayudaDe(const QString& nombre);

}  // namespace lemon
