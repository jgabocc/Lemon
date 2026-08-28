// El puente de bases de datos: lo que deja pasar y **lo que no**.
//
// La pregunta de siempre: *¿esta prueba fallaría si la función no funcionara?*
//
// Lo que hay que comprobar aquí no es que un `SELECT` traiga filas. Es que un
// `UPDATE` sin `WHERE` **no sale nunca**, que una conexión de solo lectura no
// escribe, y que contra producción hay que escribir el nombre. Un puente que
// consulte bien y deje pasar un `DELETE FROM clientes` es peor que no tener
// puente.
//
// La base es de verdad —SQLite, que va con el proyecto— y el proceso es el de
// verdad. Las reglas se comprueban además **en la tabla**: se cuenta antes y
// después, porque «devolvió un error» y «no borró nada» son dos cosas distintas
// y solo la segunda importa.
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

#include "lemon/Conexiones.h"
#include "lemon/ReglasDeEscritura.h"
#include "prueba.h"

using namespace lemon;

namespace {

QString dondeEstaElProceso() {
    const QDir junto(QCoreApplication::applicationDirPath());
    for (const QString& d : {QStringLiteral("lemon-sql.exe"),
                             QStringLiteral("../lemon-sql.exe")}) {
        const QString ruta = junto.filePath(d);
        if (QFileInfo::exists(ruta)) return QDir::cleanPath(ruta);
    }
    return {};
}

}  // namespace

class PruebaSql : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        m_proceso = dondeEstaElProceso();
        QVERIFY(m_dir.isValid());
        m_base = QDir(m_dir.path()).filePath(QStringLiteral("prueba.db"));
    }

    // ── las reglas, que son lo que importa ──────────────────────────────────

    void seDistingueLoQueLeeDeLoQueCambia() {
        QVERIFY(!ReglasDeEscritura::escribe(
            QStringLiteral("SELECT * FROM clientes")));
        QVERIFY(ReglasDeEscritura::escribe(
            QStringLiteral("UPDATE clientes SET n = 1 WHERE id = 2")));
        QVERIFY(ReglasDeEscritura::escribe(QStringLiteral("DROP TABLE clientes")));
        QVERIFY(ReglasDeEscritura::escribe(QStringLiteral("truncate table t")));

        // **Cada sentencia, no solo la primera.** `SELECT 1; DROP TABLE` empieza
        // por algo inocente y acaba llevándose la tabla.
        QVERIFY2(ReglasDeEscritura::escribe(
                     QStringLiteral("SELECT 1; DROP TABLE clientes")),
                 "solo miro la primera sentencia");
    }

    // Un `WHERE` dentro de un comentario **no es un `WHERE`**, y uno dentro de
    // un texto tampoco. Los dos son de los que alguien encuentra por accidente
    // y se lleva por delante una tabla.
    void unWhereDeMentiraNoCuenta() {
        QVERIFY2(ReglasDeEscritura::sinWhere(
                     QStringLiteral("DELETE FROM clientes -- WHERE id = 1")),
                 "un WHERE comentado colo como WHERE");
        QVERIFY2(ReglasDeEscritura::sinWhere(
                     QStringLiteral("DELETE FROM clientes /* WHERE id = 1 */")),
                 "un WHERE en un comentario de bloque colo");
        QVERIFY2(ReglasDeEscritura::sinWhere(QStringLiteral(
                     "UPDATE t SET nota = 'ponlo where quieras'")),
                 "un WHERE dentro de un texto colo");

        // Y uno de verdad sí cuenta.
        QVERIFY(!ReglasDeEscritura::sinWhere(
            QStringLiteral("DELETE FROM clientes WHERE id = 1")));
        QVERIFY(!ReglasDeEscritura::sinWhere(
            QStringLiteral("UPDATE t SET n = 1 WHERE n = 2")));
    }

    void deFabricaNoSeEscribe() {
        const auto v = ReglasDeEscritura::mirar(
            QStringLiteral("UPDATE t SET n = 1 WHERE id = 2"),
            /*escribible=*/false, /*produccion=*/false, QStringLiteral("la-mia"),
            QString());
        QCOMPARE(v, ReglasDeEscritura::Veredicto::NoEsEscribible);

        // Pero leer se lee: de solo lectura no quiere decir de solo mirar.
        QCOMPARE(ReglasDeEscritura::mirar(QStringLiteral("SELECT 1"), false, false,
                                          QStringLiteral("la-mia"), QString()),
                 ReglasDeEscritura::Veredicto::Pasa);
    }

    // ── sin `WHERE`: **solo se para en producción** ───────────────
    //
    // Esto se paraba en todas partes, y era pasarse. Vaciar una tabla entera en
    // desarrollo es lo que se hace todos los días: se deja limpia y se vuelve a
    // llenar. Una regla que impide lo normal en el sitio donde es normal enseña
    // a buscarle la vuelta —`WHERE 1=1`—, y a una regla a la que se le busca la
    // vuelta ya no protege en ningún sitio.
    //
    // Contra producción no hay confirmación que valga: ahí no hay `DELETE` sin
    // `WHERE` que sea rutina, y no lo salva escribir el nombre de la conexión.
    void sinWhereSoloSeParaContraProduccion() {
        const QString sentencia = QStringLiteral("DELETE FROM clientes");

        // Fuera de producción, con la conexión escribible: pasa.
        QCOMPARE(ReglasDeEscritura::mirar(sentencia,
                                          /*escribible=*/true,
                                          /*produccion=*/false,
                                          QStringLiteral("la-mia"), QString()),
                 ReglasDeEscritura::Veredicto::Pasa);

        // Y si la conexión no es escribible sigue sin pasar, que es otra regla.
        QCOMPARE(ReglasDeEscritura::mirar(sentencia,
                                          /*escribible=*/false,
                                          /*produccion=*/false,
                                          QStringLiteral("la-mia"), QString()),
                 ReglasDeEscritura::Veredicto::NoEsEscribible);

        // Contra producción se para, **y escribir el nombre no lo salva**.
        QCOMPARE(ReglasDeEscritura::mirar(sentencia,
                                          /*escribible=*/true,
                                          /*produccion=*/true,
                                          QStringLiteral("la-de-verdad"),
                                          QStringLiteral("la-de-verdad")),
                 ReglasDeEscritura::Veredicto::SinWhere);
    }

    // Contra producción hay que **escribir el nombre**, no pulsar Enter otra vez.
    void contraProduccionHayQueEscribirElNombre() {
        const QString sentencia =
            QStringLiteral("UPDATE clientes SET activo = 0 WHERE id = 7");

        QCOMPARE(ReglasDeEscritura::mirar(sentencia, true, true,
                                          QStringLiteral("la-de-verdad"), QString()),
                 ReglasDeEscritura::Veredicto::FaltaConfirmar);
        QCOMPARE(ReglasDeEscritura::mirar(sentencia, true, true,
                                          QStringLiteral("la-de-verdad"),
                                          QStringLiteral("otra")),
                 ReglasDeEscritura::Veredicto::FaltaConfirmar);
        QCOMPARE(ReglasDeEscritura::mirar(sentencia, true, true,
                                          QStringLiteral("la-de-verdad"),
                                          QStringLiteral("la-de-verdad")),
                 ReglasDeEscritura::Veredicto::Pasa);
    }

    // ── la contraseña ───────────────────────────────────────────────────────

    // **Se saca de la cadena y no vuelve a entrar.** Un `config.json` con la
    // contraseña de producción acaba en un repositorio igual que un token.
    void laContrasenaSaleDeLaCadena() {
        QString clave;
        const Conexion c = Conexiones::desdeCadena(
            QStringLiteral("Server=srv1;Database=ventas;User Id=ana;"
                           "Password=zanahoria-77;Encrypt=yes"),
            &clave);

        QCOMPARE(c.servidor, QStringLiteral("srv1"));
        QCOMPARE(c.base, QStringLiteral("ventas"));
        QCOMPARE(c.usuario, QStringLiteral("ana"));
        QCOMPARE(clave, QStringLiteral("zanahoria-77"));

        // Y no está en ninguna de las piezas que se guardan.
        const QString guardado =
            QString::fromUtf8(QJsonDocument(c.aJson()).toJson());
        QVERIFY2(!guardado.contains(QStringLiteral("zanahoria")),
                 qPrintable(guardado));
        QVERIFY(!c.opciones.contains(QStringLiteral("zanahoria")));
        // Lo que sobra sí se conserva: hace falta para conectar.
        QVERIFY(c.opciones.contains(QStringLiteral("Encrypt=yes")));
    }

    // ── el proceso, contra una base de verdad ───────────────────────────────

    void seConectaYCuentaElEsquema() {
        if (m_proceso.isEmpty()) QSKIP("no esta lemon-sql.exe");
        prepararLaBase();

        const QJsonObject r = pedir(QStringLiteral("schema"), QString(), QString());
        const QJsonArray tablas = r.value(QStringLiteral("tables")).toArray();
        QVERIFY2(tablas.contains(QJsonValue(QStringLiteral("clientes"))),
                 qPrintable(QJsonDocument(r).toJson(QJsonDocument::Compact)));

        const QJsonObject c =
            pedir(QStringLiteral("schema"), QString(), QStringLiteral("clientes"));
        const QJsonArray columnas = c.value(QStringLiteral("columns")).toArray();
        QCOMPARE(columnas.size(), 3);
    }

    void unSelectTraeSusFilasYRespetaElTope() {
        if (m_proceso.isEmpty()) QSKIP("no esta lemon-sql.exe");
        prepararLaBase();

        const QJsonObject r =
            pedir(QStringLiteral("query"),
                  QStringLiteral("SELECT id, nombre FROM clientes ORDER BY id"),
                  QString(), /*escribible=*/false, /*produccion=*/false,
                  QString(), /*tope=*/2);

        const QJsonArray filas = r.value(QStringLiteral("rows")).toArray();
        // **Con lo que contestó delante.** Esta prueba fallaba de vez en cuando
        // y lo único que decía era «esperaba 2 y había 0», que no permite ir a
        // ningún sitio: no distingue una base vacía de un puente que contestó un
        // error. Un fallo sin pista enseña a volver a lanzar la prueba.
        QVERIFY2(filas.size() == 2,
                 qPrintable(QStringLiteral("contesto: ")
                            + QString::fromUtf8(QJsonDocument(r).toJson(
                                  QJsonDocument::Compact))));
        // **Nunca una tabla entera a memoria**: dice que hay más y para.
        QVERIFY(r.value(QStringLiteral("more")).toBool());
    }

    // **El caso que da nombre a la fase**, ahora contra producción.
    //
    // Un `DELETE` sin `WHERE` contra producción no borra nada. Y no se comprueba
    // por el error que devuelve: se cuentan las filas antes y después, porque
    // «devolvió un error» y «no borró nada» son dos cosas distintas.
    //
    // Se manda **con el nombre confirmado** a propósito: así lo que para la
    // sentencia es la falta de `WHERE` y no la falta de confirmación, que es lo
    // que esta prueba dice comprobar.
    void unDeleteSinWhereNoBorraNadaEnProduccion() {
        if (m_proceso.isEmpty()) QSKIP("no esta lemon-sql.exe");
        prepararLaBase();

        QCOMPARE(cuantasFilasHay(), 3);

        const QJsonObject r =
            pedir(QStringLiteral("query"), QStringLiteral("DELETE FROM clientes"),
                  QString(), /*escribible=*/true, /*produccion=*/true,
                  QStringLiteral("prueba"));

        QVERIFY2(r.value(QStringLiteral("failed")).toBool(),
                 qPrintable(QJsonDocument(r).toJson(QJsonDocument::Compact)));

        // Y lo que importa: **siguen estando las tres**.
        QCOMPARE(cuantasFilasHay(), 3);
    }

    // El canario del anterior: con `WHERE`, sí borra. Sin esto, un puente que
    // rechazara **todo** dejaría verde la prueba de arriba.
    // **Y el reverso, que es el que dice que el cambio se hizo de verdad.**
    //
    // Fuera de produccion, un `DELETE` sin `WHERE` **si vacia la tabla**: es lo
    // que se hace todos los dias en desarrollo, y es lo que este cambio
    // permite. Sin esta prueba, la de arriba estaria verde con un puente que
    // rechazara todo, que era justo el estado anterior.
    void unDeleteSinWhereSiBorraFueraDeProduccion() {
        if (m_proceso.isEmpty()) QSKIP("no esta lemon-sql.exe");
        prepararLaBase();
        QCOMPARE(cuantasFilasHay(), 3);

        const QJsonObject r =
            pedir(QStringLiteral("query"), QStringLiteral("DELETE FROM clientes"),
                  QString(), /*escribible=*/true, /*produccion=*/false,
                  QString());

        QVERIFY2(!r.value(QStringLiteral("failed")).toBool(),
                 qPrintable(QJsonDocument(r).toJson(QJsonDocument::Compact)));
        QCOMPARE(cuantasFilasHay(), 0);
    }

    void conWhereSiBorra() {
        if (m_proceso.isEmpty()) QSKIP("no esta lemon-sql.exe");
        prepararLaBase();
        QCOMPARE(cuantasFilasHay(), 3);

        const QJsonObject r = pedir(
            QStringLiteral("query"),
            QStringLiteral("DELETE FROM clientes WHERE id = 1"), QString(),
            /*escribible=*/true, /*produccion=*/false, QStringLiteral("prueba"));

        QVERIFY2(!r.value(QStringLiteral("failed")).toBool(),
                 qPrintable(QJsonDocument(r).toJson(QJsonDocument::Compact)));
        QCOMPARE(cuantasFilasHay(), 2);
    }

    // Y una conexión de solo lectura no escribe, aunque la sentencia sea
    // impecable.
    void deSoloLecturaNoEscribe() {
        if (m_proceso.isEmpty()) QSKIP("no esta lemon-sql.exe");
        prepararLaBase();

        const QJsonObject r = pedir(
            QStringLiteral("query"),
            QStringLiteral("DELETE FROM clientes WHERE id = 1"), QString(),
            /*escribible=*/false);
        QVERIFY(r.value(QStringLiteral("failed")).toBool());
        QCOMPARE(cuantasFilasHay(), 3);
    }

private:
    // ── cada prueba, su propio archivo ────────────────────────
    //
    // Antes todas compartían `prueba.db`, y borrarlo entre una y otra **no
    // bastaba**: el puente de SQL vive todo el rato y tiene el archivo abierto,
    // así que en Windows el borrado no siempre se hace. Con eso, una prueba que
    // vacía la tabla dejaba a la siguiente contando filas que ya no estaban, y
    // fallaba una de cada tres veces **según el orden en que corrieran**.
    //
    // Una prueba que falla una de cada tres no protege: enseña a volver a
    // lanzarla en vez de a mirar.
    void prepararLaBase() {
        static int cuantas = 0;
        m_base = QDir(m_dir.path())
                     .filePath(QStringLiteral("prueba-%1.db").arg(++cuantas));
        QFile::remove(m_base);
        QSqlDatabase db =
            QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                      QStringLiteral("preparando"));
        db.setDatabaseName(m_base);
        QVERIFY(db.open());
        QSqlQuery q(db);
        QVERIFY(q.exec(QStringLiteral(
            "CREATE TABLE clientes (id INTEGER PRIMARY KEY, nombre TEXT, "
            "activo INTEGER)")));
        for (int n = 1; n <= 3; ++n)
            QVERIFY(q.exec(QStringLiteral("INSERT INTO clientes VALUES (%1, 'c%1', 1)")
                               .arg(n)));
        db.close();
        db = QSqlDatabase();
        QSqlDatabase::removeDatabase(QStringLiteral("preparando"));
    }

    int cuantasFilasHay() {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                                    QStringLiteral("contando"));
        db.setDatabaseName(m_base);
        if (!db.open()) return -1;
        QSqlQuery q(db);
        int cuantas = -1;
        if (q.exec(QStringLiteral("SELECT COUNT(*) FROM clientes")) && q.next())
            cuantas = q.value(0).toInt();
        db.close();
        db = QSqlDatabase();
        QSqlDatabase::removeDatabase(QStringLiteral("contando"));
        return cuantas;
    }

    QJsonObject pedir(const QString& que, const QString& sentencia,
                      const QString& tabla, bool escribible = false,
                      bool produccion = false, const QString& confirmado = QString(),
                      int tope = 200) {
        Conexion c;
        c.nombre = QStringLiteral("prueba");
        c.motor = QStringLiteral("sqlite");
        c.base = m_base;
        c.escribible = escribible;
        c.esProduccion = produccion;

        QJsonObject orden;
        orden.insert(QStringLiteral("do"), que);
        orden.insert(QStringLiteral("conn"), c.aJson());
        if (!sentencia.isEmpty()) orden.insert(QStringLiteral("sql"), sentencia);
        if (!tabla.isEmpty()) orden.insert(QStringLiteral("table"), tabla);
        if (!confirmado.isEmpty()) orden.insert(QStringLiteral("confirm"), confirmado);
        orden.insert(QStringLiteral("limit"), tope);

        QProcess p;
        p.start(m_proceso, {});
        if (!p.waitForStarted(10000)) return {};
        p.write(QJsonDocument(orden).toJson(QJsonDocument::Compact) + "\n");
        // ── y **no se cierra la entrada** ────────────────────────────────
        //
        // Aquí había un `closeWriteChannel()`, y era la causa de que esta
        // prueba fallara de vez en cuando con «esperaba 2 y había 0».
        //
        // Para `lemon-sql`, la entrada cerrada significa **«quien me lanzó se
        // fue»**, y entonces corta lo que esté haciendo: no tiene sentido
        // seguir ocupando un servidor para nadie. Es una decisión correcta y
        // está escrita en su protocolo.
        //
        // Lo que pasaba es que el cierre y el final de la consulta corrían una
        // carrera. Con SQLite y dos filas, la consulta tarda 4 ms: a veces
        // ganaba ella y a veces el cierre, y cuando ganaba el cierre la
        // respuesta volvía con `cancelled`.
        //
        // El puente de verdad —`PuenteSql::hablar`— **no cierra la entrada**:
        // la deja abierta hasta que el proceso se va solo, que es lo que hace
        // al contestar. Esta prueba estaba modelando un cliente que no existe.
        if (!p.waitForFinished(20000)) {
            p.kill();
            return {};
        }

        QJsonObject ultimo;
        for (const QByteArray& l : p.readAllStandardOutput().split('\n')) {
            if (l.trimmed().isEmpty()) continue;
            const QJsonObject o = QJsonDocument::fromJson(l).object();
            if (o.contains(QStringLiteral("ready"))) continue;
            ultimo = o;
        }
        return ultimo;
    }

    QTemporaryDir m_dir;
    QString m_base;
    QString m_proceso;
};

LEMON_PRUEBA(PruebaSql);

#include "tst_sql.moc"
