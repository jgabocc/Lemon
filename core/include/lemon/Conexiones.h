// Las bases de datos que se pueden consultar, guardadas.
//
// Una por defecto —la que se usa si no se dice otra— y **cuantas haga falta**,
// cada una con su cadena de conexión. Se guardan en la configuración, junto a
// todo lo demás.
//
// ── lo que NO se guarda ─────────────────────────────────────────────────────
//
// **La contraseña.** Sin excepción, y por lo mismo que los tokens de la fase F:
// un `config.json` con la contraseña de producción acaba en un repositorio o en
// una copia de seguridad de alguien. La conexión nombra una credencial y el
// valor vive en el Almacén de credenciales de Windows.
//
// Si alguien pega una cadena entera con `Password=...` dentro, la contraseña se
// **saca** de ahí y se guarda donde toca. No se rechaza —quien la pegó quería
// que funcionara— pero no se queda escrita.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The databases that can be queried, saved.
//
// One by default —the one used when none is named— and **as many more as
// needed**, each with its connection string. They live in the settings, next to
// everything else.
//
// **The password is not saved.** No exceptions, for the same reason as phase F's
// tokens: a `config.json` with the production password ends up in a repository
// or in somebody's backup. The connection names a credential and the value lives
// in the Windows Credential Manager.
#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>

namespace lemon {

struct Conexion {
    QString nombre;        // como se lee y como se nombra desde la consola
    QString motor;         // sqlite, postgres, mysql, sqlserver
    QString servidor;      // anfitrión[:puerto], o la ruta en SQLite
    QString base;
    QString usuario;
    QString credencial;    // el **nombre** de la credencial, nunca su valor
    QString opciones;      // lo que sobre de la cadena, tal cual

    // **De fábrica toda conexión es de solo lectura.** Un `UPDATE` sin `WHERE`
    // disparado desde una barra que entrena a pulsar Enter sin mirar es peor que
    // cualquier `DELETE` de una API.
    bool escribible = false;
    // Y la marca de producción es un interruptor, no el nombre: funciona igual
    // con una llamada `prod`, `prd` o `la-de-verdad`.
    bool esProduccion = false;

    bool vale() const { return !nombre.isEmpty() && !motor.isEmpty(); }

    QJsonObject aJson() const;
    static Conexion desdeJson(const QJsonObject& o);

    // El nombre del controlador de Qt para este motor, o vacío si no se conoce.
    QString comoLoLlamaQt() const;
};

class Conexiones {
public:
    // Lee y escribe la lista. Vive en la configuración, en su propia clave.
    static QList<Conexion> todas();
    static bool guardar(const QList<Conexion>& cuales);

    static Conexion porNombre(const QString& nombre);
    static Conexion laPorDefecto();
    static bool establecerLaPorDefecta(const QString& nombre);

    // Añade o reemplaza por su nombre. Devuelve si se pudo.
    static bool poner(const Conexion& cual);
    static bool quitar(const QString& nombre);

    // Lee una cadena de conexión al uso —`Server=…;Database=…;User Id=…;
    // Password=…`— y la parte en piezas.
    //
    // **La contraseña sale aparte**, en `contrasenaFuera`, para que quien llame
    // la guarde donde va y no en la configuración.
    static Conexion desdeCadena(const QString& cadena, QString* contrasenaFuera);

    // Los motores que se saben hablar, para poder decirlo en lenguaje llano.
    static QStringList motores();
};

}  // namespace lemon
