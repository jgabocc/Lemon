// `lemon db` — la otra mitad de la fase G: la que funciona **sin ventana**.
//
// La pregunta de siempre: *¿esta prueba fallaría si la función no funcionara?*
//
// Lo que se comprueba aquí no es que un `SELECT` traiga filas —eso ya lo mira
// `PruebaSql` contra el proceso— sino lo que rodea a la consulta y es donde se
// pierden las cosas:
//
// - que las órdenes van **sin ventana ninguna**, que es donde más valen;
// - que la contraseña sale de la cadena de conexión y **no vuelve a entrar**;
// - que el permiso `db` sin lista de conexiones no entra en ninguna;
// - que al registro va lo que se preguntó y **jamás lo que contestó**;
// - que cortar corta.
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

#include "EsquemaGuardado.h"
#include "OrdenesDeBase.h"
#include "Permisos.h"
#include "PuenteSql.h"
#include "lemon/Conexiones.h"
#include "lemon/Credenciales.h"
#include "lemon/RegistroDeAcciones.h"
#include "prueba.h"

using namespace lemon;

class PruebaBase : public QObject {
    Q_OBJECT

private slots:
    void init() {
        m_anterior = qgetenv("LEMON_DATA_DIR");
        QVERIFY(m_dir.isValid());
        const QString sub = m_dir.filePath(
            QStringLiteral("d%1").arg(QDateTime::currentMSecsSinceEpoch()));
        QVERIFY(QDir().mkpath(sub));
        qputenv("LEMON_DATA_DIR", sub.toLocal8Bit());
        m_base = QDir(sub).filePath(QStringLiteral("ventas.db"));
    }
    void cleanup() { qputenv("LEMON_DATA_DIR", m_anterior); }

    // ── la cadena de conexión ───────────────────────────────────────────

    void seEntiendeLaFormaDeDireccion() {
        QString clave;
        const Conexion c = Conexiones::desdeCadena(
            QStringLiteral("postgres://ana:s3creta@servidor:5432/ventas"), &clave);

        QCOMPARE(c.motor, QStringLiteral("postgres"));
        QCOMPARE(c.servidor, QStringLiteral("servidor:5432"));
        QCOMPARE(c.base, QStringLiteral("ventas"));
        QCOMPARE(c.usuario, QStringLiteral("ana"));
        // **Y la contraseña sale fuera, no dentro.**
        QCOMPARE(clave, QStringLiteral("s3creta"));

        // Ni rastro de ella en lo que se va a guardar. Se mira el JSON entero,
        // que es exactamente lo que acaba escrito en la configuración: mirar
        // campo a campo dejaría pasar el día que alguien añada uno.
        const QString comoSeGuarda = QString::fromUtf8(
            QJsonDocument(c.aJson()).toJson(QJsonDocument::Compact));
        QVERIFY2(!comoSeGuarda.contains(QStringLiteral("s3creta")),
                 qPrintable(comoSeGuarda));
    }

    // Una arroba dentro de la contraseña no parte la cadena por el sitio
    // equivocado: se busca por la derecha porque un anfitrión no lleva arrobas.
    void unaArrobaEnLaClaveNoRompeNada() {
        QString clave;
        const Conexion c = Conexiones::desdeCadena(
            QStringLiteral("mysql://ana:co@rre@servidor/base"), &clave);
        QCOMPARE(c.usuario, QStringLiteral("ana"));
        QCOMPARE(clave, QStringLiteral("co@rre"));
        QCOMPARE(c.servidor, QStringLiteral("servidor"));
    }

    // SQLite no tiene servidor: lo que va detrás es la ruta de un archivo, y
    // partirla por la primera barra la dejaría en nada.
    void unaRutaDeSqliteNoSeParte() {
        QString clave;
        const Conexion c = Conexiones::desdeCadena(
            QStringLiteral("sqlite:///D:/datos/tuyo.db"), &clave);
        QCOMPARE(c.motor, QStringLiteral("sqlite"));
        QCOMPARE(c.base, QStringLiteral("D:/datos/tuyo.db"));
        QVERIFY(c.servidor.isEmpty());
    }

    // ── las órdenes, sin ventana ────────────────────────────────────────

    void seGuardaSeVeYSeQuita() {
        QCOMPARE(pedir({QStringLiteral("list")}).datos.toArray().size(), 0);

        const Respuesta puesta = pedir(
            {QStringLiteral("add"), QStringLiteral("ventas"), cadenaDeLaBase()});
        QVERIFY2(puesta.bien(), qPrintable(puesta.texto));

        // La primera que se guarda es la de siempre: nadie quiere escribir un
        // nombre cuando solo hay una.
        QCOMPARE(Conexiones::laPorDefecto().nombre, QStringLiteral("ventas"));

        const QJsonArray hay = pedir({QStringLiteral("list")}).datos.toArray();
        QCOMPARE(hay.size(), 1);
        // **De fábrica, de solo lectura.** Un `UPDATE` disparado desde una barra
        // que entrena a pulsar Enter sin mirar es peor que cualquier `DELETE`.
        QCOMPARE(hay.first().toObject().value(QStringLiteral("writable")).toBool(),
                 false);
        QCOMPARE(hay.first().toObject().value(QStringLiteral("production")).toBool(),
                 false);

        QVERIFY(pedir({QStringLiteral("rm"), QStringLiteral("ventas")}).bien());
        QCOMPARE(pedir({QStringLiteral("list")}).datos.toArray().size(), 0);
    }

    void unaConexionQueNoEstaLoDice() {
        const Respuesta r =
            pedir({QStringLiteral("query"), QStringLiteral("noexiste"),
                   QStringLiteral("SELECT 1")});
        QCOMPARE(r.codigo, salida::noEsta);
        QVERIFY2(r.texto.contains(QStringLiteral("noexiste")), qPrintable(r.texto));
    }

    void unSelectContraLaDePorDefecto() {
        if (!hayProceso()) QSKIP("no esta lemon-sql.exe");
        prepararLaBase();
        QVERIFY(pedir({QStringLiteral("add"), QStringLiteral("ventas"),
                       cadenaDeLaBase()})
                    .bien());

        // Sin nombre: la de por defecto. Es lo que hace útil escribir
        // `lemon db query "SELECT …"` sin más.
        const Respuesta r = pedir({QStringLiteral("query"),
                                   QStringLiteral("SELECT id FROM clientes")});
        QVERIFY2(r.bien(), qPrintable(r.texto));
        QCOMPARE(r.datos.toObject().value(QStringLiteral("rows")).toArray().size(), 3);
    }

    // ── el registro: lo que se preguntó, nunca lo que contestó ──────────
    //
    // **Este es de los que valen la fase.** En un `WHERE cedula = '1098765'` el
    // dato del cliente está en la sentencia, no solo en la respuesta: si la
    // sentencia se apuntara tal cual, el registro de auditoría sería el sitio
    // donde acaban escritas las cédulas de todo el mundo.
    void enElRegistroNoQuedaNiUnDato() {
        if (!hayProceso()) QSKIP("no esta lemon-sql.exe");
        prepararLaBase();
        QVERIFY(pedir({QStringLiteral("add"), QStringLiteral("ventas"),
                       cadenaDeLaBase()})
                    .bien());

        RegistroDeAcciones& registro = RegistroDeAcciones::elDelProceso();
        registro.establecerEncendido(true);

        const Respuesta r =
            pedir({QStringLiteral("query"), QStringLiteral("ventas"),
                   QStringLiteral("SELECT nombre FROM clientes "
                                  "WHERE cedula = '1098765' -- la de Ana")});
        QVERIFY2(r.bien(), qPrintable(r.texto));
        // El canario: la consulta **encontró** a Ana. Sin esto, una consulta que
        // no devolviera nada dejaría verde todo lo de abajo.
        QCOMPARE(r.datos.toObject().value(QStringLiteral("rows")).toArray().size(), 1);

        const QString apuntado = loQueDiceElRegistro();
        QVERIFY2(apuntado.contains(QStringLiteral("query")), qPrintable(apuntado));
        QVERIFY2(apuntado.contains(QStringLiteral("ventas")), qPrintable(apuntado));
        // Y ni la cédula, ni el nombre que devolvió, ni el comentario.
        QVERIFY2(!apuntado.contains(QStringLiteral("1098765")), qPrintable(apuntado));
        QVERIFY2(!apuntado.contains(QStringLiteral("Ana")), qPrintable(apuntado));
    }

    // ── el esquema guardado ─────────────────────────────────
    //
    // **La pregunta que trae a alguien a esta fase.** «Dónde está `cedula`» se
    // hace todos los días y hoy no tiene respuesta rápida.
    void dondeEstaCedula() {
        if (!hayProceso()) QSKIP("no esta lemon-sql.exe");
        prepararLaBase();
        QVERIFY(pedir({QStringLiteral("add"), QStringLiteral("ventas"),
                       cadenaDeLaBase()})
                    .bien());

        // El canario: sin el esquema guardado no hay nada que buscar.
        QVERIFY(EsquemaGuardado::buscar(QStringLiteral("cedula")).isEmpty());

        const Respuesta r = pedir({QStringLiteral("refresh"),
                                   QStringLiteral("ventas")});
        QVERIFY2(r.bien(), qPrintable(r.texto));

        const QVector<EsquemaGuardado::Tabla> hay =
            EsquemaGuardado::buscar(QStringLiteral("cedula"));
        QVERIFY2(!hay.isEmpty(),
                 qPrintable(QStringLiteral("no encontro nada en %1")
                                .arg(EsquemaGuardado::rutaDelArchivo())));
        QCOMPARE(hay.first().nombre, QStringLiteral("clientes"));
        QCOMPARE(hay.first().conexion, QStringLiteral("ventas"));
        // Y dice **por qué** sale: sin eso, una tabla que no se llama como lo
        // escrito aparece sin explicacion y es ruido.
        QCOMPARE(EsquemaGuardado::columnasQueCasan(hay.first(),
                                                   QStringLiteral("cedula")),
                 QStringList{QStringLiteral("cedula")});

        // Por su nombre tambien.
        QVERIFY(!EsquemaGuardado::buscar(QStringLiteral("client")).isEmpty());
    }

    // **Ni una fila guardada.** Que exista una tabla `clientes` con una columna
    // `cedula` no es un dato de nadie; el nombre de un cliente si lo es.
    void enElEsquemaGuardadoNoHayNiUnDato() {
        if (!hayProceso()) QSKIP("no esta lemon-sql.exe");
        prepararLaBase();
        QVERIFY(pedir({QStringLiteral("add"), QStringLiteral("ventas"),
                       cadenaDeLaBase()})
                    .bien());
        QVERIFY(pedir({QStringLiteral("refresh"), QStringLiteral("ventas")}).bien());

        QFile f(EsquemaGuardado::rutaDelArchivo());
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString dentro = QString::fromUtf8(f.readAll());

        QVERIFY2(dentro.contains(QStringLiteral("clientes")), qPrintable(dentro));
        QVERIFY2(dentro.contains(QStringLiteral("cedula")), qPrintable(dentro));
        // Y nada de lo que hay en las filas.
        QVERIFY2(!dentro.contains(QStringLiteral("Ana")), qPrintable(dentro));
        QVERIFY2(!dentro.contains(QStringLiteral("1098765")), qPrintable(dentro));
    }

    // ── el permiso `db` ─────────────────────────────────────────────────

    void sinListaDeConexionesNoEntraEnNinguna() {
        const LoQuePide pide =
            loQuePideLaMacro(QStringLiteral("-- requires: db\nreturn 1"));
        QVERIFY(pide.permisos.contains(Permiso::Base));
        QVERIFY(pide.conexiones.isEmpty());
        // Un permiso de base sin decir a cuál sería un permiso para entrar en
        // todas, y en una de ellas están los clientes.
        QVERIFY(!pide.puedeConLaBase(QStringLiteral("ventas")));
    }

    void conListaEntraSoloEnLasSuyas() {
        const LoQuePide pide = loQuePideLaMacro(
            QStringLiteral("-- requires: read, db(ventas, almacen)\nreturn 1"));
        QVERIFY(pide.permisos.contains(Permiso::Base));
        QVERIFY(pide.permisos.contains(Permiso::Leer));
        QCOMPARE(pide.conexiones.size(), 2);

        QVERIFY(pide.puedeConLaBase(QStringLiteral("ventas")));
        QVERIFY(pide.puedeConLaBase(QStringLiteral("ALMACEN")));
        QVERIFY(!pide.puedeConLaBase(QStringLiteral("nomina")));
        // Y no por parecerse: una conexión no es un dominio, aquí no hay
        // subdominios que valgan.
        QVERIFY(!pide.puedeConLaBase(QStringLiteral("ventas-prod")));
        QVERIFY(!pide.puedeConLaBase(QString()));
    }

    // Las dos listas conviven en la misma línea sin comerse la una a la otra.
    void lasDosListasEnLaMismaLinea() {
        const LoQuePide pide = loQuePideLaMacro(QStringLiteral(
            "-- requires: net(ejemplo.com, otro.org), db(ventas)\nreturn 1"));
        QCOMPARE(pide.dominios.size(), 2);
        QCOMPARE(pide.conexiones.size(), 1);
        QVERIFY(pide.alcanzaA(QStringLiteral("api.ejemplo.com")));
        QVERIFY(pide.puedeConLaBase(QStringLiteral("ventas")));
        QVERIFY(!pide.puedeConLaBase(QStringLiteral("ejemplo.com")));
    }

    // ── cortar ──────────────────────────────────────────────────────────
    //
    // **Lo que se mide es que cortar acorta.** Una consulta que tarda de sobra
    // se corta a mitad y se comprueba que vuelve mucho antes de lo que habría
    // tardado sola, y que dice que se cortó en vez de contestar filas.
    //
    // Contra SQLite no hay servidor a quien matar —el archivo es local— así que
    // lo que esto prueba es el camino entero salvo la última llamada, que es
    // `pg_cancel_backend` y compañía. Eso pide un servidor de verdad y está
    // dicho en `PROGRESS.md`: no se da por probado lo que no se probó.
    void cortarUnaConsultaLargaLaCorta() {
        if (!hayProceso()) QSKIP("no esta lemon-sql.exe");
        prepararLaBase();

        // Una consulta que tarda de verdad, sin depender del reloj de nadie:
        // cuenta hasta veinte millones dentro del motor.
        const QString larga = QStringLiteral(
            "WITH RECURSIVE cuenta(n) AS (SELECT 1 UNION ALL SELECT n+1 FROM "
            "cuenta WHERE n < 20000000) SELECT count(*) FROM cuenta");

        QJsonObject que;
        que.insert(QStringLiteral("do"), QStringLiteral("query"));
        que.insert(QStringLiteral("conn"), laConexion(false).aJson());
        que.insert(QStringLiteral("sql"), larga);

        QElapsedTimer reloj;
        reloj.start();
        QJsonObject dice;
        QString porque;
        // Se corta en cuanto lleva medio segundo.
        const bool salioBien = PuenteSql::hablar(
            que, &dice, &porque, [&reloj] { return reloj.elapsed() > 500; }, 0);
        const qint64 conCorte = reloj.elapsed();

        QVERIFY2(!salioBien, qPrintable(QJsonDocument(dice).toJson(
                                 QJsonDocument::Compact)));
        QVERIFY2(!porque.isEmpty(), "cortar sin decir por que no sirve de nada");
        // Y vuelve pronto: no se queda esperando a que la consulta acabe sola.
        QVERIFY2(conCorte < 20000,
                 qPrintable(QStringLiteral("tardo %1 ms en volver").arg(conCorte)));

        m_msCortando = conCorte;
    }

    // El canario del anterior: **la misma consulta, sin cortar, tarda mucho
    // más**. Sin esto, un puente que devolviera «cortada» en el acto —o una
    // consulta que resultara ser instantánea— dejaría verde la prueba de arriba
    // sin haber cortado nada.
    void yElCanarioLoCaza() {
        if (!hayProceso()) QSKIP("no esta lemon-sql.exe");
        if (m_msCortando < 0) QSKIP("el de cortar no llego a correr");
        prepararLaBase();

        const QString larga = QStringLiteral(
            "WITH RECURSIVE cuenta(n) AS (SELECT 1 UNION ALL SELECT n+1 FROM "
            "cuenta WHERE n < 20000000) SELECT count(*) FROM cuenta");

        QJsonObject que;
        que.insert(QStringLiteral("do"), QStringLiteral("query"));
        que.insert(QStringLiteral("conn"), laConexion(false).aJson());
        que.insert(QStringLiteral("sql"), larga);

        QElapsedTimer reloj;
        reloj.start();
        QJsonObject dice;
        QString porque;
        PuenteSql::hablar(que, &dice, &porque, {}, 0);
        const qint64 sinCortar = reloj.elapsed();

        QVERIFY2(sinCortar > m_msCortando * 2,
                 qPrintable(QStringLiteral("sin cortar tardo %1 ms y cortando "
                                           "%2 ms: cortar no acorto nada")
                                .arg(sinCortar)
                                .arg(m_msCortando)));
    }

private:
    static bool hayProceso() { return PuenteSql::hayProceso(); }

    Respuesta pedir(const QStringList& argumentos,
                    const QHash<QString, QString>& opciones = {}) {
        Peticion p;
        p.nombre = QStringLiteral("db");
        p.argumentos = argumentos;
        p.opciones = opciones;
        return OrdenesDeBase::atender(p);
    }

    QString cadenaDeLaBase() const {
        return QStringLiteral("sqlite:///") + QDir::fromNativeSeparators(m_base);
    }

    Conexion laConexion(bool escribible) const {
        Conexion c;
        c.nombre = QStringLiteral("ventas");
        c.motor = QStringLiteral("sqlite");
        c.base = m_base;
        c.escribible = escribible;
        return c;
    }

    void prepararLaBase() {
        QFile::remove(m_base);
        {
            QSqlDatabase db = QSqlDatabase::addDatabase(
                QStringLiteral("QSQLITE"), QStringLiteral("preparando-db"));
            db.setDatabaseName(m_base);
            QVERIFY(db.open());
            QSqlQuery q(db);
            QVERIFY(q.exec(QStringLiteral(
                "CREATE TABLE clientes (id INTEGER PRIMARY KEY, nombre TEXT, "
                "cedula TEXT)")));
            QVERIFY(q.exec(QStringLiteral(
                "INSERT INTO clientes (nombre, cedula) VALUES "
                "('Ana','1098765'),('Beto','2087654'),('Caro','3076543')")));
            db.close();
        }
        QSqlDatabase::removeDatabase(QStringLiteral("preparando-db"));
    }

    QString loQueDiceElRegistro() const {
        QString todo;
        for (const QString& archivo : RegistroDeAcciones::elDelProceso().archivos()) {
            QFile f(archivo);
            if (f.open(QIODevice::ReadOnly)) todo += QString::fromUtf8(f.readAll());
        }
        return todo;
    }

    QTemporaryDir m_dir;
    QByteArray m_anterior;
    QString m_base;
    qint64 m_msCortando = -1;
};

LEMON_PRUEBA(PruebaBase);

#include "tst_db.moc"
