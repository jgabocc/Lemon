// `lemon-sql.exe` — el proceso que habla con las bases de datos.
//
// **En C++, con Qt SQL, y no con un runtime aparte.** Se consideró meter Node
// para reutilizar un paquete ya escrito; los números lo decidieron: `node.exe`
// solo ocupa 88 MB —más que el instalador entero de Lemon— y trae su propio
// calendario de parches. Qt SQL ya está pagado con Qt y ocupa 300 KB, y trae
// compilados los controladores de SQLite, PostgreSQL y ODBC.
//
// Los cuatro motores:
//
// | motor | por dónde |
// |---|---|
// | SQLite | `QSQLITE`, que ya viene |
// | PostgreSQL | `QPSQL`, que ya viene; necesita `libpq` al lado |
// | MySQL/MariaDB | `QMYSQL`, contra MariaDB Connector/C |
// | SQL Server | `QODBC`, que es lo nativo de Windows |
//
// Y vive en su proceso por la tercera regla, que aquí no es teórica: **un
// servidor caído bloquea una conexión durante minutos**. Si eso pasara dentro de
// la ventana, la ventana estaría muerta ese rato.
//
// Lo que entra, una línea de JSON por mensaje:
//     {"do":"test","conn":{…}}
//     {"do":"schema","conn":{…},"table":"clientes"}
//     {"do":"query","conn":{…},"sql":"SELECT …","limit":200}
//     {"do":"cancel"}
//
// Lo que sale:
//     {"ready":true}
//     {"ok":true,"ms":12}
//     {"tables":[…]}  {"columns":[…]}
//     {"rows":[…],"columns":[…],"more":true,"ms":31}
//     {"failed":true,"why":"…"}
//
// ── EN ──────────────────────────────────────────────────────────────────────
// `lemon-sql.exe` — the process that talks to databases.
//
// **In C++, with Qt SQL, and not with a separate runtime.** Bundling Node was
// considered to reuse an already-written package; the numbers decided it:
// `node.exe` alone is 88 MB —more than the whole Lemon installer— and brings its
// own patch calendar. Qt SQL is already paid for with Qt and is 300 KB.
//
// It lives in its own process because of the third rule, which here is not
// theoretical: **a server that is down blocks a connection for minutes**.
#include <QCoreApplication>
#include <QDateTime>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlDriver>
#include <QSqlError>
#include <QSqlField>
#include <QSqlIndex>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QThread>
#include <QUuid>

#include <atomic>
#include <cstdio>
#include <iostream>
#include <mutex>
#include <string>

#include "lemon/Conexiones.h"
#include "lemon/Credenciales.h"
#include "lemon/ReglasDeEscritura.h"

namespace {

std::mutex laBoca;

void decir(const QJsonObject& que) {
    const QByteArray linea =
        QJsonDocument(que).toJson(QJsonDocument::Compact) + '\n';
    std::lock_guard<std::mutex> cerrado(laBoca);
    std::fwrite(linea.constData(), 1, size_t(linea.size()), stdout);
    std::fflush(stdout);
}

void fallo(const QString& porque) {
    decir({{QStringLiteral("failed"), true}, {QStringLiteral("why"), porque}});
}

std::atomic<bool> hayQueCortar{false};

// Abre la conexión. El nombre es único por llamada: Qt las guarda por nombre y
// dos con el mismo se pisan.
QSqlDatabase abrir(const lemon::Conexion& cual, QString* porque) {
    const QString controlador = cual.comoLoLlamaQt();
    if (controlador.isEmpty()) {
        *porque = QStringLiteral("no se sabe hablar con «%1»").arg(cual.motor);
        return {};
    }
    if (!QSqlDatabase::isDriverAvailable(controlador)) {
        // **En lenguaje llano.** Un error de ODBC no lo entiende nadie, y quien
        // lo ve tiene que saber qué pedirle a su departamento de TI.
        *porque = QStringLiteral(
                      "falta el controlador de %1 en este equipo. Pídeselo a "
                      "quien lleve los equipos: es «%2»")
                      .arg(cual.motor, controlador);
        return {};
    }

    QSqlDatabase db = QSqlDatabase::addDatabase(
        controlador,
        QStringLiteral("lemon-%1").arg(QUuid::createUuid().toString(QUuid::Id128)));

    if (controlador == QLatin1String("QSQLITE")) {
        db.setDatabaseName(cual.base.isEmpty() ? cual.servidor : cual.base);
    } else if (controlador == QLatin1String("QODBC")) {
        // ODBC quiere la cadena entera. La contraseña se pega **aquí**, al
        // vuelo: no está escrita en ninguna configuración.
        QStringList trozos;
        if (!cual.opciones.isEmpty()) trozos.append(cual.opciones);
        if (!cual.servidor.isEmpty())
            trozos.append(QStringLiteral("Server=") + cual.servidor);
        if (!cual.base.isEmpty())
            trozos.append(QStringLiteral("Database=") + cual.base);
        if (!cual.usuario.isEmpty())
            trozos.append(QStringLiteral("Uid=") + cual.usuario);
        if (!cual.credencial.isEmpty()) {
            const QString clave = lemon::Credenciales::leer(cual.credencial);
            if (!clave.isEmpty())
                trozos.append(QStringLiteral("Pwd=") + clave);
        }
        db.setDatabaseName(trozos.join(QLatin1Char(';')));
    } else {
        const QString anfitrion = cual.servidor.section(QLatin1Char(':'), 0, 0);
        const int puerto = cual.servidor.section(QLatin1Char(':'), 1, 1).toInt();
        db.setHostName(anfitrion);
        if (puerto > 0) db.setPort(puerto);
        db.setDatabaseName(cual.base);
        db.setUserName(cual.usuario);
        if (!cual.credencial.isEmpty())
            db.setPassword(lemon::Credenciales::leer(cual.credencial));
        if (!cual.opciones.isEmpty()) db.setConnectOptions(cual.opciones);
    }

    if (!db.open()) {
        *porque = db.lastError().text().trimmed();
        const QString nombre = db.connectionName();
        db = QSqlDatabase();
        QSqlDatabase::removeDatabase(nombre);
        return {};
    }
    return db;
}

// El esquema: qué tablas hay, y qué columnas tiene una.
//
// **Se cachea el esquema, jamás los datos** —eso lo hace quien llama—: ahí hay
// información de clientes y no tiene por qué estar en ningún sitio dos veces.
void contarElEsquema(QSqlDatabase& db, const QString& tabla) {
    if (tabla.isEmpty()) {
        QJsonArray cuales;
        for (const QString& t : db.tables(QSql::Tables)) cuales.append(t);
        for (const QString& t : db.tables(QSql::Views)) cuales.append(t);
        decir({{QStringLiteral("tables"), cuales}});
        return;
    }

    const QSqlRecord ficha = db.record(tabla);
    QJsonArray columnas;
    for (int n = 0; n < ficha.count(); ++n) {
        const QSqlField f = ficha.field(n);
        QJsonObject o;
        o.insert(QStringLiteral("name"), f.name());
        o.insert(QStringLiteral("type"), QString::fromLatin1(f.metaType().name()));
        o.insert(QStringLiteral("nullable"), f.requiredStatus() != QSqlField::Required);
        if (f.length() >= 0) o.insert(QStringLiteral("length"), f.length());
        columnas.append(o);
    }

    QJsonArray clave;
    const QSqlIndex primaria = db.primaryIndex(tabla);
    for (int n = 0; n < primaria.count(); ++n) clave.append(primaria.fieldName(n));

    decir({{QStringLiteral("columns"), columnas},
           {QStringLiteral("key"), clave},
           {QStringLiteral("table"), tabla}});
}

}  // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);

    std::string primera;
    if (!std::getline(std::cin, primera)) return 0;

    const QJsonObject orden =
        QJsonDocument::fromJson(QByteArray::fromStdString(primera)).object();
    const QString que = orden.value(QStringLiteral("do")).toString();

    const lemon::Conexion cual =
        lemon::Conexion::desdeJson(orden.value(QStringLiteral("conn")).toObject());
    if (!cual.vale()) {
        fallo(QStringLiteral("no se dijo con qué base hablar"));
        return 2;
    }

    decir({{QStringLiteral("ready"), true}});

    QString porque;
    QElapsedTimer reloj;
    reloj.start();

    QSqlDatabase db = abrir(cual, &porque);
    if (!db.isOpen()) {
        fallo(porque);
        return 3;
    }

    if (que == QLatin1String("test")) {
        decir({{QStringLiteral("ok"), true},
               {QStringLiteral("ms"), reloj.elapsed()},
               {QStringLiteral("driver"), cual.comoLoLlamaQt()}});
    } else if (que == QLatin1String("schema")) {
        contarElEsquema(db, orden.value(QStringLiteral("table")).toString());
    } else if (que == QLatin1String("query")) {
        const QString sentencia = orden.value(QStringLiteral("sql")).toString();

        // **Las reglas, antes de que salga nada.**
        //
        // Se comprueban aquí y también arriba, en Lemon: dos sitios a propósito.
        // Quien escriba en la tubería a mano se encuentra lo mismo.
        const auto veredicto = lemon::ReglasDeEscritura::mirar(
            sentencia, cual.escribible, cual.esProduccion, cual.nombre,
            orden.value(QStringLiteral("confirm")).toString());

        if (veredicto != lemon::ReglasDeEscritura::Veredicto::Pasa) {
            using V = lemon::ReglasDeEscritura::Veredicto;
            fallo(veredicto == V::NoEsEscribible
                      ? QStringLiteral("esta conexión es de solo lectura")
                  : veredicto == V::SinWhere
                      ? QStringLiteral("un UPDATE o un DELETE sin WHERE no se "
                                       "ejecuta nunca")
                      : QStringLiteral("contra producción hay que escribir el "
                                       "nombre de la conexión"));
            return 4;
        }

        // Cuántas filas se traen. **Nunca una tabla entera a memoria.**
        const int tope = qBound(1, orden.value(QStringLiteral("limit")).toInt(200),
                                100000);

        QSqlQuery consulta(db);
        consulta.setForwardOnly(true);
        if (!consulta.exec(sentencia)) {
            fallo(consulta.lastError().text().trimmed());
            return 5;
        }

        QJsonArray columnas;
        const QSqlRecord ficha = consulta.record();
        for (int n = 0; n < ficha.count(); ++n) columnas.append(ficha.fieldName(n));

        QJsonArray filas;
        int cuantas = 0;
        bool hayMas = false;
        while (consulta.next()) {
            if (hayQueCortar.load(std::memory_order_relaxed)) break;
            if (cuantas >= tope) {
                hayMas = true;
                break;
            }
            QJsonArray fila;
            for (int n = 0; n < ficha.count(); ++n)
                fila.append(QJsonValue::fromVariant(consulta.value(n)));
            filas.append(fila);
            ++cuantas;
        }

        decir({{QStringLiteral("rows"), filas},
               {QStringLiteral("columns"), columnas},
               {QStringLiteral("more"), hayMas},
               {QStringLiteral("affected"), consulta.numRowsAffected()},
               {QStringLiteral("ms"), reloj.elapsed()}});
    } else {
        fallo(QStringLiteral("no se entiende «%1»").arg(que));
    }

    const QString nombre = db.connectionName();
    db.close();
    db = QSqlDatabase();
    QSqlDatabase::removeDatabase(nombre);
    return 0;
}
