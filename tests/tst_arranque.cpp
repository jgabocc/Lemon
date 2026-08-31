// El primer arranque: la ventana no puede quedarse pegada mientras se indexa.
//
// ── qué pasaba ──────────────────────────────────────────────────────────────
//
// Recién instalado, Lemon abre la ventana, saca el recorrido de bienvenida y a
// la vez lanza el primer escaneo, que en un equipo normal son cientos de miles
// de archivos y varios minutos.
//
// El escaneo va en su propio hilo, que es lo correcto. Lo que no lo era es lo
// que pasa cuando termina de leer los nombres: en ese momento
// `alAvanzarElEscaneo` —que corre en el hilo de la ventana— rehace la copia en
// memoria del buscador de golpe, con todo lo que se acaba de encontrar. El
// comentario que hay dos líneas más abajo en ese mismo archivo ya lo decía:
// «cuesta un segundo largo cuando ya hay medio millón de cosas».
//
// En un equipo recién instalado son setecientas mil, y se pagan mientras el
// escaneo sigue escribiendo por la misma conexión. La ventana dejó de atender
// mensajes nueve segundos y Windows la cerró: `AppHangB1`, «stopped
// interacting with Windows and was closed». Quien estaba delante vio la
// bienvenida congelarse y desaparecer.
//
// ── lo que se mide ──────────────────────────────────────────────────────────
//
// No que recargar sea rápido: recorrer setecientas mil filas cuesta lo que
// cuesta. Lo que se mide es **dónde se paga ese rato**, o sea que el hilo de la
// ventana no se quede parado esperándolo.
#include <QDir>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>

#include <atomic>

#include "lemon/Buscador.h"
#include "lemon/Indice.h"
#include "prueba.h"

using namespace lemon;

namespace {

// Cuántas filas usan las medidas. No son setecientas mil —una prueba que tarda
// un minuto no la corre nadie— pero sí bastantes para que lo que se mide sea
// trabajo de verdad y no ruido.
constexpr int kFilas = 200000;

// Rutas repartidas en carpetas, como en un disco de verdad: si todas cayeran en
// la misma, el buscador se ahorraría plegar la ruta, que es justo lo que más
// cuesta al rehacer la copia.
Entrada unaFila(int n) {
    Entrada e;
    e.volumen = QStringLiteral("C:");
    const int carpeta = n / 40;
    e.ruta = QStringLiteral("C:/proyectos/carpeta-%1/documento-%2.txt")
                 .arg(carpeta)
                 .arg(n);
    e.nombre = QStringLiteral("documento-%1.txt").arg(n);
    e.extension = QStringLiteral("txt");
    e.tamano = 1024 + n;
    e.creado = QDateTime::currentDateTime();
    e.modificado = e.creado;
    e.tipo = TipoEntrada::Archivo;
    e.ref = quint64(n) + 1;
    e.refPadre = quint64(carpeta) + 1;
    return e;
}

void llenar(Indice& indice, int cuantas) {
    QVERIFY(indice.comenzarLote());
    for (int i = 0; i < cuantas; ++i) QVERIFY(indice.anadir(unaFila(i)));
    QVERIFY(indice.terminarLote());
}

}  // namespace

class PruebaArranque : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void rehacerLaCopiaConElEscaneoEncima();
    void laCopiaAdoptadaBuscaIgualQueLaRecargada();
    void armarLaCopiaEnOtroHiloNoParaEsteHilo();

private:
    QTemporaryDir m_dir;
    QByteArray m_anterior;
};

void PruebaArranque::init() {
    m_anterior = qgetenv("LEMON_DATA_DIR");
    QVERIFY(m_dir.isValid());
    qputenv("LEMON_DATA_DIR", m_dir.path().toLocal8Bit());
}

void PruebaArranque::cleanup() { qputenv("LEMON_DATA_DIR", m_anterior); }

// **Rehacer la copia con el escaneo encima**, que es el momento exacto del
// fallo: el escaneo acaba de pasar a la fase de detalles y sigue escribiendo
// mientras la ventana rehace su copia en memoria.
void PruebaArranque::rehacerLaCopiaConElEscaneoEncima() {
    Indice indice;
    QVERIFY(indice.abrir(QDir(m_dir.path()).filePath(QStringLiteral("arranque.db"))));
    llenar(indice, kFilas);

    // Primero, a solas: lo que cuesta el trabajo en sí.
    Buscador solo(indice);
    QElapsedTimer reloj;
    reloj.start();
    QVERIFY(solo.recargar());
    const qint64 aSolas = reloj.elapsed();

    // Y ahora con el escaneo escribiendo por la misma conexión, que es como
    // pasa de verdad.
    std::atomic<bool> siguiendo{true};
    std::atomic<int> metidas{0};
    QThread* escaneo = QThread::create([&] {
        if (!indice.comenzarLote()) return;
        for (int i = kFilas; siguiendo && i < kFilas * 2; ++i) {
            if (!indice.anadir(unaFila(i))) break;
            metidas.store(i - kFilas + 1);
        }
        indice.terminarLote();
    });
    escaneo->start();
    QVERIFY2(hastaQue([&] { return metidas.load() > 5000; }, 20000),
             "el escaneo no arrancó");

    Buscador conEscaneo(indice);
    reloj.restart();
    const bool bien = conEscaneo.recargar();
    const qint64 conRuido = reloj.elapsed();

    siguiendo = false;
    QVERIFY(escaneo->wait(60000));
    escaneo->deleteLater();
    QVERIFY(bien);

    qInfo("rehacer la copia con %d filas: %lld ms a solas, %lld ms con el escaneo "
          "encima (%.1f veces)",
          kFilas, aSolas, conRuido,
          aSolas > 0 ? double(conRuido) / double(aSolas) : 0.0);

    // El listón es lo que Windows aguanta antes de dar una ventana por colgada.
    // No se comprueba sobre `recargar` —que puede tardar lo que quiera mientras
    // no sea en el hilo de la ventana— sino sobre lo que llegue a hacerse ahí.
    QVERIFY2(conRuido < 5000,
             qPrintable(QStringLiteral("rehacer la copia tardó %1 ms").arg(conRuido)));
}


// **La copia adoptada busca exactamente igual que la recargada.**
//
// Rehacer el volcado en otro hilo y colocarlo de una vez solo vale si lo que se
// coloca es lo mismo. Mover trece campos a mano es justo la clase de cosa que
// se queda a medias sin que nada se queje: el buscador seguiría contestando, y
// contestando de menos.
void PruebaArranque::laCopiaAdoptadaBuscaIgualQueLaRecargada() {
    Indice indice;
    QVERIFY(indice.abrir(QDir(m_dir.path()).filePath(QStringLiteral("adoptar.db"))));
    llenar(indice, 20000);

    Buscador comoSiempre(indice);
    QVERIFY(comoSiempre.recargar());

    // El que se arma aparte, como lo haría el hilo de detrás.
    Buscador aparte(indice);
    QVERIFY(aparte.recargar());

    Buscador adoptante(indice);
    adoptante.adoptarLaCopiaDe(aparte);

    QCOMPARE(adoptante.enMemoria(), comoSiempre.enMemoria());
    QVERIFY(adoptante.cargado());
    QVERIFY2(!adoptante.estaSucio(), "una copia recién puesta no puede nacer sucia");

    // Y contesta lo mismo a lo que de verdad se escribe: un trozo de nombre,
    // una carpeta, un comodín y algo que no está.
    const QStringList queSeEscribe = {
        QStringLiteral("documento"), QStringLiteral("documento-1234"),
        QStringLiteral("carpeta-7"), QStringLiteral("*.txt"),
        QStringLiteral("zzzznoexiste"),
    };
    for (const QString& texto : queSeEscribe) {
        Consulta c;
        c.texto = texto;
        const Resultados vieja = comoSiempre.buscar(c);
        const Resultados nueva = adoptante.buscar(c);
        QVERIFY2(vieja.totalArchivos == nueva.totalArchivos,
                 qPrintable(QStringLiteral("«%1»: la recargada trae %2 y la adoptada %3")
                                .arg(texto)
                                .arg(vieja.totalArchivos)
                                .arg(nueva.totalArchivos)));
    }

    // Y el que dio la copia se queda vacío: no quedan dos dueños de lo mismo.
    QCOMPARE(aparte.enMemoria(), 0);
}

// Y armarla en otro hilo no le cuesta nada a este.
//
// Es el fallo que se veía al pulsar el atajo justo después de instalar: la
// copia se estaba rehaciendo —dos segundos con setecientos mil archivos— y la
// ventana no aparecía hasta que acabara.
void PruebaArranque::armarLaCopiaEnOtroHiloNoParaEsteHilo() {
    Indice indice;
    QVERIFY(indice.abrir(QDir(m_dir.path()).filePath(QStringLiteral("otrohilo.db"))));
    llenar(indice, kFilas);

    // Su propia conexión, como en la aplicación: compartirla es compartir el
    // cerrojo de SQLite, y entonces esperar aquí volvería por otro camino.
    Indice suyo;
    QVERIFY(suyo.abrir(QDir(m_dir.path()).filePath(QStringLiteral("otrohilo.db"))));
    Buscador aparte(suyo);

    std::atomic<bool> acabo{false};
    QThread* hilo = QThread::create([&] {
        aparte.recargar();
        acabo.store(true);
    });

    Buscador vivo(indice);
    QVERIFY(vivo.recargar());

    QElapsedTimer reloj;
    reloj.start();
    hilo->start();

    // Mientras se arma, este hilo sigue contestando. Se mide lo peor que tarda
    // una búsqueda, que es lo que nota quien tiene la ventana delante.
    qint64 laPeor = 0;
    int cuantas = 0;
    while (!acabo.load() && reloj.elapsed() < 60000) {
        Consulta c;
        c.texto = QStringLiteral("documento-4242");
        QElapsedTimer una;
        una.start();
        vivo.buscar(c);
        laPeor = qMax(laPeor, una.elapsed());
        ++cuantas;
        QThread::msleep(5);
    }
    QVERIFY(hilo->wait(60000));
    hilo->deleteLater();

    qInfo("mientras se armaba la copia (%lld ms), %d busquedas y la peor de %lld ms",
          reloj.elapsed(), cuantas, laPeor);
    QVERIFY2(cuantas > 5, "no dio tiempo a medir nada");
    QVERIFY2(laPeor < 250,
             qPrintable(QStringLiteral("una búsqueda tardó %1 ms mientras se armaba "
                                       "la copia en otro hilo")
                            .arg(laPeor)));
}

LEMON_PRUEBA(PruebaArranque);

#include "tst_arranque.moc"
