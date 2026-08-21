// La lista y sus reglas de la seccion 2.2, que son las que la hacen distinta
// de una lista cualquiera:
//
//   - al abrir no hay nada elegido
//   - las flechas saltan las cabeceras
//   - al pasarse del ultimo se vuelve a "nada elegido", no se queda en el borde
//   - Enter sin seleccion busca en la web; con seleccion, abre
//   - la sugerencia web solo sale cuando corresponde
#include <QSignalSpy>
#include <QtTest>

#include "ListaResultados.h"
#include "PanelDetalles.h"
#include "ModeloResultados.h"
#include "lemon/Buscador.h"
#include "lemon/Indice.h"
#include "lemon/Textos.h"
#include "prueba.h"

using namespace lemon;

namespace {

const int KB = 1024;

void anadir(Indice& i, const QString& ruta, bool carpeta, qint64 tamano, quint64 ref) {
    Entrada e;
    e.volumen = ruta.left(2);
    e.ruta = ruta;
    e.nombre = ruta.mid(ruta.lastIndexOf(QLatin1Char('\\')) + 1);
    e.tamano = tamano;
    e.tipo = carpeta ? TipoEntrada::Carpeta : TipoEntrada::Archivo;
    e.ref = ref;
    e.refPadre = 5;
    QVERIFY(i.anadir(e));
}

}  // namespace

class PruebaLista : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void aplanaLosGruposConSusCabeceras();
    void lasCabecerasNoSeEligen();
    void alEmpezarNoHayNadaElegido();
    void lasFlechasRecorrenSaltandoCabeceras();
    void alPasarseDelFinalNoQuedaNadaElegido();
    void laSugerenciaWebSoloSaleCuandoCorresponde();
    void enModoPatronLaCabeceraLlevaElTotal();
    void cuandoNoHayNadaLoDiceSinJerga();
    void losNumerosSalenComoEnCadaPais();
    void lasFechasSalenEnSuIdioma();
    void seDibujaElPanelDeDetalles();

private:
    Indice m_indice;
    Buscador* m_buscador = nullptr;
    Resultados buscar(const QString& texto, bool web = true);
};

void PruebaLista::init() {
    QVERIFY(m_indice.abrir(QStringLiteral(":memory:")));
    QVERIFY(m_indice.comenzarLote());
    quint64 ref = 100;
    anadir(m_indice, QStringLiteral("D:\\Proyectos\\toll"), true, -1, ref++);
    anadir(m_indice, QStringLiteral("D:\\Proyectos\\toll\\uno.sql"), false, 2 * KB, ref++);
    anadir(m_indice, QStringLiteral("D:\\Proyectos\\toll\\dos.sql"), false, 9 * KB, ref++);
    anadir(m_indice, QStringLiteral("D:\\Proyectos\\toll\\tres.sql"), false, 4 * KB, ref++);
    QVERIFY(m_indice.terminarLote());

    Aplicacion app;
    app.nombre = QStringLiteral("Toll Manager");
    app.lanzador = QStringLiteral("app://tms");
    QVERIFY(m_indice.reemplazarAplicaciones({app}));

    m_buscador = new Buscador(m_indice);
    QVERIFY(m_buscador->recargar());
}

void PruebaLista::cleanup() {
    delete m_buscador;
    m_buscador = nullptr;
    m_indice.cerrar();
}

Resultados PruebaLista::buscar(const QString& texto, bool web) {
    Consulta c;
    c.texto = texto;
    c.limite = 50;
    c.sugerirWeb = web;
    return m_buscador->buscar(c);
}

void PruebaLista::aplanaLosGruposConSusCabeceras() {
    ModeloResultados m;
    m.establecer(buscar(QStringLiteral("toll"), false), QStringLiteral("toll"));

    // Aplicaciones(1) + 1 app, Carpetas(1) + 1, Archivos(1) + 3 = 8 filas.
    QCOMPARE(m.rowCount(), 8);
    QVERIFY(m.filaEn(0).tipo == ModeloResultados::TipoFila::Cabecera);
    QCOMPARE(m.filaEn(0).titulo, QStringLiteral("Aplicaciones"));
    QVERIFY(m.filaEn(1).tipo == ModeloResultados::TipoFila::Resultado);
    QCOMPARE(m.filaEn(1).resultado.nombre(), QStringLiteral("Toll Manager"));

    QVERIFY(m.filaEn(2).tipo == ModeloResultados::TipoFila::Cabecera);
    QCOMPARE(m.filaEn(2).titulo, QStringLiteral("Carpetas"));
    QCOMPARE(m.filaEn(2).detalle, QStringLiteral("1"));

    QVERIFY(m.filaEn(4).tipo == ModeloResultados::TipoFila::Cabecera);
    QCOMPARE(m.filaEn(4).titulo, QStringLiteral("Archivos"));
    QCOMPARE(m.filaEn(4).detalle, QStringLiteral("3"));
}

void PruebaLista::lasCabecerasNoSeEligen() {
    ModeloResultados m;
    m.establecer(buscar(QStringLiteral("toll"), false), QStringLiteral("toll"));

    for (int n = 0; n < m.rowCount(); ++n) {
        const bool esCabecera =
            m.filaEn(n).tipo == ModeloResultados::TipoFila::Cabecera;
        QCOMPARE(m.sePuedeElegir(n), !esCabecera);
        // Y Qt tampoco deja elegirlas.
        const Qt::ItemFlags banderas = m.flags(m.index(n, 0));
        QCOMPARE(banderas.testFlag(Qt::ItemIsSelectable), !esCabecera);
    }
    QCOMPARE(m.primeraElegible(), 1);
    QCOMPARE(m.ultimaElegible(), 7);
}

void PruebaLista::alEmpezarNoHayNadaElegido() {
    ListaResultados lista(nullptr);
    lista.mostrar(buscar(QStringLiteral("toll")), QStringLiteral("toll"));

    QVERIFY(!lista.haySeleccion());
    QVERIFY(lista.elegido() == nullptr);
    QVERIFY(lista.hayFilas());
}

void PruebaLista::lasFlechasRecorrenSaltandoCabeceras() {
    ListaResultados lista(nullptr);
    lista.mostrar(buscar(QStringLiteral("toll"), false), QStringLiteral("toll"));

    // Cinco cosas elegibles: la app, la carpeta y los tres archivos.
    QStringList recorrido;
    for (int n = 0; n < 5; ++n) {
        lista.bajar();
        QVERIFY2(lista.haySeleccion(), qPrintable(QString::number(n)));
        recorrido.append(lista.elegido()->nombre());
    }
    QCOMPARE(recorrido.size(), 5);
    QVERIFY(recorrido.contains(QStringLiteral("Toll Manager")));
    QVERIFY(recorrido.contains(QStringLiteral("toll")));
    QVERIFY(recorrido.contains(QStringLiteral("uno.sql")));
    // Ninguna cabecera se coló por el camino.
    QVERIFY(!recorrido.contains(QStringLiteral("Archivos")));
    QVERIFY(!recorrido.contains(QStringLiteral("Carpetas")));

    // Y hacia arriba se deshace el camino.
    lista.subir();
    QVERIFY(lista.haySeleccion());
    QCOMPARE(lista.elegido()->nombre(), recorrido.at(3));
}

void PruebaLista::alPasarseDelFinalNoQuedaNadaElegido() {
    ListaResultados lista(nullptr);
    lista.mostrar(buscar(QStringLiteral("toll"), false), QStringLiteral("toll"));

    for (int n = 0; n < 5; ++n) lista.bajar();
    QVERIFY(lista.haySeleccion());

    // La sexta baja se sale por el final: se vuelve a no tener nada elegido,
    // que es lo que devuelve Enter a la busqueda en la web.
    lista.bajar();
    QVERIFY(!lista.haySeleccion());

    // Y una mas empieza otra vez por arriba.
    lista.bajar();
    QVERIFY(lista.haySeleccion());

    // Igual hacia arriba: desde la primera se sale por arriba.
    lista.subir();
    QVERIFY(!lista.haySeleccion());
    // Y desde "nada elegido", subir lleva a la ultima.
    lista.subir();
    QVERIFY(lista.haySeleccion());
    QCOMPARE(lista.elegido()->nombre(), QStringLiteral("uno.sql"));
}

void PruebaLista::laSugerenciaWebSoloSaleCuandoCorresponde() {
    ModeloResultados m;

    // Con texto y sin comodines, la sugerencia va la ultima.
    m.establecer(buscar(QStringLiteral("toll")), QStringLiteral("toll"));
    const int ultima = m.rowCount() - 1;
    QVERIFY(m.filaEn(ultima).tipo == ModeloResultados::TipoFila::Web);
    QVERIFY(m.filaEn(ultima).titulo.contains(QStringLiteral("toll")));
    QVERIFY(m.filaEn(ultima).titulo.contains(QStringLiteral("web")));
    QVERIFY(m.sePuedeElegir(ultima));

    // Sin texto no hay nada que buscar en la web.
    m.establecer(buscar(QString()), QString());
    for (int n = 0; n < m.rowCount(); ++n)
        QVERIFY(m.filaEn(n).tipo != ModeloResultados::TipoFila::Web);

    // En modo patron tampoco: solo coincidencias.
    m.establecer(buscar(QStringLiteral("*.sql")), QStringLiteral("*.sql"));
    for (int n = 0; n < m.rowCount(); ++n)
        QVERIFY(m.filaEn(n).tipo != ModeloResultados::TipoFila::Web);

    // Y si el usuario la apaga, no sale.
    m.establecer(buscar(QStringLiteral("toll"), false), QStringLiteral("toll"));
    for (int n = 0; n < m.rowCount(); ++n)
        QVERIFY(m.filaEn(n).tipo != ModeloResultados::TipoFila::Web);
}

void PruebaLista::enModoPatronLaCabeceraLlevaElTotal() {
    ModeloResultados m;
    m.establecer(buscar(QStringLiteral("*.sql")), QStringLiteral("*.sql"));

    QVERIFY(m.filaEn(0).tipo == ModeloResultados::TipoFila::Cabecera);
    QCOMPARE(m.filaEn(0).titulo, QStringLiteral("Patrón *.sql"));
    // "3 coincidencias · 15 KB"
    QVERIFY2(m.filaEn(0).detalle.startsWith(QStringLiteral("3 coincidencias")),
             qPrintable(m.filaEn(0).detalle));
    QVERIFY2(m.filaEn(0).detalle.contains(QStringLiteral("KB"), Qt::CaseInsensitive),
             qPrintable(m.filaEn(0).detalle));
}

void PruebaLista::cuandoNoHayNadaLoDiceSinJerga() {
    ModeloResultados m;
    m.establecer(buscar(QStringLiteral("zzzzzz")), QStringLiteral("zzzzzz"));

    QVERIFY(m.rowCount() > 0);
    QVERIFY(m.filaEn(0).tipo == ModeloResultados::TipoFila::Vacio);
    QVERIFY(!m.sePuedeElegir(0));

    // El texto es para una persona, no para un programador.
    const QString texto = m.filaEn(0).titulo;
    for (const char* jerga : {"SQL", "GLOB", "FTS", "índice", "indice", "error",
                              "consulta", "null"})
        QVERIFY2(!texto.contains(QLatin1String(jerga), Qt::CaseInsensitive),
                 qPrintable(texto));
}

// Un numero no se escribe igual en todas partes, y esto lo lee gente de todas
// partes: 1.284.617 en Espana, 1,284,617 en Estados Unidos, 1 284 617 en
// Francia. Antes estaba escrito a mano de una sola manera.
void PruebaLista::losNumerosSalenComoEnCadaPais() {
    // Se guarda lo que habia puesto y se devuelve al salir. Dejarlo en «auto»
    // seria dejarlo en el idioma del equipo, y entonces lo que rompe no es esta
    // prueba sino la siguiente.
    const QString region = Formato::region();
    Formato::establecerRegion(QStringLiteral("es-ES"));
    QCOMPARE(comoNumero(1284617), QStringLiteral("1.284.617"));
    QCOMPARE(comoTamano(qint64(2.1 * 1024 * 1024)), QStringLiteral("2,1 MB"));

    Formato::establecerRegion(QStringLiteral("en-US"));
    QCOMPARE(comoNumero(1284617), QStringLiteral("1,284,617"));
    QCOMPARE(comoTamano(qint64(2.1 * 1024 * 1024)), QStringLiteral("2.1 MB"));

    // Los pequenos se leen igual en los dos.
    QCOMPARE(comoNumero(7), QStringLiteral("7"));
    QCOMPARE(comoNumero(999), QStringLiteral("999"));
    QCOMPARE(comoTamano(0), QStringLiteral("0 bytes"));
    QVERIFY(comoTamano(-1).isEmpty());

    Formato::establecerRegion(region);
}

// Y «hace 6 dias» se dice en el idioma de la ventana, que es cosa distinta del
// pais: se puede tener Lemon en ingles viviendo en Espana.
void PruebaLista::lasFechasSalenEnSuIdioma() {
    const QDateTime ahora = QDateTime::currentDateTimeUtc();
    const QString idioma = Textos::idioma();
    const QString region = Formato::region();

    Textos::establecerIdioma(QStringLiteral("es"));
    QCOMPARE(comoFecha(ahora.addSecs(-30)), QStringLiteral("hace un instante"));
    QCOMPARE(comoFecha(ahora.addSecs(-60 * 25)), QStringLiteral("hace 25 min"));
    QCOMPARE(comoFecha(ahora.addSecs(-60 * 60 * 2)), QStringLiteral("hace 2 h"));
    QCOMPARE(comoFecha(ahora.addDays(-1).addSecs(-60)), QStringLiteral("ayer"));
    QCOMPARE(comoFecha(ahora.addDays(-6)), QString::fromUtf8("hace 6 d\u00edas"));
    // Uno solo no lleva la s: eso sale de la regla de plural, no de pegarla.
    QCOMPARE(comoFecha(ahora.addDays(-2).addSecs(-60)), QString::fromUtf8("hace 2 d\u00edas"));

    Textos::establecerIdioma(QStringLiteral("en"));
    QCOMPARE(comoFecha(ahora.addSecs(-30)), QStringLiteral("just now"));
    QCOMPARE(comoFecha(ahora.addDays(-1).addSecs(-60)), QStringLiteral("yesterday"));
    QCOMPARE(comoFecha(ahora.addDays(-6)), QStringLiteral("6 days ago"));

    // Lo viejo se ensena con su fecha, y esa si sigue al pais.
    Formato::establecerRegion(QStringLiteral("es-ES"));
    QVERIFY(comoFecha(ahora.addDays(-60)).contains(QLatin1Char('/')));
    QVERIFY(comoFecha(QDateTime()).isEmpty());

    Formato::establecerRegion(region);
    Textos::establecerIdioma(idioma);
}

void PruebaLista::seDibujaElPanelDeDetalles() {
    const QString ruta = QStringLiteral(
        "C:\\Users\\gabriel\\AppData\\Local\\Programs\\Microsoft VS Code\\Code.exe");
    Entrada suelta;
    suelta.volumen = QStringLiteral("C:");
    suelta.ruta = ruta;
    suelta.nombre = QStringLiteral("Code.exe");
    suelta.extension = QStringLiteral("exe");
    suelta.tamano = 142 * KB;
    suelta.tipo = TipoEntrada::Archivo;
    suelta.ref = 900;
    suelta.refPadre = 5;
    QVERIFY(m_indice.anadirSuelta(suelta));

    const Tema tema = Tema::oscuro();
    QWidget fondo;
    fondo.setAutoFillBackground(true);
    QPalette paleta = fondo.palette();
    paleta.setColor(QPalette::Window, tema.solido);
    fondo.setPalette(paleta);
    fondo.resize(medida::detallesAncho,
                 medida::panelAlto - medida::pestanasAlto - medida::pieAlto - 2);

    PanelDetalles panel(m_indice, nullptr, nullptr, &fondo);
    panel.aplicarTema(tema);
    panel.resize(fondo.size());

    Resultado r;
    r.entrada = m_indice.porRuta(ruta);
    QVERIFY(!r.entrada.ruta.isEmpty());
    panel.mostrar(r);
    qApp->processEvents();

    const QString donde =
        QDir(QDir::tempPath()).filePath(QStringLiteral("lemon-detalle.png"));
    QVERIFY(fondo.grab().save(donde));
    qInfo("el panel de detalles: %s", qPrintable(donde));

    // Y lo que de verdad importa: que nada de dentro pida mas ancho del que
    // hay. Si lo pidiera, se veria cortado por la derecha.
    const QList<QWidget*> hijos = panel.findChildren<QWidget*>();
    for (QWidget* w : hijos) {
        if (!w->isVisible()) continue;
        QVERIFY2(w->minimumSizeHint().width() <= medida::detallesAncho,
                 qPrintable(QStringLiteral("%1 pide %2 px de ancho y solo hay %3")
                                .arg(QString::fromLatin1(w->metaObject()->className()))
                                .arg(w->minimumSizeHint().width())
                                .arg(medida::detallesAncho)));
    }
}

LEMON_PRUEBA(PruebaLista);

#include "tst_lista.moc"
