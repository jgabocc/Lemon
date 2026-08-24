// Una petición guardada: lo que se escribe una vez y se dispara desde la barra.
//
// Lo que nadie más puede hacer no es un cliente HTTP con pestañas —Postman
// existe y es gratis— sino que **una petición guardada sea una entrada más del
// índice**: se escribe «crear cliente» en la barra y ahí está, junto a los
// archivos, ordenada por lo que más se usa.
//
// Por eso el formato es un archivo de texto —`.lemonapi`, con la forma de un
// `.http` para que cualquier editor lo coloree— y no una fila en una base de
// datos: un archivo se indexa solo, se versiona en Git, se manda por correo y se
// pone en un compartido de red, que con la fase C es el catálogo de APIs de la
// empresa sin construir catálogo ninguno.
//
// ── lo que NO va en el archivo ──────────────────────────────────────────────
//
// **Los tokens.** Sin excepción: un archivo con un token de producción termina
// en un repositorio en dos semanas. La petición nombra una credencial y el valor
// vive en el Almacén de credenciales de Windows.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// A saved request: written once, fired from the bar.
//
// What nobody else can do is not an HTTP client with tabs —Postman exists and is
// free— but making **a saved request one more entry in the index**.
//
// **Tokens never go in the file.** Without exception: a file with a production
// token ends up in a repository within two weeks.
#pragma once

#include <QHash>
#include <QString>
#include <QStringList>

namespace lemon {

struct Peticion_API {
    QString nombre;       // lo que se lee en la barra
    QString verbo;        // GET, POST…
    QString direccion;    // con `{{variables}}` del entorno si hace falta
    QHash<QString, QString> cabeceras;
    QStringList juegosDeCabeceras;   // los reutilizables que usa, por su nombre
    QString cuerpo;
    QString credencial;   // el **nombre** de la credencial, nunca su valor
    QString ruta;         // de dónde se leyó, si vino de un archivo

    // Las galletas que hay que mandar. Van aparte de las cabeceras porque se
    // escriben de otra forma —`@cookie: sesion=abc`— y porque una API que pide
    // una galleta de sesión suele pedir varias.
    QHash<QString, QString> galletas;

    // El JWT: **el nombre de la credencial**, no el token.
    //
    // Se manda como `Authorization: Bearer <valor>`, que es como lo pide
    // prácticamente todo. Es lo mismo que `credencial` con el esquema puesto, y
    // se separa porque quien configura una API piensa «aquí va el JWT» y no
    // «aquí va una credencial que además lleva la palabra Bearer delante».
    //
    // **El valor no está aquí ni pasa por aquí.** Se resuelve en el proceso que
    // sale, que es el único que lo ve.
    QString jwt;

    // Contra qué entorno se dispara si no se dice otra cosa.
    QString entorno;

    bool vale() const { return !verbo.isEmpty() && !direccion.isEmpty(); }

    // ¿Es de las que hay que enseñar antes de disparar?
    //
    // La barra entrena a escribir rápido y pulsar Enter sin mirar. Excelente
    // para buscar, peligroso para `DELETE`.
    bool esDeLasQuePreguntan() const {
        return verbo != QLatin1String("GET") && verbo != QLatin1String("HEAD");
    }
};

// Un entorno: dónde apunta y con qué variables.
struct Entorno {
    QString nombre;              // development, staging, production…
    QString base;                // la dirección de partida
    QHash<QString, QString> variables;
    // **La marca de producción es un interruptor, no el nombre.**
    //
    // Así funciona igual con un entorno llamado `prod`, `prd` o `canary`. Mirar
    // el nombre sería adivinar, y adivinar mal aquí significa disparar un
    // `DELETE` contra el sitio donde están los clientes.
    bool esProduccion = false;
};

class Peticiones {
public:
    // Lee un `.lemonapi`. El formato es el de un `.http`:
    //
    //     # crear cliente
    //     POST {{base}}/clientes
    //     Content-Type: application/json
    //     @cred: nuestra-api
    //
    //     {"nombre": "Ana"}
    //
    // La primera línea de comentario es el nombre que se lee en la barra. `@cred`
    // nombra una credencial del Almacén; **su valor no está aquí**.
    static Peticion_API leerTexto(const QString& texto, QString* porque = nullptr);
    static Peticion_API leerArchivo(const QString& ruta, QString* porque = nullptr);
    static QString comoTexto(const Peticion_API& que);

    // Sustituye `{{variables}}` con lo que diga el entorno.
    static QString conElEntorno(const QString& texto, const Entorno& donde);

    // La extensión que se indexa como cualquier otra.
    static QString extension() { return QStringLiteral("lemonapi"); }
};

}  // namespace lemon
