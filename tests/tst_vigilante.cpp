// Los cambios en vivo: que el indice no se quede desactualizado.
//
// Casi todo se prueba con un volumen de mentira, que deja apuntar cambios como
// si los hubiera contado el diario. Al final hay una prueba contra el disco de
// verdad: crear un archivo y verlo aparecer en menos de un segundo.
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "lemon/Buscador.h"
#include "lemon/Escaner.h"
#include "lemon/Exclusiones.h"
#include "lemon/Indice.h"
#include "lemon/Vigilante.h"
#include "lemon/plataforma/Volumenes.h"
#include "prueba.h"

using namespace lemon;

namespace {

// Las razones del diario de Windows, tal como llegan.
constexpr quint32 kCreado = 0x00000100;
constexpr quint32 kBorrado = 0x00000200;
constexpr quint32 kNombreViejo = 0x00001000;
constexpr quint32 kNombreNuevo = 0x00002000;
constexpr quint32 kDatos = 0x00000002;
constexpr quint32 kDirectorio = 0x10;

CambioArchivo cambio(quint64 ref, quint64 refPadre, const QString& nombre,
                     quint32 razones, bool directorio = false) {
    CambioArchivo c;
    c.ref = ref;
    c.refPadre = refPadre;
    c.nombre = nombre;
    c.razones = razones;
    c.atributos = directorio ? kDirectorio : 0;
    return c;
}

}  // namespace

class PruebaVigilante : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void loNuevoAparece();
    void loBorradoDesaparece();
    void borrarUnaCarpetaSeLlevaLoDeDentro();
    void renombrarCambiaLaRutaDeTodoLoQueCuelga();
    void moverUnaCarpetaTambien();
    void loExcluidoNoEntra();
    void laPrimeraVezSoloSeApuntaPorDondeVa();
    void siElDiarioSeDesbordaHayQueRehacer();
    void siElDiarioEsOtroTambien();
    void unVolumenSinDiarioSeSabeYNoRompe();
    void seRecuerdaPorDondeIbaEntreArranques();
    void renombrarDiezMilArchivos();
    void loQueCambiaPorDentroSeApuntaParaReleer();
    void loQueSeBorraDejaDeEncontrarsePorDentro();
    void renombrarUnaCarpetaNoObligaAReleerla();
    void diezMilCambiosPorDentroNoFrenanLaVuelta();
    void enElDiscoDeVerdadApareceEnSeguida();

private:
    VolumenesFalsos m_volumenes;
    Indice m_indice;
    Vigilante* m_vigilante = nullptr;
    quint64 refDe(const QString& ruta) const;
};

void PruebaVigilante::init() {
    m_volumenes = VolumenesFalsos{};
    m_volumenes.anadirVolumen(QStringLiteral("D:"), QStringLiteral("Trabajo"));
    m_volumenes.anadirArchivo(QStringLiteral("D:\\Proyectos\\atsol\\uno.sql"), 1024);
    m_volumenes.anadirArchivo(QStringLiteral("D:\\Proyectos\\atsol\\dos.sql"), 2048);
    m_volumenes.anadirCarpeta(QStringLiteral("D:\\Proyectos\\viejo"));
    m_volumenes.anadirArchivo(QStringLiteral("D:\\Proyectos\\viejo\\a.txt"), 10);
    m_volumenes.anadirArchivo(QStringLiteral("D:\\Proyectos\\viejo\\b.txt"), 20);

    QVERIFY(m_indice.abrir(QStringLiteral(":memory:")));
    Escaner e(m_indice, m_volumenes);
    QVERIFY(e.escanearVolumen(QStringLiteral("D:")));

    m_vigilante = new Vigilante(m_indice, m_volumenes);
    // La primera pasada solo apunta por dónde va el diario.
    m_vigilante->revisar(QStringLiteral("D:"));
}

void PruebaVigilante::cleanup() {
    delete m_vigilante;
    m_vigilante = nullptr;
    m_indice.cerrar();
}

quint64 PruebaVigilante::refDe(const QString& ruta) const {
    return m_indice.porRuta(ruta).ref;
}

void PruebaVigilante::loNuevoAparece() {
    const quint64 carpeta = refDe(QStringLiteral("D:\\Proyectos\\atsol"));
    QVERIFY(carpeta != 0);

    m_volumenes.anotarCambio(QStringLiteral("D:"),
                             cambio(9001, carpeta, QStringLiteral("tres.sql"), kCreado));

    QSignalSpy espia(m_vigilante, &Vigilante::huboCambios);
    const ResumenDeCambios r = m_vigilante->revisar(QStringLiteral("D:"));

    QCOMPARE(r.anadidos, 1);
    QCOMPARE(espia.count(), 1);

    const Entrada e = m_indice.porRuta(QStringLiteral("D:\\Proyectos\\atsol\\tres.sql"));
    QCOMPARE(e.nombre, QStringLiteral("tres.sql"));
    QCOMPARE(e.extension, QStringLiteral("sql"));
    QVERIFY(!e.esCarpeta());
}

void PruebaVigilante::loBorradoDesaparece() {
    const QString ruta = QStringLiteral("D:\\Proyectos\\atsol\\uno.sql");
    const quint64 ref = refDe(ruta);
    QVERIFY(ref != 0);

    m_volumenes.anotarCambio(
        QStringLiteral("D:"),
        cambio(ref, refDe(QStringLiteral("D:\\Proyectos\\atsol")),
               QStringLiteral("uno.sql"), kBorrado));

    const ResumenDeCambios r = m_vigilante->revisar(QStringLiteral("D:"));
    QCOMPARE(r.borrados, 1);
    QVERIFY(m_indice.porRuta(ruta).ruta.isEmpty());
    // Y lo de al lado sigue estando.
    QVERIFY(!m_indice.porRuta(QStringLiteral("D:\\Proyectos\\atsol\\dos.sql")).ruta.isEmpty());
}

void PruebaVigilante::borrarUnaCarpetaSeLlevaLoDeDentro() {
    const QString carpeta = QStringLiteral("D:\\Proyectos\\viejo");
    const quint64 ref = refDe(carpeta);
    QVERIFY(ref != 0);

    m_volumenes.anotarCambio(
        QStringLiteral("D:"),
        cambio(ref, refDe(QStringLiteral("D:\\Proyectos")), QStringLiteral("viejo"),
               kBorrado, /*directorio=*/true));

    const ResumenDeCambios r = m_vigilante->revisar(QStringLiteral("D:"));
    // La carpeta y sus dos archivos.
    QCOMPARE(r.borrados, 3);
    QVERIFY(m_indice.porRuta(carpeta).ruta.isEmpty());
    QVERIFY(m_indice.porRuta(carpeta + QStringLiteral("\\a.txt")).ruta.isEmpty());
    QVERIFY(m_indice.porRuta(carpeta + QStringLiteral("\\b.txt")).ruta.isEmpty());
}

void PruebaVigilante::renombrarCambiaLaRutaDeTodoLoQueCuelga() {
    const quint64 ref = refDe(QStringLiteral("D:\\Proyectos\\viejo"));
    const quint64 padre = refDe(QStringLiteral("D:\\Proyectos"));

    // El diario cuenta primero el nombre viejo y luego el nuevo; el viejo se
    // ignora a proposito.
    m_volumenes.anotarCambio(QStringLiteral("D:"),
                             cambio(ref, padre, QStringLiteral("viejo"), kNombreViejo, true));
    m_volumenes.anotarCambio(QStringLiteral("D:"),
                             cambio(ref, padre, QStringLiteral("nuevo"), kNombreNuevo, true));

    const ResumenDeCambios r = m_vigilante->revisar(QStringLiteral("D:"));
    QVERIFY(r.renombrados > 0);

    // La carpeta ya no esta donde estaba.
    QVERIFY(m_indice.porRuta(QStringLiteral("D:\\Proyectos\\viejo")).ruta.isEmpty());
    const Entrada carpeta = m_indice.porRuta(QStringLiteral("D:\\Proyectos\\nuevo"));
    QCOMPARE(carpeta.nombre, QStringLiteral("nuevo"));
    QVERIFY(carpeta.esCarpeta());

    // Y lo de dentro se fue con ella, sin volver a mirar el disco.
    QVERIFY(!m_indice.porRuta(QStringLiteral("D:\\Proyectos\\nuevo\\a.txt")).ruta.isEmpty());
    QVERIFY(!m_indice.porRuta(QStringLiteral("D:\\Proyectos\\nuevo\\b.txt")).ruta.isEmpty());
    QVERIFY(m_indice.porRuta(QStringLiteral("D:\\Proyectos\\viejo\\a.txt")).ruta.isEmpty());
}

void PruebaVigilante::moverUnaCarpetaTambien() {
    const quint64 ref = refDe(QStringLiteral("D:\\Proyectos\\viejo"));
    const quint64 otraCarpeta = refDe(QStringLiteral("D:\\Proyectos\\atsol"));

    // Mover es lo mismo que renombrar, pero cambiando de padre.
    m_volumenes.anotarCambio(QStringLiteral("D:"),
                             cambio(ref, otraCarpeta, QStringLiteral("viejo"),
                                    kNombreNuevo, true));

    const ResumenDeCambios r = m_vigilante->revisar(QStringLiteral("D:"));
    QVERIFY(r.renombrados > 0);
    QVERIFY(!m_indice.porRuta(QStringLiteral("D:\\Proyectos\\atsol\\viejo")).ruta.isEmpty());
    QVERIFY(!m_indice.porRuta(QStringLiteral("D:\\Proyectos\\atsol\\viejo\\a.txt"))
                 .ruta.isEmpty());
}

void PruebaVigilante::loExcluidoNoEntra() {
    Exclusiones reglas;
    QVERIFY(reglas.anadirPatron(QStringLiteral("*.tmp")));
    m_vigilante->establecerExclusiones(reglas);

    const quint64 carpeta = refDe(QStringLiteral("D:\\Proyectos\\atsol"));
    m_volumenes.anotarCambio(QStringLiteral("D:"),
                             cambio(9100, carpeta, QStringLiteral("basura.tmp"), kCreado));
    m_volumenes.anotarCambio(QStringLiteral("D:"),
                             cambio(9101, carpeta, QStringLiteral("bueno.sql"), kCreado));

    const ResumenDeCambios r = m_vigilante->revisar(QStringLiteral("D:"));
    QCOMPARE(r.anadidos, 1);
    QVERIFY(m_indice.porRuta(QStringLiteral("D:\\Proyectos\\atsol\\basura.tmp"))
                .ruta.isEmpty());
    QVERIFY(!m_indice.porRuta(QStringLiteral("D:\\Proyectos\\atsol\\bueno.sql"))
                 .ruta.isEmpty());
}

void PruebaVigilante::laPrimeraVezSoloSeApuntaPorDondeVa() {
    // Un indice recien hecho no tiene que procesar todo el diario: lo de antes
    // ya esta dentro por el escaneo.
    Indice otro;
    QVERIFY(otro.abrir(QStringLiteral(":memory:")));
    Escaner e(otro, m_volumenes);
    QVERIFY(e.escanearVolumen(QStringLiteral("D:")));

    m_volumenes.anotarCambio(
        QStringLiteral("D:"),
        cambio(9200, 5, QStringLiteral("da-igual.txt"), kCreado));

    Vigilante v(otro, m_volumenes);
    const ResumenDeCambios r = v.revisar(QStringLiteral("D:"));
    QCOMPARE(r.total(), 0);
    QVERIFY(!r.huboQueRehacer);
    // Pero ya queda apuntado por donde iba.
    QVERIFY(!otro.meta(QStringLiteral("usn.D:")).isEmpty());
}

void PruebaVigilante::siElDiarioSeDesbordaHayQueRehacer() {
    // Se apunta un cambio para que el USN guardado avance.
    m_volumenes.anotarCambio(
        QStringLiteral("D:"),
        cambio(9300, refDe(QStringLiteral("D:\\Proyectos")), QStringLiteral("x.txt"),
               kCreado));
    m_vigilante->revisar(QStringLiteral("D:"));

    // Y ahora el diario da la vuelta: lo de en medio ya no se puede leer.
    m_volumenes.desbordarDiario(QStringLiteral("D:"), 9999);

    QSignalSpy espia(m_vigilante, &Vigilante::hayQueRehacer);
    const ResumenDeCambios r = m_vigilante->revisar(QStringLiteral("D:"));

    QVERIFY(r.huboQueRehacer);
    QCOMPARE(espia.count(), 1);
    QCOMPARE(espia.at(0).at(0).toString(), QStringLiteral("D:"));
}

void PruebaVigilante::siElDiarioEsOtroTambien() {
    m_indice.establecerMeta(QStringLiteral("diario.D:"), QStringLiteral("777"));

    QSignalSpy espia(m_vigilante, &Vigilante::hayQueRehacer);
    const ResumenDeCambios r = m_vigilante->revisar(QStringLiteral("D:"));

    QVERIFY(r.huboQueRehacer);
    QCOMPARE(espia.count(), 1);
    // Y queda apuntado el nuevo, para no repetirlo en bucle.
    QCOMPARE(m_indice.meta(QStringLiteral("diario.D:")), QStringLiteral("1"));
}

void PruebaVigilante::unVolumenSinDiarioSeSabeYNoRompe() {
    QVERIFY(m_vigilante->tieneDiario(QStringLiteral("D:")));
    QVERIFY(m_vigilante->volumenesSinDiario().isEmpty());

    m_volumenes.quitarDiario(QStringLiteral("D:"));
    QVERIFY(!m_vigilante->tieneDiario(QStringLiteral("D:")));
    QCOMPARE(m_vigilante->volumenesSinDiario(), QStringList{QStringLiteral("D:")});

    // Y revisar no hace nada raro, solo no encuentra nada.
    const ResumenDeCambios r = m_vigilante->revisar(QStringLiteral("D:"));
    QCOMPARE(r.total(), 0);
    QVERIFY(!r.huboQueRehacer);
}

void PruebaVigilante::seRecuerdaPorDondeIbaEntreArranques() {
    const quint64 carpeta = refDe(QStringLiteral("D:\\Proyectos\\atsol"));
    m_volumenes.anotarCambio(QStringLiteral("D:"),
                             cambio(9400, carpeta, QStringLiteral("antes.sql"), kCreado));

    const ResumenDeCambios primera = m_vigilante->revisar(QStringLiteral("D:"));
    QCOMPARE(primera.anadidos, 1);

    // Volver a revisar sin que pase nada no repite el trabajo.
    const ResumenDeCambios segunda = m_vigilante->revisar(QStringLiteral("D:"));
    QCOMPARE(segunda.total(), 0);

    // Un vigilante nuevo —como tras reiniciar— sigue por donde iba el otro.
    Vigilante otro(m_indice, m_volumenes);
    QCOMPARE(otro.revisar(QStringLiteral("D:")).total(), 0);

    m_volumenes.anotarCambio(QStringLiteral("D:"),
                             cambio(9401, carpeta, QStringLiteral("despues.sql"), kCreado));
    QCOMPARE(otro.revisar(QStringLiteral("D:")).anadidos, 1);
}

// El criterio de la fase: renombrar una carpeta con diez mil archivos y que las
// rutas queden bien, sin volver a mirar el disco.
void PruebaVigilante::renombrarDiezMilArchivos() {
    VolumenesFalsos v;
    v.anadirVolumen(QStringLiteral("E:"));
    v.anadirCarpeta(QStringLiteral("E:\\grande"));
    for (int n = 0; n < 10000; ++n)
        v.anadirArchivo(QStringLiteral("E:\\grande\\archivo-%1.dat").arg(n), n);

    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    Escaner e(i, v);
    QVERIFY(e.escanearVolumen(QStringLiteral("E:")));
    QCOMPARE(i.contarEnVolumen(QStringLiteral("E:")), 10002);  // raiz + carpeta + 10000

    Vigilante vig(i, v);
    vig.revisar(QStringLiteral("E:"));  // apuntar por donde va

    const quint64 ref = i.porRuta(QStringLiteral("E:\\grande")).ref;
    const quint64 raiz = i.porRuta(QStringLiteral("E:\\")).ref;
    v.anotarCambio(QStringLiteral("E:"),
                   cambio(ref, raiz, QStringLiteral("enorme"), kNombreNuevo, true));

    QElapsedTimer reloj;
    reloj.start();
    const ResumenDeCambios r = vig.revisar(QStringLiteral("E:"));
    const qint64 ms = reloj.elapsed();

    qInfo("renombrar una carpeta con 10 000 archivos: %lld ms, %d rutas cambiadas", ms,
          r.renombrados);
    QCOMPARE(r.renombrados, 10001);  // la carpeta y sus diez mil archivos

    // Todas las rutas quedaron bien.
    QVERIFY(i.porRuta(QStringLiteral("E:\\grande")).ruta.isEmpty());
    QVERIFY(!i.porRuta(QStringLiteral("E:\\enorme")).ruta.isEmpty());
    QVERIFY(!i.porRuta(QStringLiteral("E:\\enorme\\archivo-0.dat")).ruta.isEmpty());
    QVERIFY(!i.porRuta(QStringLiteral("E:\\enorme\\archivo-9999.dat")).ruta.isEmpty());
    QVERIFY(i.porRuta(QStringLiteral("E:\\grande\\archivo-500.dat")).ruta.isEmpty());
    // Y no se perdio ni se duplico nada.
    QCOMPARE(i.contarEnVolumen(QStringLiteral("E:")), 10002);

    // Con esto se puede seguir buscando.
    Buscador b(i);
    QVERIFY(b.recargar());
    Consulta c;
    c.texto = QStringLiteral("archivo-777.dat");
    c.limite = 5;
    const QList<Resultado> filas = b.buscar(c).enOrden();
    QVERIFY(!filas.isEmpty());
    QCOMPARE(filas.first().entrada.ruta, QStringLiteral("E:\\enorme\\archivo-777.dat"));
}

// El otro criterio de la fase: descargar un archivo y verlo aparecer en la
// busqueda en menos de un segundo. Aqui se crea a mano, que es lo mismo para
// el diario del volumen.
// Editar un archivo cuyo texto ya estaba guardado deja ese texto viejo. Hasta
// que alguien lo relea, se encuentra por una frase que ya borraste.
void PruebaVigilante::loQueCambiaPorDentroSeApuntaParaReleer() {
    const QString ruta = QStringLiteral("D:\\Proyectos\\atsol\\uno.sql");
    QVERIFY(m_indice.indexarContenido(ruta, QStringLiteral("select presupuesto")));

    m_volumenes.anotarCambio(
        QStringLiteral("D:"),
        cambio(refDe(ruta), refDe(QStringLiteral("D:\\Proyectos\\atsol")),
               QStringLiteral("uno.sql"), kDatos));

    const ResumenDeCambios r = m_vigilante->revisar(QStringLiteral("D:"));
    QCOMPARE(r.porReleer, 1);
    QCOMPARE(m_indice.loQueHayQueReleer(), QStringList{ruta});

    // Guardar diez veces seguidas deja un solo apunte, no diez.
    for (int i = 0; i < 10; ++i)
        m_volumenes.anotarCambio(
            QStringLiteral("D:"),
            cambio(refDe(ruta), refDe(QStringLiteral("D:\\Proyectos\\atsol")),
                   QStringLiteral("uno.sql"), kDatos));
    m_vigilante->revisar(QStringLiteral("D:"));
    QCOMPARE(m_indice.cuantoFaltaPorReleer(), 1);

    // Y lo de al lado, que nadie toco, no se relee porque si.
    QVERIFY(!m_indice.loQueHayQueReleer().contains(
        QStringLiteral("D:\\Proyectos\\atsol\\dos.sql")));
}

// Borrar una carpeta se lleva el texto de todo lo que colgaba. Si no, se sigue
// encontrando por una frase de un archivo que ya no existe.
void PruebaVigilante::loQueSeBorraDejaDeEncontrarsePorDentro() {
    const QString carpeta = QStringLiteral("D:\\Proyectos\\viejo");
    QVERIFY(m_indice.indexarContenido(carpeta + QStringLiteral("\\a.txt"),
                                      QStringLiteral("actas del jueves")));
    QVERIFY(m_indice.indexarContenido(carpeta + QStringLiteral("\\b.txt"),
                                      QStringLiteral("actas del viernes")));
    QCOMPARE(m_indice.buscarEnContenido(QStringLiteral("actas"), 10).size(), 2);

    m_volumenes.anotarCambio(
        QStringLiteral("D:"),
        cambio(refDe(carpeta), refDe(QStringLiteral("D:\\Proyectos")),
               QStringLiteral("viejo"), kBorrado, /*directorio=*/true));
    m_vigilante->revisar(QStringLiteral("D:"));

    QVERIFY(m_indice.buscarEnContenido(QStringLiteral("actas"), 10).isEmpty());
    QCOMPARE(m_indice.archivosConContenido(), 0);
}

// Renombrar no cambia lo que dicen los archivos: el texto se muda con ellos en
// vez de volver a abrirlos uno por uno.
void PruebaVigilante::renombrarUnaCarpetaNoObligaAReleerla() {
    const QString vieja = QStringLiteral("D:\\Proyectos\\viejo");
    QVERIFY(m_indice.indexarContenido(vieja + QStringLiteral("\\a.txt"),
                                      QStringLiteral("actas del jueves")));

    const quint64 ref = refDe(vieja);
    const quint64 padre = refDe(QStringLiteral("D:\\Proyectos"));
    m_volumenes.anotarCambio(
        QStringLiteral("D:"),
        cambio(ref, padre, QStringLiteral("viejo"), kNombreViejo, true));
    m_volumenes.anotarCambio(
        QStringLiteral("D:"),
        cambio(ref, padre, QStringLiteral("nuevo"), kNombreNuevo, true));
    m_vigilante->revisar(QStringLiteral("D:"));

    // Se sigue encontrando por lo que dice, y ahora con su ruta nueva.
    const QStringList donde = m_indice.buscarEnContenido(QStringLiteral("actas"), 10);
    QCOMPARE(donde, QStringList{QStringLiteral("D:\\Proyectos\\nuevo\\a.txt")});
    // Sin releer nada: mover no cambia el texto.
    QCOMPARE(m_indice.cuantoFaltaPorReleer(), 0);
}

// El techo de esto: compilar un proyecto deja miles de archivos tocados en
// segundos, y la vuelta del diario tiene que seguir siendo corta.
//
// Solo se apunta la ruta. Abrir los archivos ahi mismo serian diez mil esperas
// de disco dentro de una funcion que se llama cada dos segundos.
void PruebaVigilante::diezMilCambiosPorDentroNoFrenanLaVuelta() {
    VolumenesFalsos v;
    v.anadirVolumen(QStringLiteral("E:"));
    v.anadirCarpeta(QStringLiteral("E:\\grande"));
    for (int n = 0; n < 10000; ++n)
        v.anadirArchivo(QStringLiteral("E:\\grande\\archivo-%1.txt").arg(n), 100);

    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    Escaner e(i, v);
    QVERIFY(e.escanearVolumen(QStringLiteral("E:")));

    // Todos con su texto ya leido: si no lo tuvieran, no habria nada que
    // releer y la prueba no mediria nada.
    QVERIFY(i.comenzarTransaccion());
    for (int n = 0; n < 10000; ++n)
        i.indexarContenido(QStringLiteral("E:\\grande\\archivo-%1.txt").arg(n),
                           QStringLiteral("linea %1").arg(n));
    QVERIFY(i.confirmarTransaccion());

    Vigilante vig(i, v);
    vig.revisar(QStringLiteral("E:"));  // apuntar por donde va

    const quint64 carpeta = i.porRuta(QStringLiteral("E:\\grande")).ref;
    for (int n = 0; n < 10000; ++n)
        v.anotarCambio(QStringLiteral("E:"),
                       cambio(i.porRuta(QStringLiteral("E:\\grande\\archivo-%1.txt").arg(n)).ref,
                              carpeta, QStringLiteral("archivo-%1.txt").arg(n), kDatos));

    QElapsedTimer reloj;
    reloj.start();
    const ResumenDeCambios r = vig.revisar(QStringLiteral("E:"));
    const qint64 ms = reloj.elapsed();

    QCOMPARE(r.porReleer, 10000);
    QCOMPARE(i.cuantoFaltaPorReleer(), 10000);
    qInfo("apuntar 10000 archivos cambiados por dentro: %lld ms", ms);
    QVERIFY2(ms < 2000, qPrintable(QStringLiteral("tardo %1 ms").arg(ms)));
}

void PruebaVigilante::enElDiscoDeVerdadApareceEnSeguida() {
    auto volumenes = crearVolumenes();
    QVERIFY(volumenes != nullptr);

    // Una carpeta temporal en un volumen que sirva.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString carpeta = QDir::toNativeSeparators(QDir(dir.path()).absolutePath());
    const QString letra = carpeta.left(2).toUpper();

    auto sonda = volumenes->abrir(letra);
    if (!sonda || !sonda->estadoDelDiario().existe)
        QSKIP("esta unidad no tiene diario de cambios que leer");
    if (!sonda->recorrerTablaMaestra([](const RegistroArchivo&) { return false; }))
        QSKIP("leer el diario necesita permisos de administrador; lanza las pruebas "
              "elevado");

    // Un indice con solo esa carpeta dentro, para no escanear el disco entero.
    QTemporaryDir carpetaBase;
    QVERIFY(carpetaBase.isValid());
    Indice i;
    QVERIFY(i.abrir(carpetaBase.filePath(QStringLiteral("vivo.db"))));

    // Se mete la carpeta a mano, con su referencia de verdad, que es lo que el
    // vigilante necesita para saber donde cuelga lo nuevo.
    const QFileInfo info(carpeta);
    QVERIFY(info.exists());

    Escaner e(i, *volumenes);
    QElapsedTimer reloj;
    reloj.start();
    QVERIFY2(e.escanearVolumen(letra), qPrintable(letra));
    qInfo("escanear %s para la prueba en vivo: %lld ms", qPrintable(letra),
          reloj.elapsed());
    QVERIFY(!i.porRuta(carpeta).ruta.isEmpty());

    Vigilante v(i, *volumenes);
    v.revisar(letra);  // apuntar por donde va el diario

    // Y ahora aparece un archivo nuevo, como una descarga.
    const QString nuevo = QDir(carpeta).filePath(QStringLiteral("recien-descargado.dat"));
    {
        QFile f(nuevo);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QByteArray(4096, 'x'));
        f.close();
    }

    // Se le da un momento al sistema para apuntarlo en su diario, y se mira.
    reloj.restart();
    bool encontrado = false;
    while (reloj.elapsed() < 3000 && !encontrado) {
        v.revisar(letra);
        encontrado = !i.porRuta(QDir::toNativeSeparators(nuevo)).ruta.isEmpty();
        if (!encontrado) QTest::qWait(50);
    }
    const qint64 ms = reloj.elapsed();

    qInfo("el archivo nuevo aparecio en %lld ms", ms);
    QVERIFY2(encontrado, "el archivo nuevo no llego al indice");
    QVERIFY2(ms < 1000, qPrintable(QStringLiteral("tardo %1 ms").arg(ms)));

    // Y se puede encontrar buscandolo.
    Buscador b(i);
    QVERIFY(b.recargar());
    Consulta c;
    c.texto = QStringLiteral("recien-descargado");
    const QList<Resultado> filas = b.buscar(c).enOrden();
    QVERIFY(!filas.isEmpty());
    QCOMPARE(filas.first().entrada.nombre, QStringLiteral("recien-descargado.dat"));
    QVERIFY(filas.first().entrada.tamano == 4096);

    // Y al borrarlo, desaparece.
    QVERIFY(QFile::remove(nuevo));
    reloj.restart();
    bool desaparecio = false;
    while (reloj.elapsed() < 3000 && !desaparecio) {
        v.revisar(letra);
        desaparecio = i.porRuta(QDir::toNativeSeparators(nuevo)).ruta.isEmpty();
        if (!desaparecio) QTest::qWait(50);
    }
    QVERIFY2(desaparecio, "el archivo borrado sigue en el indice");
    qInfo("y desaparecio en %lld ms", reloj.elapsed());
}

LEMON_PRUEBA(PruebaVigilante);

#include "tst_vigilante.moc"
