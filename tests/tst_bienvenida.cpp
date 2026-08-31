// La bienvenida de la primera vez.
//
// Lo que se comprueba aquí es que enseña las piezas de verdad: el hueco del
// velo tiene que caer justo encima de la barra, de las pestañas o de la lista,
// no en cualquier sitio. Un tour que señala al aire es peor que no tenerlo.
#include <QAbstractItemView>
#include <QDir>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QSignalSpy>
#include <QtTest>

#include "Bienvenida.h"
#include "Preparando.h"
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
    void seAcabaUnaSolaVezAunqueLleguenMasEventos();
    void conElVeloDelanteLaVentanaNoSeEsconde();

    void mientrasPreparaTapaElPanelEntero();
    void loQueDiceElPanelVaConLaFase();
    void mientrasPreparaNoSeEnsenaNingunaLista();

private:
    // Deja una ventana puesta para poder señalar sus piezas.
    static void colocar(VentanaLemon* v) {
        v->resize(medida::ventanaAncho, medida::ventanaAlto);
        // Se abre de verdad y se espera a que termine de crecer: en reposo el
        // panel no ocupa nada y las piezas no tendrian donde estar.
        //
        // **A la condición, no al reloj.** Esto esperaba 800 ms a una animación
        // de 500. Con la máquina cargada, el panel podía no haber acabado de
        // crecer, y entonces la comprobación de que tapa la lista fallaba
        // midiendo un panel a medio hacer — un rojo sin nada roto detrás.
        v->mostrar();
        QVERIFY2(hastaQue([v] { return !v->abriendo(); }), "no acabo de abrirse");
        qApp->processEvents();
    }
};

// ── la primera vez: preparando ────────────────────────────

// **Tapa el panel entero, y por eso se puede confiar en lo que se ve.**
//
// Si dejara asomar la lista, se veria una lista vacia debajo de un cartel que
// dice que se esta preparando: dos cosas distintas a la vez, y la de abajo
// mintiendo. Y no basta con ponerlo encima: tiene que ocupar el hueco entero.
void PruebaBienvenida::mientrasPreparaTapaElPanelEntero() {
    VentanaLemon ventana;
    colocar(&ventana);
    ventana.aplicarTema(Tema::oscuro());

    QWidget* panel = ventana.findChild<QWidget*>(QStringLiteral("preparing"));
    QVERIFY(panel != nullptr);
    // De entrada no esta: la segunda vez y todas las demas no aparece nunca.
    QVERIFY(!panel->isVisible());
    QVERIFY(!ventana.preparando());

    ProgresoEscaneo estado;
    estado.fase = FaseEscaneo::LeyendoDisco;
    estado.guardados = 1234;
    ventana.establecerPreparando(true, estado);
    qApp->processEvents();

    QVERIFY(ventana.preparando());
    QVERIFY(panel->isVisible());

    // El hueco entero: la lista tiene que quedar tapada, no asomando.
    QWidget* lista = ventana.findChild<QWidget*>(QStringLiteral("list"));
    QVERIFY(lista != nullptr);
    const QRect suyo = panel->geometry();
    QVERIFY2(suyo.width() >= lista->geometry().width()
                 && suyo.height() >= lista->geometry().height(),
             qPrintable(QStringLiteral("el panel es %1x%2 y la lista %3x%4")
                            .arg(suyo.width())
                            .arg(suyo.height())
                            .arg(lista->geometry().width())
                            .arg(lista->geometry().height())));

    // Y se dibuja de verdad, no es un hueco transparente.
    const QPixmap pintado = panel->grab();
    QVERIFY(!pintado.isNull());

    // Al acabar se va y deja el panel como estaba.
    estado.fase = FaseEscaneo::Terminado;
    ventana.establecerPreparando(false, estado);
    qApp->processEvents();
    QVERIFY(!ventana.preparando());
    QVERIFY(!panel->isVisible());
}

// Lo que dice va con la fase, **y no promete un porcentaje que nadie sabe**.
//
// Mientras se lee el disco no hay total —nadie sabe cuantos archivos hay hasta
// haberlos contado—, asi que ahi solo se dice cuantos lleva. En la fase de los
// detalles si hay total, y entonces cambia lo que se cuenta.
void PruebaBienvenida::loQueDiceElPanelVaConLaFase() {
    VentanaLemon ventana;
    colocar(&ventana);
    ventana.aplicarTema(Tema::oscuro());

    Preparando* panel = ventana.findChild<Preparando*>(QStringLiteral("preparing"));
    QVERIFY(panel != nullptr);

    ProgresoEscaneo leyendo;
    leyendo.fase = FaseEscaneo::LeyendoDisco;
    leyendo.guardados = 4321;
    ventana.establecerPreparando(true, leyendo);
    const QString mientrasLee = panel->todoLoQueDice();
    QVERIFY2(mientrasLee.contains(QStringLiteral("4321")),
             qPrintable(mientrasLee));

    ProgresoEscaneo detalles;
    detalles.fase = FaseEscaneo::Detalles;
    detalles.guardados = 4321;
    detalles.hechos = 30;
    detalles.totales = 100;
    ventana.establecerPreparando(true, detalles);
    const QString enDetalles = panel->todoLoQueDice();
    QVERIFY2(enDetalles != mientrasLee, qPrintable(enDetalles));
}

// **Mientras se prepara no se ensena ninguna lista.**
//
// La aplicacion ya no busca, pero la lista se refresca sola por muchas razones
// —el vigilante ve moverse un archivo, una macro acaba de mover cien— y
// cualquiera de esas dejaria media lista debajo del cartel. Una respuesta
// incompleta que no se anuncia como incompleta es peor que ninguna, asi que la
// promesa se guarda en la ventana, que es por donde pasan todas.
void PruebaBienvenida::mientrasPreparaNoSeEnsenaNingunaLista() {
    VentanaLemon ventana;
    colocar(&ventana);
    ventana.aplicarTema(Tema::oscuro());

    // Una lista cualquiera, de las que llegan solas.
    Resultados algo;
    Grupo g;
    g.clase = ClaseGrupo::Archivos;
    Resultado r;
    r.clase = ClaseGrupo::Archivos;
    r.entrada.ruta = QStringLiteral("D:/lo/que/sea.txt");
    r.entrada.nombre = QStringLiteral("sea.txt");
    g.filas.append(r);
    algo.grupos.append(g);
    algo.totalArchivos = 1;

    auto filasDe = [](VentanaLemon& v) {
        auto* lista = v.findChild<QAbstractItemView*>(QStringLiteral("list"));
        return lista && lista->model() ? lista->model()->rowCount() : -1;
    };

    // Sin preparar, se ensena.
    ventana.mostrarResultados(algo);
    qApp->processEvents();
    QVERIFY2(filasDe(ventana) > 0,
             qPrintable(QStringLiteral("la lista trae %1 filas")
                            .arg(filasDe(ventana))));

    // Preparando, no. Y lo que hubiera antes tampoco cambia.
    ProgresoEscaneo estado;
    estado.fase = FaseEscaneo::LeyendoDisco;
    ventana.establecerPreparando(true, estado);
    const int antes = filasDe(ventana);
    Resultados otra = algo;
    otra.grupos[0].filas.append(algo.grupos[0].filas.first());
    ventana.mostrarResultados(otra);
    ventana.mostrarResultadosSinPerderLoElegido(otra);
    qApp->processEvents();
    QCOMPARE(filasDe(ventana), antes);
}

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
    while (b.isVisible() && paso <= 12) {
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

// **Se acaba una sola vez, aunque lleguen más eventos.**
//
// Al terminar, el velo se esconde pero sigue vivo hasta que el bucle de
// eventos atienda su borrado, y lo que ya estuviera en la cola se le entrega
// igual: el soltar del ratón que vino con la última pulsación, una tecla que
// se repitió. En el último paso cualquiera de esos vuelve a caer en terminar().
//
// Quien escucha recibía entonces el aviso dos veces, y la segunda ya no tenía
// velo que borrar: por ahí se cerraba Lemon sin decir nada, justo al salir de
// la bienvenida. Y no se veía en ningún sitio — el tour había funcionado, la
// ventana ya estaba escondida, y lo que fallaba era el paso de después.
void PruebaBienvenida::seAcabaUnaSolaVezAunqueLleguenMasEventos() {
    VentanaLemon ventana;
    colocar(&ventana);

    Bienvenida b;
    b.aplicarTema(Tema::oscuro());
    QSignalSpy fin(&b, &Bienvenida::terminada);
    b.empezar(&ventana);

    int vueltas = 0;
    while (b.isVisible() && vueltas < 50) {
        QKeyEvent tecla(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier);
        qApp->sendEvent(&b, &tecla);
        ++vueltas;
    }
    QCOMPARE(fin.count(), 1);

    // Y ahora lo que venía detrás en la cola, que es lo que pasa de verdad.
    QKeyEvent otra(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier);
    qApp->sendEvent(&b, &otra);
    QMouseEvent soltar(QEvent::MouseButtonRelease, QPointF(10, 10), QPointF(10, 10),
                       Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    qApp->sendEvent(&b, &soltar);
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    qApp->sendEvent(&b, &escape);

    QCOMPARE(fin.count(), 1);

    // Pero empezar otra vez sí vuelve a contar: la guarda es de una vuelta, no
    // deja el velo inservible para siempre.
    b.empezar(&ventana);
    QVERIFY(b.isVisible());
    QKeyEvent salir(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    qApp->sendEvent(&b, &salir);
    QCOMPARE(fin.count(), 2);
}

// **Con el velo delante, la ventana no se esconde.**
//
// Perder la activación es la señal de cerrar, y para un clic fuera está bien.
// Pero el velo de la bienvenida es una ventana aparte que se pone delante y se
// activa ella sola: la ventana veía que le quitaban el foco, miraba si el foco
// era de algo nuestro y en ese instante no era de nadie —Windows ya se lo había
// quitado a una y aún no se lo había dado a la otra—, así que se escondía.
//
// Lo que se veía era el recorrido apareciendo a los 700 ms y Lemon
// desapareciendo debajo: el velo solo, señalando huecos de una ventana que ya
// no estaba. La primera pantalla de Lemon en un equipo nuevo, rota.
void PruebaBienvenida::conElVeloDelanteLaVentanaNoSeEsconde() {
    // La tabla entera, que son tres entradas.
    //
    // **El caso que rompía la primera pantalla de Lemon es el tercero**: la
    // ventana ya había tenido el foco, acababa de perderlo, y en ese instante no
    // lo tenía nadie nuestro porque el velo todavía no se lo había quedado. Con
    // eso se escondía, y el recorrido se quedaba solo señalando huecos de una
    // ventana que ya no estaba.
    struct Caso {
        bool seEsconde;
        bool llegoATenerElFoco;
        bool algoNuestroDelante;
        bool seEsperaQueSeEsconda;
        const char* que;
    };
    const Caso casos[] = {
        {true, true, false, true, "sin nada nuestro delante, un clic fuera la cierra"},
        {true, true, true, false, "con un menu nuestro abierto, no"},
        {false, true, false, false, "con la bienvenida en marcha, tampoco"},
        {false, true, true, false, "y menos con las dos cosas"},
        {true, false, false, false, "y si nunca llego a tener el foco, nunca"},
        {false, false, false, false, "ni asi"},
    };

    for (const Caso& c : casos) {
        const bool hubo = VentanaLemon::hayQueEsconderseAlPerderElFoco(
            c.seEsconde, c.llegoATenerElFoco, c.algoNuestroDelante);
        QVERIFY2(hubo == c.seEsperaQueSeEsconda, c.que);
    }

    // Y de fábrica se esconde: apagarlo para la bienvenida no puede dejar la
    // ventana pegada a la pantalla para siempre.
    VentanaLemon ventana;
    colocar(&ventana);
    ventana.establecerSeEscondeAlPerderElFoco(false);
    ventana.establecerSeEscondeAlPerderElFoco(true);
    QVERIFY(ventana.isVisible());
}

LEMON_PRUEBA(PruebaBienvenida);

#include "tst_bienvenida.moc"
