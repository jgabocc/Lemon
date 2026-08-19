// Reconocer el progreso que las herramientas de consola dibujan con texto.
//
// Lo que importa aquí son dos cosas y en este orden: que las líneas de
// progreso de verdad se reconozcan, y que una línea normal no se confunda
// nunca con una barra. Esconder salida que el usuario necesita leer es peor
// que no dibujar una barra.
#include <QtTest>

#include "lemon/ProgresoDeTexto.h"
#include "prueba.h"

using namespace lemon;

class PruebaProgreso : public QObject {
    Q_OBJECT

private slots:
    void laHerramientaSaleDelComando();

    void curl();
    void git();
    void winget();
    void pip();
    void npm();
    void robocopy();

    void laSalidaNormalNoSeConfunde();
    void loQueNoSeSabeSeDejaEnBlanco();
};

void PruebaProgreso::laHerramientaSaleDelComando() {
    QCOMPARE(herramientaDe(QStringLiteral("curl -L https://x/y")), QStringLiteral("curl"));
    QCOMPARE(herramientaDe(QStringLiteral("curl.exe -o a.zip")), QStringLiteral("curl"));
    QCOMPARE(herramientaDe(QStringLiteral("\"C:\\bin\\curl.exe\" -s")),
             QStringLiteral("curl"));
    QCOMPARE(herramientaDe(QStringLiteral("git clone https://x/y")), QStringLiteral("git"));
    QCOMPARE(herramientaDe(QStringLiteral("  winget install vlc  ")),
             QStringLiteral("winget"));
    QCOMPARE(herramientaDe(QStringLiteral("Get-Date | Format-Table")),
             QStringLiteral("get-date"));
    QCOMPARE(herramientaDe(QString()), QString());
}

void PruebaProgreso::curl() {
    const ProgresoLeido r = leerProgreso(
        QStringLiteral("100  1024M  100  1024M    0     0  10.2M      0  0:01:40  "
                       "0:01:40 --:--:-- 10.5M"),
        QStringLiteral("curl"));
    QVERIFY(r);
    QCOMPARE(r.actividad, QStringLiteral("Descargando"));
    QCOMPARE(r.porcentaje, 100);

    // A media descarga, con lo que falta contado en la última columna.
    const ProgresoLeido medio = leerProgreso(
        QStringLiteral(" 45  1024M   45   462M    0     0  10.2M      0  0:01:40  "
                       "0:00:45  0:00:55 10.5M"),
        QStringLiteral("curl"));
    QVERIFY(medio);
    QCOMPARE(medio.porcentaje, 45);
    QCOMPARE(medio.segundos, 55);

    // Al principio curl no sabe cuánto falta y pone guiones.
    const ProgresoLeido empezando = leerProgreso(
        QStringLiteral("  0  1024M    0  2048k    0     0  1024k      0  0:01:40 "
                       "--:--:--  0:01:39 1030k"),
        QStringLiteral("curl"));
    QVERIFY(empezando);
    QCOMPARE(empezando.porcentaje, 0);
    QCOMPARE(empezando.segundos, 99);
}

void PruebaProgreso::git() {
    const ProgresoLeido r = leerProgreso(
        QStringLiteral("Receiving objects:  45% (450/1000), 1.20 MiB | 500.00 KiB/s"),
        QStringLiteral("git"));
    QVERIFY(r);
    QCOMPARE(r.actividad, QStringLiteral("Receiving objects"));
    QCOMPARE(r.porcentaje, 45);
    QCOMPARE(r.estado, QStringLiteral("450/1000"));

    const ProgresoLeido deltas =
        leerProgreso(QStringLiteral("Resolving deltas: 100% (120/120), done."),
                     QStringLiteral("git"));
    QVERIFY(deltas);
    QCOMPARE(deltas.actividad, QStringLiteral("Resolving deltas"));
    QCOMPARE(deltas.porcentaje, 100);
}

void PruebaProgreso::winget() {
    const ProgresoLeido barra = leerProgreso(
        QString::fromUtf8("  ██████████████████████████████  100%"),
        QStringLiteral("winget"));
    QVERIFY(barra);
    QCOMPARE(barra.porcentaje, 100);

    const ProgresoLeido tamano = leerProgreso(
        QString::fromUtf8("  ▒▒▒▒▒▒▒▒▒▒▒▒▒  12,5 MB / 100 MB"),
        QStringLiteral("winget"));
    QVERIFY(tamano);
    QCOMPARE(tamano.actividad, QStringLiteral("Descargando"));
    QCOMPARE(tamano.porcentaje, 13);
    QCOMPARE(tamano.estado, QStringLiteral("12,5 MB de 100 MB"));

    // Con unidades distintas no se inventa un porcentaje.
    const ProgresoLeido mezclado = leerProgreso(
        QString::fromUtf8("  ▒▒▒▒▒  512 KB / 100 MB"), QStringLiteral("winget"));
    QVERIFY(mezclado);
    QCOMPARE(mezclado.porcentaje, -1);
}

void PruebaProgreso::pip() {
    const ProgresoLeido r = leerProgreso(
        QString::fromUtf8("   ━━━━━━━━━━━━━━━━╸                        45%"),
        QStringLiteral("pip"));
    QVERIFY(r);
    QCOMPARE(r.porcentaje, 45);
    QCOMPARE(r.actividad, QStringLiteral("Ejecutando pip"));
}

void PruebaProgreso::npm() {
    const ProgresoLeido r = leerProgreso(QStringLiteral("[==========>          ] 45%"),
                                         QStringLiteral("npm"));
    QVERIFY(r);
    QCOMPARE(r.porcentaje, 45);
}

void PruebaProgreso::robocopy() {
    const ProgresoLeido r =
        leerProgreso(QStringLiteral("  12.5%"), QStringLiteral("robocopy"));
    QVERIFY(r);
    QCOMPARE(r.actividad, QStringLiteral("Copiando"));
    QCOMPARE(r.porcentaje, 13);

    const ProgresoLeido entero =
        leerProgreso(QStringLiteral("100%"), QStringLiteral("robocopy"));
    QVERIFY(entero);
    QCOMPARE(entero.porcentaje, 100);
}

void PruebaProgreso::laSalidaNormalNoSeConfunde() {
    // Esto es lo que de verdad importa: nada de esto puede desaparecer detrás
    // de una barra.
    const QStringList normales = {
        QStringLiteral("Status   Name         DisplayName"),
        QStringLiteral("Running  MSSQLSERVER  SQL Server (MSSQLSERVER)"),
        QStringLiteral("d----  18/08/2026 08:11          Documents"),
        QStringLiteral("El 45% de los usuarios prefiere el tema oscuro"),
        QStringLiteral("C:\\Users\\gabriel"),
        QStringLiteral("Total: 1024"),
        QStringLiteral("100 archivos copiados"),
        QStringLiteral("-----------------------------"),
        QStringLiteral("=============================="),
        QStringLiteral("martes, 18 de agosto de 2026 10:42:07"),
        QStringLiteral("2026-08-18 10:42:07 INFO  arranque completado"),
        QString(),
        QStringLiteral("   "),
    };
    for (const QString& linea : normales)
        QVERIFY2(!leerProgreso(linea, QStringLiteral("git")),
                 qPrintable(QStringLiteral("se confundio con progreso: %1").arg(linea)));

    // Y una línea larguísima tampoco: eso es salida, no una barra.
    QVERIFY(!leerProgreso(QString(500, QLatin1Char('=')) + QStringLiteral(" 50%")));
}

void PruebaProgreso::loQueNoSeSabeSeDejaEnBlanco() {
    // Sin herramienta conocida y sin porcentaje, no hay barra que dibujar.
    QVERIFY(!leerProgreso(QStringLiteral("Descargando el paquete…")));

    // Una barra sin porcentaje tampoco se acepta a medias: o se sabe cuánto
    // lleva, o se enseña la línea tal cual.
    QVERIFY(!leerProgreso(QString::fromUtf8("⸨░░░░░░░░░░⸩ ⠋ fetchMetadata"),
                          QStringLiteral("npm")));
}

LEMON_PRUEBA(PruebaProgreso);

#include "tst_progreso.moc"
