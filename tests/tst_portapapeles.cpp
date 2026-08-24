// El portapapeles de Lemon.
//
// Lo que más importa aquí son las dos reglas que lo hacen útil: que copiar dos
// veces lo mismo no llene la lista de copias, y que lo fijado no se caiga nunca
// por mucho que se copie encima.
#include <QTemporaryDir>
#include <QtTest>

#include <QApplication>
#include <QClipboard>
#include <QGuiApplication>

#include "VigilanteDelPortapapeles.h"
#include "lemon/Indice.h"
#include "lemon/Portapapeles.h"
#include "prueba.h"

using namespace lemon;

class PruebaPortapapeles : public QObject {
    Q_OBJECT

private slots:
    void guardaLoQueSeCopiaConLoUltimoArriba();
    void copiarDosVecesLoMismoNoLoDuplica();
    void seOlvidaDeLoDecimosextoSinFijar();
    void loFijadoNoSeCaeNunca();
    void loFijadoSobreviveAlCierre();
    void seLePuedeCambiarElTexto();
    void loQueNoEsNadaNoSeGuarda();
    void laFilaSeLeeAunqueElTextoEmpieceConSaltos();
    void loQueSeCopiaLlegaSolo();
};

void PruebaPortapapeles::guardaLoQueSeCopiaConLoUltimoArriba() {
    Portapapeles p;
    QVERIFY(p.anadir(QStringLiteral("uno")));
    QVERIFY(p.anadir(QStringLiteral("dos")));
    QVERIFY(p.anadir(QStringLiteral("tres")));

    const QList<Copiado> todo = p.todo();
    QCOMPARE(todo.size(), 3);
    QCOMPARE(todo[0].texto, QStringLiteral("tres"));
    QCOMPARE(todo[2].texto, QStringLiteral("uno"));
}

void PruebaPortapapeles::copiarDosVecesLoMismoNoLoDuplica() {
    Portapapeles p;
    p.anadir(QStringLiteral("la misma cosa"));
    p.anadir(QStringLiteral("otra"));
    // Repetido: no entra otra vez, pero sube arriba del todo.
    QVERIFY(!p.anadir(QStringLiteral("la misma cosa")));

    QCOMPARE(p.cuantos(), 2);
    QCOMPARE(p.todo().first().texto, QStringLiteral("la misma cosa"));
}

void PruebaPortapapeles::seOlvidaDeLoDecimosextoSinFijar() {
    Portapapeles p;
    for (int i = 1; i <= 20; ++i) p.anadir(QStringLiteral("cosa %1").arg(i));

    QCOMPARE(p.cuantos(), Portapapeles::kCuantasSeRecuerdan);
    const QList<Copiado> todo = p.todo();
    QCOMPARE(todo.first().texto, QStringLiteral("cosa 20"));
    QCOMPARE(todo.last().texto, QStringLiteral("cosa 6"));
}

// Lo fijado no ocupa sitio de nadie ni se cae, por mucho que se copie encima.
void PruebaPortapapeles::loFijadoNoSeCaeNunca() {
    Portapapeles p;
    p.anadir(QStringLiteral("mi correo"));
    const qint64 elMio = p.todo().first().id;
    QVERIFY(p.fijar(elMio, true));

    for (int i = 1; i <= 40; ++i) p.anadir(QStringLiteral("ruido %1").arg(i));

    // Los quince de siempre, mas el fijado.
    QCOMPARE(p.cuantos(), Portapapeles::kCuantasSeRecuerdan + 1);
    QVERIFY(p.porId(elMio));
    // Y lo fijado sale arriba del todo.
    QCOMPARE(p.todo().first().texto, QStringLiteral("mi correo"));

    // Al soltarlo vuelve a la cola y se cae, porque le pasaron cuarenta por
    // encima.
    QVERIFY(p.fijar(elMio, false));
    QVERIFY(!p.porId(elMio));
}

void PruebaPortapapeles::loFijadoSobreviveAlCierre() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString ruta = dir.filePath(QStringLiteral("lcb.db"));

    {
        Indice i;
        QVERIFY2(i.abrir(ruta), qPrintable(i.ultimoError()));
        Portapapeles p;
        p.usarElIndice(&i);
        p.anadir(QStringLiteral("se queda"));
        p.anadir(QStringLiteral("se va"));
        QVERIFY(p.fijar(p.todo().last().id, true));
    }

    {
        Indice i;
        QVERIFY(i.abrir(ruta));
        Portapapeles p;
        p.usarElIndice(&i);
        QCOMPARE(p.cuantos(), 1);
        QCOMPARE(p.todo().first().texto, QStringLiteral("se queda"));
        QVERIFY(p.todo().first().fijado);
    }
}

void PruebaPortapapeles::seLePuedeCambiarElTexto() {
    Portapapeles p;
    p.anadir(QStringLiteral("Estimado"));
    const qint64 id = p.todo().first().id;

    QVERIFY(p.cambiar(id, QStringLiteral("Estimado cliente:")));
    QCOMPARE(p.todo().first().texto, QStringLiteral("Estimado cliente:"));
    QVERIFY(!p.cambiar(id, QString()));
    QVERIFY(!p.cambiar(99999, QStringLiteral("no existe")));
}

void PruebaPortapapeles::loQueNoEsNadaNoSeGuarda() {
    Portapapeles p;
    QVERIFY(!p.anadir(QString()));
    QVERIFY(!p.anadir(QStringLiteral("   ")));
    QVERIFY(!p.anadir(QStringLiteral("\n\t  \n")));
    QCOMPARE(p.cuantos(), 0);
}

// Copiando de una pagina web es normalisimo que el texto empiece con saltos de
// linea. Esa fila no puede salir en blanco.
void PruebaPortapapeles::laFilaSeLeeAunqueElTextoEmpieceConSaltos() {
    Portapapeles p;
    p.anadir(QStringLiteral("\n\n   \n  Lo que de verdad dice  \n y mas abajo"));

    const Copiado c = p.todo().first();
    QCOMPARE(c.comoSeLee(), QStringLiteral("Lo que de verdad dice"));
    QVERIFY(c.deQueTamano().contains(QStringLiteral("líneas")));
}

// Copiar de verdad tiene que llegar a la lista sin que nadie lo empuje.
void PruebaPortapapeles::loQueSeCopiaLlegaSolo() {
    // **Sin sesion grafica no hay portapapeles del sistema.**
    //
    // La plataforma `offscreen` de Qt trae un portapapeles propio, en memoria,
    // que no avisa de los cambios: `dataChanged` no llega nunca y el vigilante
    // no ve nada. No es un fallo de Lemon -que siempre corre con sesion- ni de
    // la prueba: es que ahi no hay que vigilar. Se dice y se salta, en vez de
    // quedar roja y hacer creer que el vigilante se estropeo.
    //
    // La suite con la salida cortada -`sin-internet.ps1`- corre asi, y es la
    // unica que lo hace.
    if (QGuiApplication::platformName() == QLatin1String("offscreen"))
        QSKIP("el portapapeles de «offscreen» no avisa de los cambios: esta "
              "prueba pide una sesion grafica de verdad");

    Portapapeles p;
    VigilanteDelPortapapeles vigia(p);
    vigia.arrancar();
    QVERIFY(vigia.enMarcha());

    QClipboard* portapapeles = QApplication::clipboard();
    QVERIFY(portapapeles);

    portapapeles->setText(QStringLiteral("algo que copie"));
    QTRY_COMPARE_WITH_TIMEOUT(p.cuantos(), 1, 3000);
    QCOMPARE(p.todo().first().texto, QStringLiteral("algo que copie"));

    portapapeles->setText(QStringLiteral("y otra cosa"));
    QTRY_COMPARE_WITH_TIMEOUT(p.cuantos(), 2, 3000);
    QCOMPARE(p.todo().first().texto, QStringLiteral("y otra cosa"));

    // Lo que pone Lemon para pegar no se vuelve a apuntar.
    vigia.loPusimosNosotros(QStringLiteral("algo que copie"));
    portapapeles->setText(QStringLiteral("algo que copie"));
    QTest::qWait(300);
    QCOMPARE(p.cuantos(), 2);
    QCOMPARE(p.todo().first().texto, QStringLiteral("y otra cosa"));
}

LEMON_PRUEBA(PruebaPortapapeles);

#include "tst_portapapeles.moc"
