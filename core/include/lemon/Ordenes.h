// El catálogo de órdenes: lo que se puede pedirle a Lemon desde la consola.
//
// Vive en el núcleo a propósito, porque lo usan los dos lados. El programa de
// consola lo usa para entender lo que se escribió y para escribir la ayuda; el
// proceso residente, para saber qué le están pidiendo. Un solo catálogo: si se
// añade una orden, las dos puertas se enteran a la vez.
//
// Lo que viaja entre uno y otro es una línea de JSON, igual que con el puente
// de comandos.
// ── EN ─────────────────────────────────────────────────────────────────────
// The command catalogue: what can be asked of Lemon from the console.
//
// It lives in the core on purpose, because both sides use it. The console program
// uses it to understand what was typed and to write the help; the resident process,
// to know what it is being asked for. One single catalogue: add a command and both
// doors find out at once.
//
// What travels between them is one line of JSON, same as with the command bridge.
#pragma once

#include <QHash>
#include <QJsonArray>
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

// La subrden de `lemon macro`, en su forma canónica.
//
// Las canónicas van en inglés porque la consola es un contrato; los alias en
// español valen y seguirán valiendo. La tabla está aquí, y no en cada puerta,
// porque **hay dos puertas**: la ventana y el proceso que corre sin ella. Dos
// tablas es donde una se queda corta y «ejecutar» funciona con Lemon abierto y
// no sin él.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The `lemon macro` subcommand, in its canonical form. Canonical names are in
// English because the console is a contract; the Spanish aliases work and will
// go on working. The table is here, not at each door, because **there are two
// doors**.
QString subordenDeMacro(const QString& que);

// Una opción que admite una orden.
struct Opcion {
    QString nombre;       // "limit", que en la consola se escribe --limit
    bool llevaValor = false;
    QString queHace;
    QString ejemploDelValor;
    QStringList alias;    // "limite", que sigue valiendo
};

// Una orden del catálogo.
//
// El nombre es siempre el inglés. Los alias son los nombres de siempre en
// español: valen igual y van a seguir valiendo, pero lo que viaja por dentro,
// lo que sale en `--json` y lo que se documenta es el canónico.
struct DefinicionOrden {
    QString nombre;         // "search", "index"…
    QString queHace;
    QString comoSeUsa;      // "lemon search <consulta> [opciones]"
    int argumentosMinimos = 0;
    int argumentosMaximos = 0;  // -1 para "los que hagan falta"
    QList<Opcion> opciones;
    QStringList ejemplos;
    QStringList alias;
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

// ── por qué la consola está en inglés ─────────────────────────────────
//
// La ventana habla el idioma de quien la mira. La consola no: es un contrato.
// Un script de integración continua, un archivo de tareas o el apunte que
// alguien dejó en un ticket no pueden dejar de funcionar porque la máquina
// donde corren tenga otro idioma puesto.
//
// Así que los nombres canónicos —de las órdenes, de las banderas y de las claves
// de `--json`— son ingleses y no cambian nunca. Los nombres en español siguen
// valiendo como alias permanentes: quien ya tenga algo escrito no tiene por
// qué reescribirlo.

// El catálogo entero, en el orden en que se enseña en la ayuda.
const QList<DefinicionOrden>& catalogoDeOrdenes();
// La definición de una orden, o nullptr si no existe. Entiende tanto el nombre
// canónico como cualquiera de sus alias.
const DefinicionOrden* buscarOrden(const QString& nombre);

// Entiende lo que se escribió en la consola. `argumentos` no incluye el nombre
// del programa. Devuelve false y explica por qué si no se entiende.
bool analizarOrden(const QStringList& argumentos, Peticion* fuera, QString* errorFuera);

// El catálogo entero en JSON, tal cual: nombres, alias, banderas, sintaxis y
// ejemplos.
//
// Lo usa `lemon help --json` y con eso se genera la página de la consola de la
// wiki. Que salga de aquí y no de un texto escrito aparte es lo que hace que no
// pueda quedarse vieja: una orden nueva aparece en la documentación sin que
// nadie toque la documentación.
QJsonArray catalogoEnJson();

// Los códigos con los que sale la consola.
QJsonArray codigosDeSalida();

// La ayuda: la general, o la de una orden concreta.
QString ayudaGeneral();
QString ayudaDe(const QString& nombre);

}  // namespace lemon
