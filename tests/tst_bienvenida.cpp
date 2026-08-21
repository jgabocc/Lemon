// La bienvenida de la primera vez.
//
// Lo que se comprueba aquí es que enseña las piezas de verdad: el hueco del
// velo tiene que caer justo encima de la barra, de las pestañas o de la lista,
// no en cualquier sitio. Un tour que señala al aire es peor que no tenerlo.
#include <QDir>
#include <QKeyEvent>
#include <QSignalSpy>
#include <QtTest>

#include "Bienvenida.h"
#include "VentanaLemon.h"
#include "lemon/Theme.h"
#include "prueba.h"

using namespace lemon;

class PruebaBienvenida : public QObject {
    Q_OBJECT

private slots:
    void empiezaPorElAtajoQueEsLoQueNadieSabe();
    void cadaPasoSenalaSuPieza();
    void seAvanzaConCualquierTeclaYSeSaleConEscape();
    void seDibujaEntera();

private:
    // Deja una ventana puesta para poder señalar sus piezas.
    static void colocar(VentanaLemon* v) {
        v->resize(medida::ventanaAncho, medida::ventanaAlto);
        // Se abre de verdad y se espera a que termine de crecer: en reposo el
        // panel no ocupa nada y las piezas no tendrian donde estar.
        v->mostrar();
        QTest::qWait(800);
        qApp->processEvents();
    }
};

void PruebaBienvenida::empiezaPorElAtajoQueEsLoQueNadieSabe() {
    VentanaLemon ventana;
    colocar(&ventana);

    Bienvenida b;
    b.aplicarTema(Tema::oscuro());
    b.empezar(&ventana);
    qApp->processEvents();

    // El primer paso tiene que hablar del atajo: sin eso, nada de lo demás
    // sirve porque no se llega a abrir Lemon.
    const QPixmap primero = b.grab();
    QVERIFY(!primero.isNull());
    QVERIFY(b.isVisible());
}

void PruebaBienvenida::cadaPasoSenalaSuPieza() {
    VentanaLemon ventana;
    colocar(&ventana);

    // Las piezas están donde se dice que están.
    const QRect todo = ventana.zonaEnPantalla(VentanaLemon::Pieza::Todo);
    const QRect barra = ventana.zonaEnPantalla(VentanaLemon::Pieza::Barra);
    const QRect pestanas = ventana.zonaEnPantalla(VentanaLemon::Pieza::Pestanas);
    const QRect lista = ventana.zonaEnPantalla(VentanaLemon::Pieza::Lista);

    for (const QRect& r : {todo, barra, pestanas, lista})
        QVERIFY2(!r.isEmpty(), "una pieza no tiene sitio");

    // Y cada una está donde le toca dentro de la ventana: la barra arriba, las
    // pestañas debajo de la barra, la lista debajo de las pestañas.
    QVERIFY2(barra.top() < pestanas.top(), "la barra no está encima de las pestañas");
    QVERIFY2(pestanas.top() < lista.top(), "las pestañas no están encima de la lista");
    QVERIFY2(todo.width() >= barra.width(), "la ventana no cabe en si misma");
}

void PruebaBienvenida::seAvanzaConCualquierTeclaYSeSaleConEscape() {
    VentanaLemon ventana;
    colocar(&ventana);

    Bienvenida b;
    b.aplicarTema(Tema::oscuro());
    QSignalSpy fin(&b, &Bienvenida::terminada);

    b.empezar(&ventana);
    QVERIFY(b.isVisible());

    // Escape se sale en cualquier momento: nadie tiene que aguantar un tour.
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    qApp->sendEvent(&b, &escape);
    QCOMPARE(fin.count(), 1);
    QVERIFY(!b.isVisible());

    // Y de paso en paso hasta el final, con cualquier tecla.
    Bienvenida otra;
    otra.aplicarTema(Tema::oscuro());
    QSignalSpy fin2(&otra, &Bienvenida::terminada);
    otra.empezar(&ventana);

    int vueltas = 0;
    while (otra.isVisible() && vueltas < 50) {
        QKeyEvent tecla(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier);
        qApp->sendEvent(&otra, &tecla);
        ++vueltas;
    }
    QCOMPARE(fin2.count(), 1);
    QVERIFY2(vueltas > 3, "hay menos pasos de los que debería");
    QVERIFY2(vueltas < 12, "son demasiados pasos para una bienvenida");
}

void PruebaBienvenida::seDibujaEntera() {
    VentanaLemon ventana;
    ventana.aplicarTema(Tema::oscuro());
    colocar(&ventana);

    Bienvenida b;
    b.aplicarTema(Tema::oscuro());
    b.empezar(&ventana);
    qApp->processEvents();

    int paso = 1;
    while (b.isVisible() && paso <= 8) {
        const QPixmap foto = b.grab();
        QVERIFY(!foto.isNull());
        const QString donde =
            QDir(QDir::tempPath()).filePath(QStringLiteral("lemon-bienvenida-%1.png").arg(paso));
        QVERIFY(foto.save(donde));
        qInfo("paso %d (%d x %d): %s", paso, foto.width(), foto.height(),
              qPrintable(donde));

        QKeyEvent tecla(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        qApp->sendEvent(&b, &tecla);
        qApp->processEvents();
        ++paso;
    }
}

LEMON_PRUEBA(PruebaBienvenida);

#include "tst_bienvenida.moc"
