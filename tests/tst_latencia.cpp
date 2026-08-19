// El criterio de la fase 4: escribir tiene que devolver lo correcto en menos
// de 30 ms con un millon de entradas.
//
// Se monta un indice sintetico de un millon de rutas realistas, se carga el
// buscador y se cronometran consultas de las que de verdad se escriben: una
// letra, tres letras, una palabra, un comodin y una ruta.
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QtTest>

#include "lemon/Buscador.h"
#include "lemon/Indice.h"
#include "prueba.h"

using namespace lemon;

namespace {

// Un millon en la compilacion que se distribuye. En depuracion se baja, porque
// ahi lo que se mide es el compilador y no el codigo.
#ifdef QT_DEBUG
constexpr int kEntradas = 120000;
constexpr double kMsPorConsulta = 220.0;
#else
constexpr int kEntradas = 1000000;
constexpr double kMsPorConsulta = 30.0;
#endif

const char* const kCarpetas[] = {
    "C:\\Proyectos\\atsol\\src\\Toll.Domain\\Entities",
    "C:\\Proyectos\\atsol\\tests\\Toll.IntegrationTests",
    "C:\\Proyectos\\kapisoft-pos\\node_modules\\@angular\\core\\esm2022",
    "C:\\Windows\\WinSxS\\amd64_microsoft-windows-shell32_31bf3856ad364e35",
    "C:\\Users\\gabriel\\AppData\\Local\\Microsoft\\Edge\\User Data\\Default\\Cache",
    "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\Common7\\IDE",
    "D:\\Proyectos\\atsol\\assets\\capturas",
    "D:\\Respaldos\\2026\\agosto\\imagenes",
};
const char* const kExtensiones[] = {"cs", "sql", "png", "jpg", "dll", "js", "pdf", "txt"};
const char* const kPalabras[] = {"garita", "peaje", "toll", "factura", "informe",
                                 "captura", "respaldo", "plantilla"};

}  // namespace

class PruebaLatencia : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void cargarElIndiceEsRazonable();
    void buscarEsInstantaneo_data();
    void buscarEsInstantaneo();

private:
    QTemporaryDir m_dir;
    Indice* m_indice = nullptr;
    Buscador* m_buscador = nullptr;
    qint64 m_msCarga = 0;
};

void PruebaLatencia::initTestCase() {
    QVERIFY(m_dir.isValid());
    m_indice = new Indice;
    QVERIFY(m_indice->abrir(m_dir.filePath(QStringLiteral("latencia.db"))));

    QElapsedTimer reloj;
    reloj.start();
    QVERIFY(m_indice->comenzarLote());

    // Primero las carpetas, para que existan de verdad en el indice.
    quint64 ref = 10;
    for (const char* c : kCarpetas) {
        const QString ruta = QString::fromLatin1(c);
        Entrada e;
        e.volumen = ruta.left(2);
        e.ruta = ruta;
        e.nombre = ruta.mid(ruta.lastIndexOf(QLatin1Char('\\')) + 1);
        e.tipo = TipoEntrada::Carpeta;
        e.ref = ref++;
        e.refPadre = 5;
        QVERIFY(m_indice->anadir(e));
    }

    for (int n = 0; n < kEntradas; ++n) {
        const QString carpeta = QString::fromLatin1(kCarpetas[n % 8]);
        const QString nombre = QStringLiteral("%1-%2-nocturna.%3")
                                   .arg(QLatin1String(kPalabras[n % 8]))
                                   .arg(n, 7, 10, QLatin1Char('0'))
                                   .arg(QLatin1String(kExtensiones[(n / 3) % 8]));
        Entrada e;
        e.volumen = carpeta.left(2);
        e.ruta = carpeta + QLatin1Char('\\') + nombre;
        e.nombre = nombre;
        e.extension = QLatin1String(kExtensiones[(n / 3) % 8]);
        e.tamano = 1024LL * (n % 4096);
        e.tipo = TipoEntrada::Archivo;
        e.ref = ref++;
        e.refPadre = 10 + (n % 8);
        QVERIFY(m_indice->anadir(e));
    }
    QVERIFY(m_indice->terminarLote());
    qInfo("indice de %d entradas escrito en %lld ms", kEntradas, reloj.elapsed());

    m_buscador = new Buscador(*m_indice);
    reloj.restart();
    QVERIFY(m_buscador->recargar());
    m_msCarga = reloj.elapsed();
    QCOMPARE(m_buscador->enMemoria(), kEntradas + int(std::size(kCarpetas)));
}

void PruebaLatencia::cleanupTestCase() {
    delete m_buscador;
    delete m_indice;
}

void PruebaLatencia::cargarElIndiceEsRazonable() {
    // Cargar el indice a memoria pasa una sola vez, al arrancar, y ocurre
    // mientras Lemon todavia esta escondido en la bandeja.
    qInfo("volcar %d entradas a memoria cuesta %lld ms", m_buscador->enMemoria(),
          m_msCarga);
    QVERIFY2(m_msCarga < 30000, qPrintable(QString::number(m_msCarga)));
}

void PruebaLatencia::buscarEsInstantaneo_data() {
    QTest::addColumn<QString>("texto");
    QTest::addColumn<bool>("contenido");

    // Lo que de verdad se escribe, letra a letra.
    QTest::newRow("una letra") << QStringLiteral("g") << false;
    QTest::newRow("tres letras") << QStringLiteral("gar") << false;
    QTest::newRow("una palabra") << QStringLiteral("garita") << false;
    QTest::newRow("palabra rara") << QStringLiteral("plantilla") << false;
    QTest::newRow("nada coincide") << QStringLiteral("zzzzzzzz") << false;
    QTest::newRow("por la ruta") << QStringLiteral("winsxs") << false;
    QTest::newRow("numero largo") << QStringLiteral("0004242") << false;
    QTest::newRow("comodin extension") << QStringLiteral("*.jpg") << false;
    QTest::newRow("comodin principio") << QStringLiteral("garita*") << false;
    QTest::newRow("comodin en carpeta")
        << QStringLiteral("D:\\Proyectos\\atsol\\assets\\capturas\\*.png") << false;
    QTest::newRow("con acento") << QString::fromUtf8("garíta") << false;
}

void PruebaLatencia::buscarEsInstantaneo() {
    QFETCH(QString, texto);
    QFETCH(bool, contenido);

    Consulta c;
    c.texto = texto;
    c.contenido = contenido;
    c.limite = 20;

    // Una primera para calentar las caches del sistema de archivos.
    m_buscador->buscar(c);

    constexpr int kVeces = 5;
    QElapsedTimer reloj;
    reloj.start();
    int encontrados = 0;
    for (int n = 0; n < kVeces; ++n) encontrados = m_buscador->buscar(c).total();
    const double ms = double(reloj.elapsed()) / kVeces;

    qInfo("\"%s\": %.1f ms, %d resultados", qPrintable(texto), ms, encontrados);
    QVERIFY2(ms < kMsPorConsulta,
             qPrintable(QStringLiteral("%1 ms buscando \"%2\"")
                            .arg(ms, 0, 'f', 1)
                            .arg(texto)));
}

LEMON_PRUEBA(PruebaLatencia);

#include "tst_latencia.moc"
