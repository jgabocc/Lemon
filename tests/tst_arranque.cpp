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

LEMON_PRUEBA(PruebaArranque);

#include "tst_arranque.moc"
