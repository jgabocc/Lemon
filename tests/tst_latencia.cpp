// El criterio de la fase 4: escribir tiene que devolver lo correcto en menos
// de 30 ms con un millon de entradas.
//
// Se monta un indice sintetico de un millon de rutas realistas, se carga el
// buscador y se cronometran consultas de las que de verdad se escriben: una
// letra, tres letras, una palabra, un comodin y una ruta.
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QSet>
#include <QtTest>

#include <algorithm>

#include "GeneradorDeRutas.h"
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
    void elDiscoDeMentiraSeParaceAlDeVerdad();
    void cuantosNombresCasanDeVerdad();
    void loQueOcupanLosCajones();
    void laLatenciaCreceComoSeEspera();
    void alSegundoArranqueSeBuscaSinEsperar();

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

// ── el segundo arranque ───────────────────────────────
//
// La primera vez hay que recorrer los discos y por eso hay un panel delante que
// lo dice. **La segunda no**: el indice ya esta hecho, y abrir Lemon y escribir
// tiene que contestar en el acto.
//
// Se abre el indice **otra vez, desde el archivo**, que es exactamente lo que
// hace un Lemon que arranca por segunda vez, y se busca sin haber escaneado
// nada.
//
// Lo que se comprueba no es una cifra de reloj —esa es del banco, y una prueba
// con reloj en una maquina cargada miente— sino **lo que la haria dejar de ser
// instantanea**: que no haga falta escanear, que este todo en memoria, y que la
// primera busqueda no cueste mas que las siguientes. Si alguien construyera los
// cajones perezosamente, en la primera tecla, esto se pondria rojo.
void PruebaLatencia::alSegundoArranqueSeBuscaSinEsperar() {
    Indice otro;
    QVERIFY(otro.abrir(m_dir.filePath(QStringLiteral("latencia.db"))));

    // **Nada que escanear.** Lo que se guardo la primera vez sigue ahi, y por
    // eso el panel de preparar no aparece: solo sale con el indice vacio.
    QVERIFY2(otro.estado().elementos() >= kEntradas,
             qPrintable(QStringLiteral("el indice trae %1 y esperaba al menos %2")
                            .arg(otro.estado().elementos())
                            .arg(kEntradas)));

    Buscador recienAbierto(otro);
    QVERIFY(recienAbierto.recargar());
    QVERIFY(recienAbierto.enMemoria() >= kEntradas);

    Consulta q;
    q.texto = QStringLiteral("nocturna");
    q.limite = 40;

    // La primera, que es la que escribe quien acaba de abrir Lemon.
    QElapsedTimer reloj;
    reloj.start();
    const Resultados primera = recienAbierto.buscar(q);
    const qint64 msPrimera = reloj.elapsed();
    QVERIFY(primera.total() > 0);

    // Y otras nueve, para saber cuanto cuesta cuando ya no es la primera.
    qint64 msDespues = 0;
    constexpr int kCuantas = 9;
    for (int n = 0; n < kCuantas; ++n) {
        reloj.restart();
        recienAbierto.buscar(q);
        msDespues += reloj.elapsed();
    }
    const qint64 msMedia = msDespues / kCuantas;

    qInfo("segundo arranque: la primera %lld ms, las siguientes %lld ms de media",
          msPrimera, msMedia);

    // **La primera no puede ser otra cosa que las demas.** El margen es flojo a
    // proposito —la cache esta fria y la maquina puede estar cargada—: lo que
    // caza es un trabajo escondido en la primera tecla, que serian cientos de
    // milisegundos, no unas decenas.
    QVERIFY2(msPrimera <= msMedia * 4 + 50,
             qPrintable(QStringLiteral("la primera costo %1 ms y las siguientes "
                                       "%2 ms: hay trabajo escondido en la "
                                       "primera tecla")
                            .arg(msPrimera)
                            .arg(msMedia)));

    // Y contesta lo mismo que contestaria mas tarde: no es que sea rapida por
    // devolver menos.
    QCOMPARE(recienAbierto.buscar(q).total(), primera.total());

    // ── y lo que de verdad se escribe ───────────────────────
    //
    // «nocturna» esta en **todos** los nombres de este disco de mentira, asi que
    // buscarla no descarta nada y no toca el camino rapido: sirve para comparar
    // la primera con las siguientes y para nada mas. Lo que se escribe de verdad
    // casa con unos pocos, y ahi es donde tiene que notarse el segundo arranque.
    Consulta suya;
    suya.texto = QStringLiteral("-0076543-");
    suya.limite = 40;

    reloj.restart();
    const Resultados pocas = recienAbierto.buscar(suya);
    const qint64 msSelectiva = reloj.elapsed();
    qInfo("  y una que casa con pocos: %lld ms (%d resultados)", msSelectiva,
          pocas.total());

    // **El limite escrito, que es la promesa de `Lemon.md` §4.** Con un millon
    // de entradas y sin haber escaneado nada, escribir tiene que contestar
    // dentro de los 30 ms que promete el producto.
    QVERIFY2(msSelectiva < 30,
             qPrintable(QStringLiteral("con el indice ya hecho, buscar algo que "
                                       "casa con pocos costo %1 ms de los 30 "
                                       "que promete Lemon.md")
                            .arg(msSelectiva)));

    // Y **menos que buscar algo que casa con todo**, que es lo que dice que los
    // cajones estan haciendo su trabajo de punta a punta.
    QVERIFY2(msSelectiva <= msMedia,
             qPrintable(QStringLiteral("casar con pocos costo %1 ms y casar con "
                                       "todo %2 ms: los cajones no descartan")
                            .arg(msSelectiva)
                            .arg(msMedia)));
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

// Lo primero: **¿sirve el banco de pruebas?**
//
// Todo lo que se mide sale del generador, así que si el generador miente miente
// todo lo demás. El anterior mentía: ocho carpetas contra 96 564, rutas de 70
// caracteres contra 104, y el 25 % de los nombres con una «e» contra el 71 %.
// Por eso buscar una letra salía a la mitad de lo que cuesta de verdad.
//
// Esta prueba compara la forma de lo generado con la del disco de verdad,
// medida y anotada en `PROGRESS.md`, y **es la cifra que dice si lo demás vale
// algo**.
// ── fase R.2: cuantos nombres se miran, y cuantos harian falta ─────────
//
// **No mide tiempo**: cuenta. Lo que decide si buscar se puede arreglar cambiando
// que se recorre es cuantos de los setecientos mil nombres casan de verdad con lo
// que se escribe. Si casi todos casan, recorrerlos no sobra; si casan cuatro,
// recorrerlos todos es el problema entero.
//
// Como no mide tiempo, vale aunque el equipo este cargado.
void PruebaLatencia::cuantosNombresCasanDeVerdad() {
    const QList<Entrada> disco = pruebas::generarDisco(700000);

    struct Cual { const char* texto; };
    const Cual cuales[] = {{"e"}, {"ga"}, {"gar"}, {"garita"}, {"plantilla"}};

    qInfo("  sobre %lld nombres:", qint64(disco.size()));
    for (const Cual& c : cuales) {
        const QString aguja = QString::fromLatin1(c.texto);
        qint64 casan = 0;
        qint64 bytes = 0;
        for (const Entrada& e : disco) {
            bytes += e.nombre.size();
            if (e.nombre.contains(aguja, Qt::CaseInsensitive)) ++casan;
        }
        qInfo("    \"%s\": casan %lld (%.2f %%) de %lld nombres, %lld bytes en total",
              c.texto, casan, double(casan) / double(disco.size()) * 100.0,
              qint64(disco.size()), bytes);
    }
}

// ── fase R.2: los cajones, como en una farmacia ────────────────────
//
// **No mide tiempo**: cuenta, asi que vale aunque el equipo este cargado.
//
// La idea es un cajon por cada trozo de N letras, y dentro los nombres que lo
// llevan. Al escribir se va al cajon en vez de recorrer el millon. Lo que hay
// que saber antes de escribir una linea es **cuanto ocupa** y **cuanto descarta
// de verdad**: un cajon que guarda el 30 % de los nombres no descarta nada.
//
// Ojo: el cajon no es «empieza por» sino «lleva dentro». Lemon busca por dentro
// —`gar` encuentra `la-garita.txt`— y un cajon por prefijo no lo encontraria:
// eso no seria optimizar, seria cambiar el producto.
void PruebaLatencia::loQueOcupanLosCajones() {
    const QList<Entrada> disco = pruebas::generarDisco(700000);

    for (int largo : {2, 3, 4}) {
        QHash<QByteArray, int> cajones;
        qint64 apuntes = 0;

        for (const Entrada& e : disco) {
            const QByteArray n = e.nombre.toLower().toUtf8();
            // Cada nombre entra en el cajon de cada trozo suyo, sin repetir: dos
            // veces «ent» en un nombre es un solo apunte.
            QSet<QByteArray> suyos;
            for (int i = 0; i + largo <= n.size(); ++i)
                suyos.insert(n.mid(i, largo));
            for (const QByteArray& t : suyos) {
                ++cajones[t];
                ++apuntes;
            }
        }

        // El cajon mas lleno es el que decide: si el peor guarda el 30 %, buscar
        // por ahi sigue siendo recorrer el 30 %.
        int elMasLleno = 0;
        QByteArray cual;
        for (auto it = cajones.constBegin(); it != cajones.constEnd(); ++it)
            if (it.value() > elMasLleno) {
                elMasLleno = it.value();
                cual = it.key();
            }

        // Cuatro bytes por apunte es lo que ocupa el numero de fila.
        const double mb = double(apuntes) * 4.0 / (1024.0 * 1024.0);
        qInfo("  cajones de %d letras: %lld distintos, %lld apuntes, %.1f MB",
              largo, qint64(cajones.size()), apuntes, mb);
        qInfo("      el mas lleno es \"%s\" con %d nombres (%.1f %%)",
              cual.constData(), elMasLleno,
              double(elMasLleno) / double(disco.size()) * 100.0);
    }
}

void PruebaLatencia::elDiscoDeMentiraSeParaceAlDeVerdad() {
    const QList<Entrada> disco = pruebas::generarDisco(120000);
    const pruebas::Forma mio = pruebas::formaDe(disco);
    const pruebas::Forma suyo = pruebas::formaDeUnDiscoDeVerdad();

    qInfo("                       de mentira   de verdad");
    qInfo("largo de ruta        : %9.1f  %9.1f", mio.largoDeRuta, suyo.largoDeRuta);
    qInfo("profundidad          : %9.1f  %9.1f", mio.profundidad, suyo.profundidad);
    qInfo("largo de nombre      : %9.1f  %9.1f", mio.largoDeNombre, suyo.largoDeNombre);
    qInfo("archivos por carpeta : %9.1f  %9.1f", mio.archivosPorCarpeta,
          suyo.archivosPorCarpeta);
    qInfo("nombres con una \"e\"  : %9.2f  %9.2f", mio.conUnaE, suyo.conUnaE);
    qInfo("carpetas             : %9d  %9d", mio.carpetas, suyo.carpetas);

    const double parecido = pruebas::cuantoSeParecen(mio, suyo);
    qInfo("SE PARECEN AL %.0f %%", parecido * 100.0);

    // Se toma **lo peor** de los cinco, no la media: parecerse en cuatro cosas
    // de cinco no sirve si la quinta es la que decide el coste.
    QVERIFY2(parecido > 0.80,
             qPrintable(QStringLiteral("el disco de mentira solo se parece al "
                                       "de verdad un %1 %")
                            .arg(parecido * 100.0, 0, 'f', 0)));
}

// La curva, que es el número que de verdad vale.
//
// Que una búsqueda tarde 20 ms hoy no dice nada por sí solo. Lo que dice algo es
// **cómo crece**: si crece lineal con el número de entradas, se sabe cuántas
// caben antes de pasarse de los 30 ms de `Lemon.md` §4.
//
// Con el generador arreglado, además, el número que salga se puede creer: el
// anterior decía 1 356 000 entradas de margen y el disco real se pasó a las
// setecientas mil.
void PruebaLatencia::laLatenciaCreceComoSeEspera() {
#ifdef QT_DEBUG
    QSKIP("en depuracion se mide el compilador, no el codigo");
#else
    const QList<int> tamanos = {100000, 400000, 700000};
    QList<double> medianas;

    for (int cuantas : tamanos) {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Indice indice;
        QVERIFY(indice.abrir(dir.filePath(QStringLiteral("curva.db"))));
        QVERIFY(indice.comenzarLote());
        for (const Entrada& e : pruebas::generarDisco(cuantas))
            QVERIFY(indice.anadir(e));
        QVERIFY(indice.terminarLote());

        Buscador b(indice);
        QElapsedTimer reloj;
        reloj.start();
        QVERIFY(b.recargar());
        const qint64 msCarga = reloj.elapsed();

        // La consulta más cara que hay: una sola letra, que casa con casi todo.
        // Es la misma con la que se mide el disco de verdad.
        Consulta c;
        c.texto = QStringLiteral("e");
        c.limite = 20;
        b.buscar(c);

        constexpr int kVeces = 9;
        QList<double> muestras;
        for (int n = 0; n < kVeces; ++n) {
            reloj.restart();
            b.buscar(c);
            muestras.append(double(reloj.nsecsElapsed()) / 1e6);
        }
        std::sort(muestras.begin(), muestras.end());
        const double mediana = muestras.at(kVeces / 2);
        medianas.append(mediana);

        qInfo("%7d archivos: cargar %5lld ms, buscar \"e\" %6.2f ms (mediana de %d)",
              cuantas, msCarga, mediana, kVeces);
    }

    const double factorEntradas = double(tamanos.last()) / tamanos.first();
    const double factorTiempo = medianas.last() / qMax(0.01, medianas.first());
    qInfo("de %d a %d archivos: x%.1f archivos, x%.1f tiempo", tamanos.first(),
          tamanos.last(), factorEntradas, factorTiempo);
    QVERIFY2(factorTiempo < factorEntradas * 2.0,
             qPrintable(QStringLiteral("el tiempo crece x%1 cuando las entradas "
                                       "crecen x%2: eso no es lineal")
                            .arg(factorTiempo, 0, 'f', 1)
                            .arg(factorEntradas, 0, 'f', 1)));

    const double msPorArchivo = medianas.last() / tamanos.last();
    qInfo("a este ritmo, los 30 ms se alcanzan sobre %.0f archivos",
          30.0 / msPorArchivo);
#endif
}

LEMON_PRUEBA(PruebaLatencia);

#include "tst_latencia.moc"
