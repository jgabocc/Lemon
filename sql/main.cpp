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
// ── cortar es cortar en el servidor ─────────────────────────────────────────
//
// Escape no puede ser «dejo de escuchar». Una consulta que sigue viva al otro
// lado se sigue comiendo la CPU del servidor y sigue con sus bloqueos puestos,
// y quien la lanzó cree que la paró. Por eso al conectar se apunta **el número
// de sesión** y al cortar se abre una **segunda conexión** que le dice al motor
// que la mate, cada uno en su idioma:
//
// | motor | quién es | cómo se mata |
// |---|---|---|
// | PostgreSQL | `pg_backend_pid()` | `pg_cancel_backend(pid)` |
// | MySQL/MariaDB | `CONNECTION_ID()` | `KILL QUERY id` |
// | SQL Server | `@@SPID` | `KILL id` —hace falta permiso— |
// | SQLite | no hay servidor | el archivo es local: basta con soltarlo |
//
// Lo que entra, una línea de JSON por mensaje:
//     {"do":"test","conn":{…}}
//     {"do":"schema","conn":{…},"table":"clientes"}
//     {"do":"query","conn":{…},"sql":"SELECT …","limit":200}
//     {"do":"cancel"}
//     {"do":"bye"}
//
// ── y una regla del contrato que hay que escribir ───────────────────────────
//
// **La entrada se deja abierta hasta que este proceso se va solo.**
//
// Cerrarla significa «quien me lanzó se fue», y entonces se corta lo que se
// esté haciendo: un proceso huérfano ocupando una sesión de un servidor no le
// sirve a nadie. Es deliberado, y no se puede distinguir por otro camino —a
// nivel del sistema, un padre que muere y un padre que cierra educadamente la
// tubería son la misma cosa—.
//
// Así que un cliente que mande su orden y cierre la entrada acto seguido está
// pidiendo que se cancele. No hace falta: este proceso atiende **una** orden y
// se va solo al contestarla.
//
// No estaba escrito, y costó una prueba que fallaba una de cada tantas y solo
// decía «esperaba 2 filas y había 0».
//
// Lo que sale:
//     {"ready":true}
//     {"ok":true,"ms":12}
//     {"tables":[…]}  {"columns":[…]}
//     {"rows":[…],"columns":[…],"more":true,"ms":31}
//     {"cancelled":true}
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
//
// And cancelling means cancelling **on the server**: a query still alive on the
// other side keeps burning CPU and holding its locks while whoever fired it
// believes it stopped. The session id is recorded on connect and a second
// connection tells the engine to kill it.
#include <QCoreApplication>
#include <QDateTime>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QMetaType>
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

#include <process.h>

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

void cerrar(QSqlDatabase& db) {
    if (!db.isValid()) return;
    const QString nombre = db.connectionName();
    if (db.isOpen()) db.close();
    db = QSqlDatabase();
    QSqlDatabase::removeDatabase(nombre);
}

// ── quién soy al otro lado ──────────────────────────────────────────────────
//
// Se pregunta **al conectar**, no al cortar: cuando hay que cortar, la conexión
// está ocupada con la consulta y no acepta una pregunta más.
QString comoMePregunto(const QString& controlador) {
    if (controlador == QLatin1String("QPSQL"))
        return QStringLiteral("SELECT pg_backend_pid()");
    if (controlador == QLatin1String("QMYSQL"))
        return QStringLiteral("SELECT CONNECTION_ID()");
    if (controlador == QLatin1String("QODBC"))
        return QStringLiteral("SELECT @@SPID");
    return {};   // SQLite no tiene servidor a quien preguntarle
}

QString comoSeMata(const QString& controlador, const QString& quien) {
    if (controlador == QLatin1String("QPSQL"))
        return QStringLiteral("SELECT pg_cancel_backend(%1)").arg(quien);
    if (controlador == QLatin1String("QMYSQL"))
        return QStringLiteral("KILL QUERY %1").arg(quien);
    if (controlador == QLatin1String("QODBC"))
        return QStringLiteral("KILL %1").arg(quien);
    return {};
}

// Lo que hace falta para poder matar: quién soy, y con qué conexión volver.
struct Sesion {
    lemon::Conexion cual;
    QString controlador;
    QString quien;              // el número de sesión, vacío si no hay servidor
};
Sesion laSesion;
std::mutex deLaSesion;

// **La segunda conexión.** No se puede usar la primera: está ocupada.
void matarLaConsultaEnElServidor() {
    Sesion mia;
    {
        std::lock_guard<std::mutex> cerrado(deLaSesion);
        mia = laSesion;
    }
    if (mia.quien.isEmpty()) return;   // SQLite, o no se supo preguntar

    const QString sentencia = comoSeMata(mia.controlador, mia.quien);
    if (sentencia.isEmpty()) return;

    QString porque;
    QSqlDatabase otra = abrir(mia.cual, &porque);
    if (!otra.isOpen()) return;   // no se pudo: al menos se deja de escuchar
    QSqlQuery(otra).exec(sentencia);
    cerrar(otra);
}

// De qué tipo es una columna, **en palabras**.
//
// Qt contesta con el nombre de su tipo —`QString`, `qlonglong`—, que es el
// nombre de una clase de C++ y no se lo dice a nadie que esté mirando una tabla.
// Cada motor llama a lo suyo de otra forma —`VARCHAR2`, `NVARCHAR`, `TEXT`— y
// repetir el nombre del motor tampoco ayuda a quien viene del otro. Lo que hace
// falta saber es qué cabe ahí dentro.
QString enLlano(QMetaType tipo) {
    switch (tipo.id()) {
        case QMetaType::QString:
        case QMetaType::QChar:
            return QStringLiteral("text");
        case QMetaType::Int:
        case QMetaType::UInt:
        case QMetaType::LongLong:
        case QMetaType::ULongLong:
        case QMetaType::Short:
        case QMetaType::UShort:
            return QStringLiteral("number");
        case QMetaType::Double:
        case QMetaType::Float:
            return QStringLiteral("decimal");
        case QMetaType::Bool:
            return QStringLiteral("yes/no");
        case QMetaType::QDate:
            return QStringLiteral("date");
        case QMetaType::QTime:
            return QStringLiteral("time");
        case QMetaType::QDateTime:
            return QStringLiteral("date and time");
        case QMetaType::QByteArray:
            return QStringLiteral("bytes");
        default:
            break;
    }
    // Lo que no se sepa se dice tal cual, que es mejor que callarse: quien lo
    // vea al menos puede buscarlo.
    return QString::fromLatin1(tipo.name());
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
        o.insert(QStringLiteral("type"), enLlano(f.metaType()));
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

// ── el hilo que escucha mientras se trabaja ─────────────────────────────────
//
// La consulta corre en el hilo principal y puede tardar minutos. La orden de
// cortar tiene que llegar **mientras tanto**, así que la entrada se lee en otro
// hilo. Es lo mismo que hace `lemon-http`.
class Oreja : public QThread {
public:
    void run() override {
        std::string linea;
        while (std::getline(std::cin, linea)) {
            const QJsonObject o =
                QJsonDocument::fromJson(QByteArray::fromStdString(linea)).object();
            const QString que = o.value(QStringLiteral("do")).toString();
            if (que == QLatin1String("cancel")) {
                // ── lo que falta: **decir qué consulta se corta** ────────
                //
                // Un `cancel` sin nombre solo puede querer decir «corta lo que
                // haya», y eso deja una carrera: si llega tarde —entre el final
                // de una consulta y el principio de la siguiente— mata a la
                // siguiente, que nadie pidió cortar. Se ve como una consulta que
                // contesta «cancelada» sin que nadie la haya cancelado.
                //
                // La cura es que el `cancel` lleve el número de la consulta y
                // que aquí se compare: un corte para una que ya acabó no toca la
                // que está corriendo. Falta por hacer, y esta escrito aqui
                // porque es donde se va a leer.
                hayQueCortar.store(true, std::memory_order_relaxed);
                matarLaConsultaEnElServidor();
                continue;
            }
            if (que == QLatin1String("bye")) {
                hayQueCortar.store(true, std::memory_order_relaxed);
                return;
            }
        }
        // La entrada se cerró: quien nos lanzó se fue. No tiene sentido seguir
        // ocupando un servidor para nadie.
        hayQueCortar.store(true, std::memory_order_relaxed);
    }
};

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

    QString porque;
    QElapsedTimer reloj;
    reloj.start();

    QSqlDatabase db = abrir(cual, &porque);
    if (!db.isOpen()) {
        decir({{QStringLiteral("ready"), true}});
        fallo(porque);
        return 3;
    }

    // Quién soy al otro lado, **antes de ponerme a trabajar**.
    {
        const QString pregunta = comoMePregunto(cual.comoLoLlamaQt());
        QString quien;
        if (!pregunta.isEmpty()) {
            QSqlQuery q(db);
            if (q.exec(pregunta) && q.next()) quien = q.value(0).toString();
        }
        std::lock_guard<std::mutex> cerrado(deLaSesion);
        laSesion = {cual, cual.comoLoLlamaQt(), quien};
    }

    // ── y se dice **si esto se puede cortar por dentro** ───────────────
    //
    // Con un servidor detrás, sí: hay una sesión que matar desde otra conexión,
    // y el motor devuelve el control aunque la consulta esté dentro de `exec`.
    //
    // Con SQLite, **no**: no hay servidor, y todo el tiempo se va dentro de una
    // llamada que no mira nada mientras corre. La única forma de parar eso es
    // que quien nos lanzó nos corte la luz —y puede: el archivo es local y se
    // suelta al morir el proceso—. Decírselo es lo que le deja esperar poco en
    // vez de esperar por si acaso.
    decir({{QStringLiteral("ready"), true},
           {QStringLiteral("cancellable"), !laSesion.quien.isEmpty()}});

    // Y a partir de aquí se puede cortar.
    Oreja oreja;
    oreja.start();

    int codigo = 0;

    if (que == QLatin1String("test")) {
        decir({{QStringLiteral("ok"), true},
               {QStringLiteral("ms"), reloj.elapsed()},
               {QStringLiteral("driver"), cual.comoLoLlamaQt()},
               {QStringLiteral("session"), laSesion.quien}});
    } else if (que == QLatin1String("schema")) {
        contarElEsquema(db, orden.value(QStringLiteral("table")).toString());
    } else if (que == QLatin1String("query")) {
        const QString sentencia = orden.value(QStringLiteral("sql")).toString();

        // ── una cancelación vale para **la consulta que se canceló** ──────
        //
        // La marca se ponía a cierto al cortar y no la bajaba nadie: a partir de
        // ahí, **todas las consultas siguientes de este puente morían sin haber
        // empezado**, y contestaban «cancelada» sin que nadie hubiera cancelado
        // nada. Quien corta una consulta lenta y lanza otra no está cortando la
        // segunda.
        //
        // Se baja aquí, al empezar una nueva, y no al acabar la de antes: si se
        // bajara al acabar, un «cancel» que llegue tarde —entre el final de una
        // y el principio de otra— se comería la siguiente igual.
        hayQueCortar.store(false, std::memory_order_relaxed);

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
                      ? QStringLiteral("contra produccion, un UPDATE o un "
                                       "DELETE sin WHERE no se ejecuta")
                      : QStringLiteral("contra producción hay que escribir el "
                                       "nombre de la conexión"));
            codigo = 4;
        } else {
            // Cuántas filas se traen. **Nunca una tabla entera a memoria.**
            const int tope =
                qBound(1, orden.value(QStringLiteral("limit")).toInt(200), 100000);

            QSqlQuery consulta(db);
            consulta.setForwardOnly(true);
            if (!consulta.exec(sentencia)) {
                // Cortada a mitad, el motor devuelve un error suyo. Decir «falló»
                // sería mentir sobre lo que pasó.
                if (hayQueCortar.load(std::memory_order_relaxed))
                    decir({{QStringLiteral("cancelled"), true},
                           {QStringLiteral("ms"), reloj.elapsed()}});
                else
                    fallo(consulta.lastError().text().trimmed());
                codigo = 5;
            } else {
                QJsonArray columnas;
                const QSqlRecord ficha = consulta.record();
                for (int n = 0; n < ficha.count(); ++n)
                    columnas.append(ficha.fieldName(n));

                QJsonArray filas;
                int cuantas = 0;
                bool hayMas = false;
                bool cortada = false;
                while (consulta.next()) {
                    if (hayQueCortar.load(std::memory_order_relaxed)) {
                        cortada = true;
                        break;
                    }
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

                if (cortada) {
                    decir({{QStringLiteral("cancelled"), true},
                           {QStringLiteral("ms"), reloj.elapsed()}});
                    codigo = 5;
                } else {
                    decir({{QStringLiteral("rows"), filas},
                           {QStringLiteral("columns"), columnas},
                           {QStringLiteral("more"), hayMas},
                           {QStringLiteral("affected"), consulta.numRowsAffected()},
                           {QStringLiteral("ms"), reloj.elapsed()}});
                }
            }
        }
    } else {
        fallo(QStringLiteral("no se entiende «%1»").arg(que));
        codigo = 6;
    }

    cerrar(db);

    // ── y se sale, sin recoger nada ──────────────────────────────
    //
    // La oreja está bloqueada leyendo la entrada y no va a volver: esperarla
    // sería dejar el proceso vivo hasta que a quien nos lanzó le apeteciera
    // cerrar la tubería. Y matarla tampoco vale: `terminate()` sobre un hilo
    // parado dentro de `getline` deja el bloqueo de la entrada tomado, y el
    // proceso se queda sin salir. Se veia como una prueba que esperaba veinte
    // segundos y volvia con las manos vacias.
    //
    // Aqui no hay nada que recoger: la conexion ya esta cerrada y lo que habia
    // que decir ya se dijo y se vacio. Se sale y punto.
    std::fflush(stdout);
    std::fflush(stderr);
    ::_exit(codigo);
}
