// La propia herramienta de pruebas, probada.
//
// Una herramienta de pruebas que falla en silencio es peor que no tenerla:
// deja la suite en verde y a nadie mirando. Lo que se comprueba aquí es
// justamente que **no** pase de largo.
//
// Lo que necesita una ventana de verdad —los clics, las teclas, las capturas—
// se prueba con casos, en `pruebas/ui`, que es para lo que existe la
// herramienta. Aquí va lo que se puede probar sin abrir nada: leer un caso y
// entenderlo.
#include <QTemporaryDir>
#include <QtTest>

#include "GuionDePruebas.h"
#include "prueba.h"

using namespace lemon;

class PruebaGuion : public QObject {
    Q_OBJECT

private slots:
    void unCasoSeLeeYSeEntiende();
    void losVerbosDeSiempreEnEspanolSiguenValiendo();
    void unPasoSinValorTambienEsUnPaso();
    void lasBanderasNoSeCuelanEnElValor();
    void unCasoRotoDiceDondeEstaElError();
    void unCasoSinPasosNoEsUnCaso();
    void losCasosDeUnaCarpetaSalenEnOrden();
    void losSelectoresConBarraDentroNoSePartenPorLaMitad();
};

void PruebaGuion::unCasoSeLeeYSeEntiende() {
    QString porque;
    const Caso c = GuionDePruebas::leerTexto(QStringLiteral(R"(
# un comentario, que se salta
name: Ctrl+Enter abre el selector
steps:
  - key: Alt+Space
  - type: "notas.txt"
  - wait: list/row[name="notas.txt"]
  - click: list/row[name="notas.txt"]
  - key: Ctrl+Enter
  - assert: footer contains "opens"
)"),
                                             QStringLiteral("x.lemontest"), &porque);

    QVERIFY2(c.vale(), qPrintable(porque));
    QCOMPARE(c.nombre, QStringLiteral("Ctrl+Enter abre el selector"));
    QCOMPARE(c.pasos.size(), 6);

    QCOMPARE(c.pasos.at(0).verbo, QStringLiteral("key"));
    QCOMPARE(c.pasos.at(0).valor, QStringLiteral("Alt+Space"));
    // Las comillas son del formato, no del texto que se escribe.
    QCOMPARE(c.pasos.at(1).valor, QStringLiteral("notas.txt"));
    QCOMPARE(c.pasos.at(2).verbo, QStringLiteral("wait"));
    QCOMPARE(c.pasos.at(5).valor, QStringLiteral("footer contains \"opens\""));
}

// Lo mismo que en la consola: los nombres de siempre valen y van a seguir
// valiendo. Un caso escrito hace meses no se rompe.
void PruebaGuion::losVerbosDeSiempreEnEspanolSiguenValiendo() {
    QString porque;
    const Caso c = GuionDePruebas::leerTexto(QStringLiteral(R"(
nombre: En castellano
pasos:
  - tecla: Escape
  - escribir: "hola"
  - esperar: lista
  - clic: lista
  - comprobar: pie contiene "algo"
)"),
                                             QStringLiteral("x"), &porque);

    QVERIFY2(c.vale(), qPrintable(porque));
    QCOMPARE(c.nombre, QStringLiteral("En castellano"));
    QCOMPARE(c.pasos.at(0).verbo, QStringLiteral("key"));
    QCOMPARE(c.pasos.at(1).verbo, QStringLiteral("type"));
    QCOMPARE(c.pasos.at(2).verbo, QStringLiteral("wait"));
    QCOMPARE(c.pasos.at(3).verbo, QStringLiteral("click"));
    QCOMPARE(c.pasos.at(4).verbo, QStringLiteral("assert"));
}

void PruebaGuion::unPasoSinValorTambienEsUnPaso() {
    QString porque;
    const Caso c = GuionDePruebas::leerTexto(QStringLiteral(R"(
name: sin valor
steps:
  - state
  - open-with: windows
)"),
                                             QStringLiteral("x"), &porque);
    QVERIFY2(c.vale(), qPrintable(porque));
    QCOMPARE(c.pasos.size(), 2);
    QCOMPARE(c.pasos.at(0).verbo, QStringLiteral("state"));
    QVERIFY(c.pasos.at(0).valor.isEmpty());
    // Un verbo con guion en medio es un verbo.
    QCOMPARE(c.pasos.at(1).verbo, QStringLiteral("open-with"));
    QCOMPARE(c.pasos.at(1).valor, QStringLiteral("windows"));
}

void PruebaGuion::lasBanderasNoSeCuelanEnElValor() {
    QString porque;
    const Caso c = GuionDePruebas::leerTexto(QStringLiteral(R"(
name: banderas
steps:
  - click: list --double --ctrl
  - wait: details --timeout 250
)"),
                                             QStringLiteral("x"), &porque);
    QVERIFY2(c.vale(), qPrintable(porque));

    QCOMPARE(c.pasos.at(0).valor, QStringLiteral("list"));
    QVERIFY(c.pasos.at(0).doble);
    QVERIFY(c.pasos.at(0).conControl);
    QVERIFY(!c.pasos.at(0).conMayusculas);

    QCOMPARE(c.pasos.at(1).valor, QStringLiteral("details"));
    QCOMPARE(c.pasos.at(1).topeMs, 250);
}

// Un caso que no se entiende no se corre a medias: se dice en qué línea está el
// problema y no se ejecuta nada.
void PruebaGuion::unCasoRotoDiceDondeEstaElError() {
    QString porque;
    const Caso c = GuionDePruebas::leerTexto(QStringLiteral(R"(
name: roto
steps:
  - key: Escape
  esto no es nada
)"),
                                             QStringLiteral("roto.lemontest"), &porque);
    QVERIFY(!c.vale());
    QVERIFY2(porque.contains(QStringLiteral("roto.lemontest")), qPrintable(porque));
    QVERIFY2(porque.contains(QStringLiteral(":5")), qPrintable(porque));

    // Y un paso suelto sin su «steps:» delante tampoco cuela.
    QString otro;
    QVERIFY(!GuionDePruebas::leerTexto(QStringLiteral("- key: Escape\n"),
                                       QStringLiteral("x"), &otro)
                 .vale());
    QVERIFY(otro.contains(QStringLiteral("steps")));
}

void PruebaGuion::unCasoSinPasosNoEsUnCaso() {
    QString porque;
    QVERIFY(!GuionDePruebas::leerTexto(QStringLiteral("name: vacio\nsteps:\n"),
                                       QStringLiteral("x"), &porque)
                 .vale());
    QVERIFY(!porque.isEmpty());
}

void PruebaGuion::losCasosDeUnaCarpetaSalenEnOrden() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    // A propósito desordenados al crearlos: el orden lo pone la herramienta.
    for (const QString& nombre : {QStringLiteral("03-c.lemontest"),
                                  QStringLiteral("01-a.lemontest"),
                                  QStringLiteral("02-b.lemontest")}) {
        QFile f(QDir(dir.path()).filePath(nombre));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("name: x\nsteps:\n  - state\n");
        f.close();
    }
    // Y algo que no es un caso, que no tiene que salir.
    QFile otro(QDir(dir.path()).filePath(QStringLiteral("notas.md")));
    QVERIFY(otro.open(QIODevice::WriteOnly));
    otro.close();

    const QStringList casos = GuionDePruebas::casosEn(dir.path());
    QCOMPARE(casos.size(), 3);
    QVERIFY(casos.at(0).endsWith(QStringLiteral("01-a.lemontest")));
    QVERIFY(casos.at(1).endsWith(QStringLiteral("02-b.lemontest")));
    QVERIFY(casos.at(2).endsWith(QStringLiteral("03-c.lemontest")));

    // Un archivo suelto también vale.
    QCOMPARE(GuionDePruebas::casosEn(casos.first()).size(), 1);
    // Y algo que no existe no es ningún caso.
    QVERIFY(GuionDePruebas::casosEn(QStringLiteral("D:\\no\\esta")).isEmpty());
}

// Un nombre de archivo puede llevar barras —«1200/800 = 1,5» es un resultado de
// verdad— y partir el selector ahí lo dejaba sin sentido.
void PruebaGuion::losSelectoresConBarraDentroNoSePartenPorLaMitad() {
    QString porque;
    const Caso c = GuionDePruebas::leerTexto(QStringLiteral(R"(
name: con barra
steps:
  - wait: list/row[name="1200/800 = 1,5"]
)"),
                                             QStringLiteral("x"), &porque);
    QVERIFY2(c.vale(), qPrintable(porque));
    QCOMPARE(c.pasos.at(0).valor,
             QStringLiteral("list/row[name=\"1200/800 = 1,5\"]"));
}

LEMON_PRUEBA(PruebaGuion);

#include "tst_guion.moc"
