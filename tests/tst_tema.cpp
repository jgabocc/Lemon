// Los tokens de diseño no se aproximan: se comprueban uno a uno contra la
// sección 1 de la especificación y contra la maqueta.
#include <QtTest>

#include "lemon/Theme.h"
#include "prueba.h"

using namespace lemon;

class PruebaTema : public QObject {
    Q_OBJECT

private slots:
    void paletaOscura();
    void paletaClara();
    void modoAutomaticoSigueAlSistema();
    void nombresDeModo();
    void medidasEncajan();
    void curvasCoincidenConLaMaqueta();
    void movimientoReducidoAnulaTransiciones();
};

void PruebaTema::paletaOscura() {
    const Tema t = Tema::oscuro();
    QVERIFY(t.esOscuro);

    QCOMPARE(t.corteza.name(), QStringLiteral("#23481a"));
    QCOMPARE(t.cascara.name(), QStringLiteral("#6fae2f"));
    QCOMPARE(t.brote.name(),   QStringLiteral("#a9dc4b"));
    QCOMPARE(t.pulpa.name(),   QStringLiteral("#f5d64e"));
    QCOMPARE(t.miel.name(),    QStringLiteral("#d9a62b"));
    QCOMPARE(t.ps.name(),      QStringLiteral("#4e9be8"));
    QCOMPARE(t.peligro.name(), QStringLiteral("#e2603f"));

    QCOMPARE(t.texto.name(),      QStringLiteral("#ecf3df"));
    QCOMPARE(t.textoSuave.name(), QStringLiteral("#9cab8c"));
    QCOMPARE(t.textoTenue.name(), QStringLiteral("#6b7a5f"));
    QCOMPARE(t.solido.name(),     QStringLiteral("#0d130c"));

    // panel rgba(13,19,12,.88)
    QCOMPARE(t.panel.red(), 13);
    QCOMPARE(t.panel.green(), 19);
    QCOMPARE(t.panel.blue(), 12);
    QVERIFY(qAbs(t.panel.alphaF() - 0.88) < 0.005);

    // membrana rgba(236,243,223,.085) - filo rgba(169,220,75,.18)
    QVERIFY(qAbs(t.membrana.alphaF() - 0.085) < 0.005);
    QCOMPARE(t.filo.red(), 169);
    QVERIFY(qAbs(t.filo.alphaF() - 0.18) < 0.005);
    QVERIFY(qAbs(t.hover.alphaF() - 0.055) < 0.005);

    // sombra 0 34px 84px rgba(0,0,0,.72), 0 5px 18px rgba(0,0,0,.5)
    QCOMPARE(t.sombraLejana.desplazamientoY, 34);
    QCOMPARE(t.sombraLejana.desenfoque, 84);
    QVERIFY(qAbs(t.sombraLejana.color.alphaF() - 0.72) < 0.005);
    QCOMPARE(t.sombraCercana.desplazamientoY, 5);
    QCOMPARE(t.sombraCercana.desenfoque, 18);
}

void PruebaTema::paletaClara() {
    const Tema t = Tema::claro();
    QVERIFY(!t.esOscuro);

    // El tema claro oscurece los acentos para conservar el contraste.
    QCOMPARE(t.brote.name(), QStringLiteral("#4e8c24"));
    QCOMPARE(t.pulpa.name(), QStringLiteral("#c79a16"));
    QCOMPARE(t.miel.name(),  QStringLiteral("#a97c12"));
    QCOMPARE(t.ps.name(),    QStringLiteral("#1f6fbf"));

    QCOMPARE(t.texto.name(),      QStringLiteral("#16210f"));
    QCOMPARE(t.textoSuave.name(), QStringLiteral("#5c6a50"));
    QCOMPARE(t.textoTenue.name(), QStringLiteral("#8b9880"));
    QCOMPARE(t.solido.name(),     QStringLiteral("#fbfdf2"));

    QCOMPARE(t.panel.red(), 252);
    QVERIFY(qAbs(t.panel.alphaF() - 0.92) < 0.005);
    QVERIFY(qAbs(t.membrana.alphaF() - 0.10) < 0.005);
    QVERIFY(qAbs(t.filo.alphaF() - 0.35) < 0.005);

    QCOMPARE(t.sombraLejana.desplazamientoY, 30);
    QCOMPARE(t.sombraLejana.desenfoque, 70);

    // El texto del tema claro contrasta de verdad sobre su fondo solido.
    QVERIFY(qAbs(t.texto.lightnessF() - t.solido.lightnessF()) > 0.5);
}

void PruebaTema::modoAutomaticoSigueAlSistema() {
    const Tema claro = Tema::resolver(ModoTema::Automatico, /*sistemaEnClaro=*/true);
    QVERIFY(!claro.esOscuro);
    QCOMPARE(claro.solido.name(), Tema::claro().solido.name());
    // Aunque los colores sean los del tema claro, el modo elegido se recuerda.
    QVERIFY(claro.modo == ModoTema::Automatico);

    const Tema oscuro = Tema::resolver(ModoTema::Automatico, /*sistemaEnClaro=*/false);
    QVERIFY(oscuro.esOscuro);
    QVERIFY(oscuro.modo == ModoTema::Automatico);

    // Los modos fijos no cambian con el sistema.
    QVERIFY(Tema::resolver(ModoTema::Oscuro, true).esOscuro);
    QVERIFY(!Tema::resolver(ModoTema::Claro, false).esOscuro);
}

void PruebaTema::nombresDeModo() {
    for (ModoTema m : {ModoTema::Oscuro, ModoTema::Claro, ModoTema::Automatico}) {
        ModoTema vuelta = ModoTema::Oscuro;
        QVERIFY(modoDesdeNombre(nombreModo(m), &vuelta));
        QVERIFY(vuelta == m);
    }
    ModoTema m = ModoTema::Claro;
    QVERIFY(modoDesdeNombre(QStringLiteral("  DARK "), &m));
    QVERIFY(m == ModoTema::Oscuro);
    QVERIFY(modoDesdeNombre(QStringLiteral("claro"), &m));
    QVERIFY(m == ModoTema::Claro);
    QVERIFY(!modoDesdeNombre(QStringLiteral("morado"), &m));
    QVERIFY(!modoDesdeNombre(QString(), &m));
}

void PruebaTema::medidasEncajan() {
    using namespace medida;
    // La ventana es mas ancha y mas alta que la de la maqueta, por indicacion
    // expresa: con las medidas de alli el panel de detalles salia cortado.
    QCOMPARE(ventanaAncho, 980);
    QCOMPARE(ventanaAlto, 718);
    // El escenario, centrado en la ventana con los mismos 90 px a cada lado.
    QCOMPARE(escenarioAncho, 800);
    QCOMPARE(escenarioAncho, ventanaAncho - 2 * margenLateral);
    QCOMPARE(margenLateral, 90);

    // La barra empieza en x=72 y llega justa al borde derecho del escenario.
    QCOMPARE(barraX + barraAncho, escenarioAncho);
    QCOMPARE(barraSolape, 24);
    // La rodaja abierta tapa exactamente esos 24 px de la barra.
    QCOMPARE(rodajaAbiertaX + rodajaAbierta - barraX, barraSolape);

    // La rodaja en reposo queda centrada en el escenario.
    QCOMPARE(rodajaReposoX + rodajaReposo / 2, escenarioAncho / 2);

    // La barra, el hueco y el panel caben en el alto del escenario.
    QVERIFY(barraY + barraAltoMinimo + panelSeparacion + panelAlto <= escenarioAlto);

    QCOMPARE(rodajaReposo, 112);
    QCOMPARE(rodajaAbierta, 96);
    QCOMPARE(haloTamano, 196);
    QCOMPARE(panelAncho, 728);
    QCOMPARE(panelAlto, 420);
    QCOMPARE(detallesAncho, 268);
    // El panel y la barra miden lo mismo de ancho, como en la maqueta.
    QCOMPARE(panelAncho, barraAncho);
    // Y con el detalle desplegado sigue quedando sitio de sobra para la lista.
    QVERIFY(panelAncho - detallesAncho > 400);
    QCOMPARE(pieAlto, 31);
}

void PruebaTema::curvasCoincidenConLaMaqueta() {
    using namespace movimiento;
    QCOMPARE(rodajaMs, 500);
    QCOMPARE(barraMs, 450);
    QCOMPARE(panelMs, 420);
    QCOMPARE(panelRetardoMs, 60);
    QCOMPARE(contenidoRetardoMs, 160);
    QCOMPARE(respiracionMs, 5500);
    QCOMPARE(haloGiroMs, 15000);

    const QEasingCurve rodaja = curvaRodaja();
    QVERIFY(rodaja.type() == QEasingCurve::BezierSpline);
    QVERIFY(qAbs(rodaja.valueForProgress(0.0) - 0.0) < 0.001);
    QVERIFY(qAbs(rodaja.valueForProgress(1.0) - 1.0) < 0.001);
    // cubic-bezier(.2,1.05,.3,1) rebasa el 1 por el camino: por eso rebota.
    bool rebasa = false;
    for (int i = 1; i < 100; ++i)
        if (rodaja.valueForProgress(i / 100.0) > 1.0) rebasa = true;
    QVERIFY(rebasa);

    const QEasingCurve crecer = curvaCrecer();
    QVERIFY(qAbs(crecer.valueForProgress(0.0)) < 0.001);
    QVERIFY(qAbs(crecer.valueForProgress(1.0) - 1.0) < 0.001);
    // cubic-bezier(.16,1,.3,1) arranca muy rapido: a media curva va muy avanzada.
    QVERIFY(crecer.valueForProgress(0.5) > 0.85);
}

void PruebaTema::movimientoReducidoAnulaTransiciones() {
    using namespace movimiento;

    forzarMovimientoReducido(true);
    QVERIFY(movimientoReducido());
    QCOMPARE(duracion(rodajaMs), 0);
    QCOMPARE(duracion(barraMs), 0);

    forzarMovimientoReducido(false);
    QVERIFY(!movimientoReducido());
    QCOMPARE(duracion(rodajaMs), rodajaMs);

    forzarMovimientoReducido(std::nullopt);  // vuelve a mandar el sistema
}

LEMON_PRUEBA(PruebaTema);

#include "tst_tema.moc"
