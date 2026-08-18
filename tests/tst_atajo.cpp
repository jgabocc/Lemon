// El atajo global: la version de mentira cubre la logica; en Windows se
// comprueba ademas que el sistema acepta y suelta la combinacion de verdad.
#include <QtTest>

#include "lemon/plataforma/AtajoGlobal.h"
#include "prueba.h"

using namespace lemon;

class PruebaAtajo : public QObject {
    Q_OBJECT

private slots:
    void registraYLibera();
    void avisaSiYaEstaTomado();
    void rechazaCombinacionesImposibles();
    void disparaLaSenal();
    void losAvisosNoTienenJerga();
#ifdef Q_OS_WIN
    void elSistemaAceptaElAtajo();
#endif
};

void PruebaAtajo::registraYLibera() {
    AtajoGlobalFalso a;
    QVERIFY(a.atajoActual().isEmpty());

    QVERIFY(a.registrar(QStringLiteral("Alt+Space")) == AtajoGlobal::Resultado::Registrado);
    QCOMPARE(a.atajoActual(), QStringLiteral("Alt+Space"));

    // Registrar otro suelta el anterior: nunca quedan dos puestos.
    QVERIFY(a.registrar(QStringLiteral("Ctrl+Shift+Space"))
            == AtajoGlobal::Resultado::Registrado);
    QCOMPARE(a.atajoActual(), QStringLiteral("Ctrl+Shift+Space"));

    a.liberar();
    QVERIFY(a.atajoActual().isEmpty());
}

void PruebaAtajo::avisaSiYaEstaTomado() {
    AtajoGlobalFalso a;
    a.marcarComoTomado(QStringLiteral("Alt+Space"));

    QVERIFY(a.registrar(QStringLiteral("Alt+Space")) == AtajoGlobal::Resultado::YaTomado);
    // Si falla no queda ninguno puesto, ni siquiera el de antes.
    QVERIFY(a.atajoActual().isEmpty());

    QVERIFY(a.registrar(QStringLiteral("Ctrl+Alt+L")) == AtajoGlobal::Resultado::Registrado);
}

void PruebaAtajo::rechazaCombinacionesImposibles() {
    AtajoGlobalFalso a;
    QVERIFY(a.registrar(QString()) == AtajoGlobal::Resultado::Invalido);
    QVERIFY(a.registrar(QStringLiteral("   ")) == AtajoGlobal::Resultado::Invalido);
    QVERIFY(a.atajoActual().isEmpty());
}

void PruebaAtajo::disparaLaSenal() {
    AtajoGlobalFalso a;
    QSignalSpy espia(&a, &AtajoGlobal::activado);

    // Sin nada registrado no se dispara nada.
    a.disparar();
    QCOMPARE(espia.count(), 0);

    a.registrar(QStringLiteral("Alt+Space"));
    a.disparar();
    a.disparar();
    QCOMPARE(espia.count(), 2);

    a.liberar();
    a.disparar();
    QCOMPARE(espia.count(), 2);
}

void PruebaAtajo::losAvisosNoTienenJerga() {
    // El usuario final nunca lee el nombre de una tecnologia.
    const QStringList prohibidas = {QStringLiteral("RegisterHotKey"), QStringLiteral("HWND"),
                                    QStringLiteral("Qt"), QStringLiteral("API"),
                                    QStringLiteral("error"), QStringLiteral("hotkey")};
    for (AtajoGlobal::Resultado r :
         {AtajoGlobal::Resultado::Registrado, AtajoGlobal::Resultado::YaTomado,
          AtajoGlobal::Resultado::Invalido, AtajoGlobal::Resultado::NoDisponible}) {
        const QString texto = AtajoGlobal::explicar(r, QStringLiteral("Alt+Espacio"));
        QVERIFY(!texto.isEmpty());
        for (const QString& mala : prohibidas)
            QVERIFY2(!texto.contains(mala, Qt::CaseInsensitive),
                     qPrintable(QStringLiteral("aparece jerga en: ") + texto));
    }
}

#ifdef Q_OS_WIN
void PruebaAtajo::elSistemaAceptaElAtajo() {
    auto a = crearAtajoGlobal();
    QVERIFY(a != nullptr);

    // Una combinacion que nadie usa, para no pelearse con el escritorio real.
    const QString raro = QStringLiteral("Ctrl+Alt+Shift+F9");
    const AtajoGlobal::Resultado r = a->registrar(raro);
    QVERIFY2(r == AtajoGlobal::Resultado::Registrado
                 || r == AtajoGlobal::Resultado::YaTomado,
             "el sistema devolvio algo que no era ni aceptado ni ocupado");

    if (r == AtajoGlobal::Resultado::Registrado) {
        QCOMPARE(a->atajoActual(), raro);

        // Un segundo registro del mismo atajo, desde otra ventana, choca.
        auto b = crearAtajoGlobal();
        QVERIFY(b->registrar(raro) == AtajoGlobal::Resultado::YaTomado);

        a->liberar();
        QVERIFY(a->atajoActual().isEmpty());
        // Ya libre, otro puede tomarlo.
        QVERIFY(b->registrar(raro) == AtajoGlobal::Resultado::Registrado);
        b->liberar();
    }

    // Una tecla que Windows no sabe registrar se rechaza sin tocar el sistema.
    QVERIFY(a->registrar(QStringLiteral("Alt+")) == AtajoGlobal::Resultado::Invalido);
}
#endif

LEMON_PRUEBA(PruebaAtajo);

#include "tst_atajo.moc"
