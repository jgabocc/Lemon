// Guardar un flujo y volver a encontrarlo.
//
// ── por qué esto merece su propia prueba ────────────────────────────────────
//
// Lo guardado pasa por `Ajustes`, y `Ajustes` **solo conoce lo que está
// declarado**: una clave que nadie declaró no se guarda y no se lee, y las dos
// cosas en silencio. Guardar devuelve que no se pudo, leer devuelve vacío, y
// nada se rompe: simplemente no hay flujos, nunca.
//
// Costó una tarde. El editor decía «no se pudo guardar el flujo» —lo decía
// bien, y aun así nadie lo leía como lo que era— y escribir `&` no encontraba
// jamás nada, ni el que se acababa de escribir a mano en la configuración.
//
// Así que esto no comprueba una función: comprueba **que el sitio donde se
// guarda existe**, que es la clase de cosa que se da por hecha hasta el día que
// no está.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Saving a workflow and finding it again.
//
// What is stored goes through `Ajustes`, and `Ajustes` **only knows what has
// been declared**: a key nobody declared is not stored and not read, both
// silently. Saving returns false, reading returns empty, and nothing breaks:
// there simply are never any workflows.
//
// So this does not check a function: it checks **that the place things are
// stored in exists**, which is the kind of thing taken for granted until the day
// it is not.
#include <QDateTime>
#include <QDir>
#include <QTemporaryDir>
#include <QtTest>

#include "lemon/FlujosGuardados.h"
#include "prueba.h"

using namespace lemon;

class PruebaFlujosGuardados : public QObject {
    Q_OBJECT

private slots:
    void init() {
        // Su propia carpeta de datos: una prueba no puede ensuciar el Lemon de
        // quien la corre, y menos una que escribe en la configuración.
        if (m_suya.isEmpty()) m_anterior = qgetenv("LEMON_DATA_DIR");
        m_suya = m_carpeta.filePath(
            QStringLiteral("d%1").arg(QDateTime::currentMSecsSinceEpoch()));
        QDir().mkpath(m_suya);
        qputenv("LEMON_DATA_DIR", m_suya.toLocal8Bit());
    }

    void cleanupTestCase() {
        if (!m_suya.isEmpty()) qputenv("LEMON_DATA_DIR", m_anterior);
    }

    // ── se guarda y se vuelve a encontrar ────────────────────────────────
    void unFlujoGuardadoSeVuelveAEncontrar() {
        Flujo f;
        f.nombre = QStringLiteral("alta-cliente");

        PasoDelFlujo auth;
        auth.nombre = QStringLiteral("auth");
        auth.clase = ClaseDePaso::Peticion;
        auth.cual = QStringLiteral("login");
        f.pasos.append(auth);

        PasoDelFlujo alta;
        alta.nombre = QStringLiteral("alta");
        alta.clase = ClaseDePaso::Peticion;
        alta.cual = QStringLiteral("crear-cliente");
        alta.valores.insert(QStringLiteral("headers.Authorization"),
                            QStringLiteral("Bearer {{auth.token}}"));
        f.pasos.append(alta);

        QString porque;
        QVERIFY2(FlujosGuardados::poner(f, &porque), qPrintable(porque));

        // Y está: no «se guardó y devolvió que sí», sino que se lee de vuelta.
        QCOMPARE(FlujosGuardados::todos().size(), 1);

        const Flujo suyo = FlujosGuardados::porNombre(QStringLiteral("alta-cliente"));
        QCOMPARE(suyo.nombre, QStringLiteral("alta-cliente"));
        QCOMPARE(suyo.pasos.size(), 2);

        // Con sus llaves dentro, tal cual se escribieron: si se guardaran ya
        // sustituidas, el flujo solo valdría para la vez que se guardó.
        QCOMPARE(suyo.pasos.at(1).valores.value(QStringLiteral("headers.Authorization")),
                 QStringLiteral("Bearer {{auth.token}}"));

        // Y el orden se sigue deduciendo de lo leído, no de cómo se escribió.
        QCOMPARE(suyo.orden(),
                 QStringList({QStringLiteral("auth"), QStringLiteral("alta")}));
    }

    // ── guardar dos veces el mismo no lo duplica ─────────────────────────
    void guardarloOtraVezLoCambiaEnVezDeDuplicarlo() {
        Flujo f;
        f.nombre = QStringLiteral("uno");
        PasoDelFlujo p;
        p.nombre = QStringLiteral("paso");
        p.clase = ClaseDePaso::Macro;
        p.cual = QStringLiteral("m1");
        f.pasos.append(p);
        QVERIFY(FlujosGuardados::poner(f));

        f.pasos[0].cual = QStringLiteral("m2");
        QVERIFY(FlujosGuardados::poner(f));

        QCOMPARE(FlujosGuardados::todos().size(), 1);
        QCOMPARE(FlujosGuardados::porNombre(QStringLiteral("uno")).pasos.at(0).cual,
                 QStringLiteral("m2"));
    }

    // ── y lo que no vale no se guarda, **y dice por qué** ────────────────
    //
    // Es la regla de `Flujo`: se caza al guardar y no al correr, porque un error
    // que aparece a mitad de una vuelta ya ha hecho la mitad de las llamadas.
    void loQueNoValeNoSeGuardaYLoDice() {
        Flujo f;
        f.nombre = QStringLiteral("roto");
        PasoDelFlujo p;
        p.nombre = QStringLiteral("uno");
        p.clase = ClaseDePaso::Macro;
        p.cual = QStringLiteral("m1");
        p.valores.insert(QStringLiteral("x"), QStringLiteral("{{nohay.cosa}}"));
        f.pasos.append(p);

        QString porque;
        QVERIFY(!FlujosGuardados::poner(f, &porque));
        QVERIFY2(!porque.isEmpty(), "no se guardo y no dijo por que");
        QVERIFY(FlujosGuardados::todos().isEmpty());

        // Y uno sin nombre tampoco: sin nombre no se puede volver a llamar.
        Flujo sinNombre;
        sinNombre.pasos.append(p);
        QVERIFY(!FlujosGuardados::poner(sinNombre, &porque));
        QVERIFY(!porque.isEmpty());
    }

    void quitarloLoQuita() {
        Flujo f;
        f.nombre = QStringLiteral("fuera");
        PasoDelFlujo p;
        p.nombre = QStringLiteral("paso");
        p.clase = ClaseDePaso::Macro;
        p.cual = QStringLiteral("m1");
        f.pasos.append(p);
        QVERIFY(FlujosGuardados::poner(f));
        QVERIFY(FlujosGuardados::quitar(QStringLiteral("fuera")));
        QVERIFY(FlujosGuardados::todos().isEmpty());
    }

private:
    QTemporaryDir m_carpeta;
    QString m_suya;
    QByteArray m_anterior;
};

LEMON_PRUEBA(PruebaFlujosGuardados);

#include "tst_flujos_guardados.moc"
