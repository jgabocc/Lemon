// El esquema de las bases configuradas, guardado para poder buscarlo.
//
// **Esto es lo que hace valer la fase.** «¿Dónde está `cedula`?» es una pregunta
// que se hace todos los días y hoy no tiene respuesta rápida: hay que abrir un
// cliente, conectarse, y ponerse a mirar tabla por tabla. Con el esquema
// guardado, se escribe `cedula` en la misma barra donde se buscan archivos y
// salen las tablas que la tienen.
//
// ── se guarda el esquema, JAMÁS los datos ───────────────────────────────────
//
// Nombres de tablas y de columnas, y nada más. Ahí no hay información de nadie:
// que exista una tabla `clientes` con una columna `cedula` no es un dato de
// ningún cliente. Una sola fila guardada aquí sería la fase mal hecha, y hay una
// prueba que lo vigila.
//
// Se refresca a mano o al conectar; nunca solo y nunca en segundo plano: una
// base que se despierta sola cada cinco minutos es una base que alguien acaba
// apagando.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The schema of the configured databases, cached so it can be searched.
//
// **This is what makes the phase worth it.** "Where is `cedula`?" is a question
// asked every day with no quick answer today.
//
// **The schema is cached, never the data.** Table and column names, nothing
// else: that a `customers` table with a `cedula` column exists is nobody's
// personal data. One single row kept here would be the phase done wrong, and a
// test watches for it.
#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace lemon {

class EsquemaGuardado {
public:
    struct Tabla {
        QString conexion;
        QString nombre;
        QStringList columnas;
    };

    // Lo guardado, tal cual está en el archivo.
    static QVector<Tabla> todo();

    // Vuelve a preguntarle a la base y guarda lo que conteste. Devuelve cuántas
    // tablas quedaron, o -1 si no se pudo, con el motivo en `porque`.
    static int refrescar(const QString& conexion, QString* porque);

    // Las tablas que casan con lo escrito, **por nombre de tabla o de columna**.
    // El orden es el que se lee mejor: primero las que casan por su nombre.
    static QVector<Tabla> buscar(const QString& texto, int tope = 8);

    // Qué columnas de una tabla casan con lo escrito. Es lo que se enseña
    // debajo del nombre para que se vea **por qué** sale esa tabla.
    static QStringList columnasQueCasan(const Tabla& t, const QString& texto);

    // Se borra con la conexión: un esquema de una base que ya no está
    // configurada es una lista de nombres de tablas de nadie.
    static bool olvidar(const QString& conexion);

    static QString rutaDelArchivo();
};

}  // namespace lemon
