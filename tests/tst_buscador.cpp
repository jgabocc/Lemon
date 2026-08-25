// El motor de busqueda: que escribir devuelva lo correcto y en el orden bueno.
#include <QtTest>

#include "lemon/Buscador.h"
#include "lemon/Indice.h"
#include "prueba.h"

using namespace lemon;

namespace {

const int KB = 1024;

void anadir(Indice& i, const QString& ruta, bool carpeta, qint64 tamano, quint64 ref) {
    Entrada e;
    e.volumen = ruta.left(2);
    e.ruta = ruta;
    e.nombre = ruta.mid(ruta.lastIndexOf(QLatin1Char('\\')) + 1);
    const int punto = e.nombre.lastIndexOf(QLatin1Char('.'));
    if (punto > 0 && !carpeta) e.extension = e.nombre.mid(punto + 1).toLower();
    e.tamano = tamano;
    e.tipo = carpeta ? TipoEntrada::Carpeta : TipoEntrada::Archivo;
    e.ref = ref;
    e.refPadre = 5;
    QVERIFY(i.anadir(e));
}

QStringList nombresDe(const QList<Resultado>& filas) {
    QStringList n;
    for (const Resultado& r : filas) n.append(r.nombre());
    return n;
}

const Grupo* grupoDe(const Resultados& r, ClaseGrupo c) {
    for (const Grupo& g : r.grupos)
        if (g.clase == c) return &g;
    return nullptr;
}

}  // namespace

class PruebaBuscador : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void encuentraPorNombre();
    void encuentraPorRuta();
    void noDistingueMayusculasNiAcentos();
    void elOrdenSigueLaCalidadDeLaCoincidencia();
    void desempataPorUsoReciente();
    void desempataPorFrecuencia();
    void separaAplicacionesCarpetasYArchivos();
    void puedeMostrarPrimeroLasAplicaciones();
    void limitaYCuenta();
    void cuentaBienCuandoNoCabenTodos();
    void ordenAlternativo();
    void sinTextoEnsenaFavoritosYRecientes();
    void soloFavoritos();
    void buscaDentroDeLosArchivos();
    void sugerenciaWeb();
    void diceDondeResaltar();
    void unIndiceVacioNoRompeNada();

private:
    Indice m_indice;
    Buscador* m_buscador = nullptr;
    Resultados buscar(const QString& texto);
};

void PruebaBuscador::init() {
    QVERIFY(m_indice.abrir(QStringLiteral(":memory:")));
    QVERIFY(m_indice.comenzarLote());

    quint64 ref = 100;
    anadir(m_indice, QStringLiteral("D:\\Proyectos"), true, -1, ref++);
    anadir(m_indice, QStringLiteral("D:\\Proyectos\\atsol"), true, -1, ref++);
    anadir(m_indice, QStringLiteral("D:\\Proyectos\\atsol\\scripts"), true, -1, ref++);
    anadir(m_indice, QStringLiteral("D:\\Proyectos\\atsol\\toll"), true, -1, ref++);
    anadir(m_indice, QStringLiteral("D:\\Proyectos\\atsol\\toll\\notas.txt"), false,
           1 * KB, ref++);
    anadir(m_indice, QStringLiteral("D:\\Proyectos\\atsol\\scripts\\toll.sql"), false,
           2 * KB, ref++);
    anadir(m_indice, QStringLiteral("D:\\Proyectos\\atsol\\scripts\\toll-purga.sql"),
           false, 9 * KB, ref++);
    anadir(m_indice, QStringLiteral("D:\\Proyectos\\atsol\\scripts\\archivado-toll.sql"),
           false, 31 * KB, ref++);
    anadir(m_indice, QStringLiteral("D:\\Proyectos\\atsol\\scripts\\retoll.sql"), false,
           4 * KB, ref++);
    anadir(m_indice, QStringLiteral("C:\\Users\\gabriel\\Desktop\\garita-03.jpg"), false,
           2100 * KB, ref++);
    anadir(m_indice, QStringLiteral("C:\\Users\\gabriel\\Desktop\\otra cosa.txt"), false,
           5 * KB, ref++);
    QVERIFY(m_indice.terminarLote());

    Aplicacion vs;
    vs.nombre = QStringLiteral("Toll Manager (TMS)");
    vs.lanzador = QStringLiteral("app://tms");
    Aplicacion dbeaver;
    dbeaver.nombre = QStringLiteral("DBeaver");
    dbeaver.lanzador = QStringLiteral("app://dbeaver");
    QVERIFY(m_indice.reemplazarAplicaciones({vs, dbeaver}));

    m_buscador = new Buscador(m_indice);
    QVERIFY(m_buscador->recargar());
}

void PruebaBuscador::cleanup() {
    delete m_buscador;
    m_buscador = nullptr;
    m_indice.cerrar();
}

Resultados PruebaBuscador::buscar(const QString& texto) {
    Consulta c;
    c.texto = texto;
    c.limite = 50;
    c.sugerirWeb = false;
    return m_buscador->buscar(c);
}

void PruebaBuscador::encuentraPorNombre() {
    const Resultados r = buscar(QStringLiteral("toll"));
    const QStringList nombres = nombresDe(r.enOrden());

    QVERIFY(nombres.contains(QStringLiteral("toll.sql")));
    QVERIFY(nombres.contains(QStringLiteral("toll-purga.sql")));
    QVERIFY(nombres.contains(QStringLiteral("archivado-toll.sql")));
    QVERIFY(nombres.contains(QStringLiteral("retoll.sql")));
    QVERIFY(nombres.contains(QStringLiteral("toll")));  // la carpeta
    QVERIFY(!nombres.contains(QStringLiteral("garita-03.jpg")));
}

void PruebaBuscador::encuentraPorRuta() {
    // "gabriel" no esta en ningun nombre, solo en la ruta.
    const Resultados r = buscar(QStringLiteral("gabriel"));
    const QStringList nombres = nombresDe(r.enOrden());
    QVERIFY(nombres.contains(QStringLiteral("garita-03.jpg")));
    QVERIFY(nombres.contains(QStringLiteral("otra cosa.txt")));

    for (const Resultado& x : r.enOrden())
        QVERIFY(x.como == Coincidencia::EnLaRuta);

    // Y lo que coincide por el nombre puntua mas que lo que solo coincide por
    // la ruta.
    const Resultados s = buscar(QStringLiteral("atsol"));
    const QList<Resultado> filas = s.enOrden();
    QVERIFY(!filas.isEmpty());
    QVERIFY(filas.first().como == Coincidencia::Exacta);
    QCOMPARE(filas.first().nombre(), QStringLiteral("atsol"));
}

void PruebaBuscador::noDistingueMayusculasNiAcentos() {
    QVERIFY(nombresDe(buscar(QStringLiteral("TOLL")).enOrden())
                .contains(QStringLiteral("toll.sql")));
    QVERIFY(nombresDe(buscar(QStringLiteral("ToLl")).enOrden())
                .contains(QStringLiteral("toll.sql")));
    QVERIFY(nombresDe(buscar(QString::fromUtf8("garíta")).enOrden())
                .contains(QStringLiteral("garita-03.jpg")));
    QVERIFY(nombresDe(buscar(QStringLiteral("GARITA")).enOrden())
                .contains(QStringLiteral("garita-03.jpg")));
}

void PruebaBuscador::elOrdenSigueLaCalidadDeLaCoincidencia() {
    const Resultados r = buscar(QStringLiteral("toll"));
    const Grupo* archivos = grupoDe(r, ClaseGrupo::Archivos);
    QVERIFY(archivos != nullptr);
    const QStringList nombres = nombresDe(archivos->filas);

    // Exacta > por el principio > por palabra > en cualquier parte.
    const int exacta = nombres.indexOf(QStringLiteral("toll.sql"));
    const int principio = nombres.indexOf(QStringLiteral("toll-purga.sql"));
    const int palabra = nombres.indexOf(QStringLiteral("archivado-toll.sql"));
    const int enMedio = nombres.indexOf(QStringLiteral("retoll.sql"));

    QVERIFY(exacta >= 0 && principio >= 0 && palabra >= 0 && enMedio >= 0);
    // "toll.sql" no es exacto ("toll" != "toll.sql"), pero empieza igual y es
    // el mas corto, asi que va delante.
    QVERIFY2(exacta < palabra, qPrintable(nombres.join(QLatin1String(", "))));
    QVERIFY2(principio < palabra, qPrintable(nombres.join(QLatin1String(", "))));
    QVERIFY2(palabra < enMedio, qPrintable(nombres.join(QLatin1String(", "))));

    // Y la carpeta que se llama exactamente "toll" gana en su grupo.
    const Grupo* carpetas = grupoDe(r, ClaseGrupo::Carpetas);
    QVERIFY(carpetas != nullptr);
    QCOMPARE(carpetas->filas.first().nombre(), QStringLiteral("toll"));
    QVERIFY(carpetas->filas.first().como == Coincidencia::Exacta);
}

void PruebaBuscador::desempataPorUsoReciente() {
    // Sin usos, manda la calidad de la coincidencia.
    QStringList antes = nombresDe(buscar(QStringLiteral("toll")).enOrden());

    // Se abre uno que estaba mas abajo y sube.
    const QString tarde =
        QStringLiteral("D:\\Proyectos\\atsol\\scripts\\archivado-toll.sql");
    QVERIFY(m_buscador->registrarApertura(tarde));

    // El resultado se guarda en una variable: grupoDe devuelve un puntero
    // dentro de el, y sobre un temporal apuntaria a memoria ya liberada.
    const Resultados r = buscar(QStringLiteral("toll"));
    const Grupo* archivos = grupoDe(r, ClaseGrupo::Archivos);
    QVERIFY(archivos != nullptr);
    const QStringList despues = nombresDe(archivos->filas);

    const int antesPos = antes.indexOf(QStringLiteral("archivado-toll.sql"));
    const int despuesPos = despues.indexOf(QStringLiteral("archivado-toll.sql"));
    QVERIFY(despuesPos >= 0);
    QVERIFY2(despuesPos < antesPos,
             qPrintable(QStringLiteral("%1 -> %2").arg(antesPos).arg(despuesPos)));
}

void PruebaBuscador::desempataPorFrecuencia() {
    const QString mucho = QStringLiteral("D:\\Proyectos\\atsol\\scripts\\retoll.sql");
    for (int n = 0; n < 20; ++n) QVERIFY(m_buscador->registrarApertura(mucho));

    const Resultados r = buscar(QStringLiteral("toll"));
    const Grupo* archivos = grupoDe(r, ClaseGrupo::Archivos);
    QVERIFY(archivos != nullptr);
    const QStringList nombres = nombresDe(archivos->filas);

    // Era el peor por coincidencia y ahora adelanta a los que coinciden por
    // palabra, aunque no llega a superar al que coincide por el principio.
    QVERIFY2(nombres.indexOf(QStringLiteral("retoll.sql"))
                 < nombres.indexOf(QStringLiteral("archivado-toll.sql")),
             qPrintable(nombres.join(QLatin1String(", "))));
}

void PruebaBuscador::separaAplicacionesCarpetasYArchivos() {
    const Resultados r = buscar(QStringLiteral("toll"));

    const Grupo* apps = grupoDe(r, ClaseGrupo::Aplicaciones);
    const Grupo* carpetas = grupoDe(r, ClaseGrupo::Carpetas);
    const Grupo* archivos = grupoDe(r, ClaseGrupo::Archivos);
    QVERIFY(apps && carpetas && archivos);

    // Cada cosa en su grupo, sin mezclarse.
    for (const Resultado& x : apps->filas) QVERIFY(x.esAplicacion);
    for (const Resultado& x : carpetas->filas) {
        QVERIFY(!x.esAplicacion);
        QVERIFY(x.entrada.esCarpeta());
    }
    for (const Resultado& x : archivos->filas) {
        QVERIFY(!x.esAplicacion);
        QVERIFY(!x.entrada.esCarpeta());
    }
    QCOMPARE(apps->filas.size(), 1);
    QCOMPARE(apps->filas.first().nombre(), QStringLiteral("Toll Manager (TMS)"));

    // Y se puede pedir un solo tipo.
    Consulta soloCarpetas;
    soloCarpetas.texto = QStringLiteral("toll");
    soloCarpetas.aplicaciones = false;
    soloCarpetas.archivos = false;
    const Resultados s = m_buscador->buscar(soloCarpetas);
    QCOMPARE(s.grupos.size(), 1);
    QVERIFY(s.grupos.at(0).clase == ClaseGrupo::Carpetas);
}

void PruebaBuscador::puedeMostrarPrimeroLasAplicaciones() {
    Consulta c;
    c.texto = QStringLiteral("toll");
    c.aplicacionesPrimero = true;
    Resultados r = m_buscador->buscar(c);
    QVERIFY(r.grupos.at(0).clase == ClaseGrupo::Aplicaciones);

    c.aplicacionesPrimero = false;
    r = m_buscador->buscar(c);
    QVERIFY(r.grupos.at(0).clase != ClaseGrupo::Aplicaciones);
    QVERIFY(r.grupos.last().clase == ClaseGrupo::Aplicaciones);

    // Cambia el orden de los grupos, no lo que hay dentro.
    Consulta d = c;
    d.aplicacionesPrimero = true;
    QCOMPARE(m_buscador->buscar(d).total(), r.total());
}

void PruebaBuscador::limitaYCuenta() {
    Consulta c;
    c.texto = QStringLiteral("toll");
    c.limite = 2;
    const Resultados r = m_buscador->buscar(c);

    const Grupo* archivos = grupoDe(r, ClaseGrupo::Archivos);
    QVERIFY(archivos != nullptr);
    QCOMPARE(archivos->filas.size(), 2);
    // Los contadores de las pestanas cuentan todo, no solo lo que cabe.
    // Son cinco archivos: los cuatro que llevan "toll" en el nombre y
    // "notas.txt", que lo lleva en su carpeta.
    QCOMPARE(r.totalArchivos, 5);
    QCOMPARE(r.totalCarpetas, 1);
    QCOMPARE(r.totalAplicaciones, 1);
    QCOMPARE(r.total(), 7);
}

// El recuento del pie sigue siendo el de **todas** aunque no quepan.
//
// Buscar una letra casa con casi todo el disco y de todo eso se ensenan
// cuarenta. Para no construir seiscientos mil candidatos que se van a tirar, lo
// que no puede entrar se descarta con una cota barata —la clase manda de largo y
// el resto no pasa de cuarenta puntos— sin llegar a medirle la ruta.
//
// Pero **se cuenta igual**, porque el pie dice cuantas hay, no cuantas caben. Esa
// rama solo corre cuando el monticulo se llena, y el monticulo son doscientos:
// con el corpus normal de estas pruebas no se llega y no se probaria nada. Por
// eso aqui se meten seiscientos a mano.
void PruebaBuscador::cuentaBienCuandoNoCabenTodos() {
    constexpr int kCuantos = 600;
    QVERIFY(m_indice.comenzarLote());
    anadir(m_indice, QStringLiteral("D:\hondonada"), true, -1, 89999);
    for (int i = 0; i < kCuantos; ++i)
        anadir(m_indice,
               QStringLiteral("D:\hondonada\pieza-%1.bin")
                   .arg(i, 4, 10, QLatin1Char('0')),
               false, KB, 90000 + quint64(i));
    QVERIFY(m_indice.terminarLote());
    QVERIFY(m_buscador->recargar());

    Consulta c;
    c.texto = QStringLiteral("pieza");
    c.limite = 10;
    const Resultados r = m_buscador->buscar(c);

    const Grupo* archivos = grupoDe(r, ClaseGrupo::Archivos);
    QVERIFY(archivos != nullptr);
    QCOMPARE(archivos->filas.size(), 10);
    // Y este es el numero que se ensena: los seiscientos, no los diez.
    QCOMPARE(r.totalArchivos, kCuantos);

    // Lo mismo con una sola letra, que es el caso que motivo la cota: no hay
    // cajon de tres letras y se recorre el bloque entero.
    Consulta una;
    una.texto = QStringLiteral("z");
    una.limite = 10;
    const Resultados sola = m_buscador->buscar(una);
    // "hondonada" no lleva z y "pieza" si: los seiscientos, ni uno menos.
    QVERIFY2(sola.totalArchivos >= kCuantos,
             qPrintable(QStringLiteral("conto %1 y son al menos %2")
                            .arg(sola.totalArchivos)
                            .arg(kCuantos)));
}

void PruebaBuscador::ordenAlternativo() {
    Consulta c;
    c.texto = QStringLiteral("toll");
    c.aplicaciones = false;
    c.carpetas = false;
    c.orden = Orden::Tamano;
    const Resultados grande = m_buscador->buscar(c);
    const Grupo* porTamano = grupoDe(grande, ClaseGrupo::Archivos);
    QVERIFY(porTamano != nullptr);
    QCOMPARE(porTamano->filas.first().nombre(), QStringLiteral("archivado-toll.sql"));

    c.orden = Orden::Nombre;
    const Resultados alfabetico = m_buscador->buscar(c);
    const Grupo* porNombre = grupoDe(alfabetico, ClaseGrupo::Archivos);
    QVERIFY(porNombre != nullptr);
    QCOMPARE(porNombre->filas.first().nombre(), QStringLiteral("archivado-toll.sql"));
    // Y la lista entera va en orden, sin cablear como ordena cada idioma los
    // guiones y los puntos.
    for (int n = 1; n < porNombre->filas.size(); ++n)
        QVERIFY2(porNombre->filas.at(n - 1).nombre().localeAwareCompare(
                     porNombre->filas.at(n).nombre()) <= 0,
                 qPrintable(porNombre->filas.at(n).nombre()));
}

void PruebaBuscador::sinTextoEnsenaFavoritosYRecientes() {
    QVERIFY(m_indice.anadirFavorito(QStringLiteral("D:\\Proyectos\\atsol")));
    QVERIFY(m_indice.anadirFavorito(
        QStringLiteral("D:\\Proyectos\\atsol\\scripts\\toll.sql")));
    QVERIFY(m_buscador->registrarApertura(
        QStringLiteral("C:\\Users\\gabriel\\Desktop\\garita-03.jpg")));

    const Resultados r = buscar(QString());
    QVERIFY(r.sinTexto);
    QVERIFY(!r.sugerenciaWeb);

    const Grupo* favs = grupoDe(r, ClaseGrupo::Favoritos);
    QVERIFY(favs != nullptr);
    QCOMPARE(favs->filas.size(), 2);
    for (const Resultado& x : favs->filas) QVERIFY(x.favorito);

    const Grupo* recientes = grupoDe(r, ClaseGrupo::Recientes);
    QVERIFY(recientes != nullptr);
    QCOMPARE(recientes->filas.size(), 1);
    QCOMPARE(recientes->filas.first().nombre(), QStringLiteral("garita-03.jpg"));

    // Y se puede apagar.
    Consulta c;
    c.favoritosAlAbrir = false;
    const Resultados s = m_buscador->buscar(c);
    QVERIFY(s.grupos.isEmpty());
}

void PruebaBuscador::soloFavoritos() {
    QVERIFY(m_indice.anadirFavorito(
        QStringLiteral("D:\\Proyectos\\atsol\\scripts\\toll-purga.sql")));

    Consulta c;
    c.texto = QStringLiteral("toll");
    c.soloFavoritos = true;
    const Resultados r = m_buscador->buscar(c);

    QCOMPARE(r.enOrden().size(), 1);
    QCOMPARE(r.enOrden().first().nombre(), QStringLiteral("toll-purga.sql"));
    QVERIFY(r.enOrden().first().favorito);
}

void PruebaBuscador::buscaDentroDeLosArchivos() {
    const QString notas = QStringLiteral("D:\\Proyectos\\atsol\\toll\\notas.txt");
    QVERIFY(m_indice.indexarContenido(
        notas, QStringLiteral("revisar el toll gate de la garita norte")));
    QCOMPARE(m_indice.archivosConContenido(), 1);

    // Apagado, "gate" no aparece por ningun lado.
    Consulta c;
    c.texto = QStringLiteral("gate");
    c.contenido = false;
    QCOMPARE(m_buscador->buscar(c).total(), 0);

    // Encendido, sale el archivo que lo dice por dentro.
    c.contenido = true;
    const Resultados r = m_buscador->buscar(c);
    QCOMPARE(r.enOrden().size(), 1);
    QCOMPARE(r.enOrden().first().nombre(), QStringLiteral("notas.txt"));
    QVERIFY(r.enOrden().first().como == Coincidencia::EnElContenido);

    // Lo que coincide por el nombre puntua mas que lo que coincide por dentro.
    c.texto = QStringLiteral("toll");
    const Resultados s = m_buscador->buscar(c);
    QVERIFY(s.enOrden().first().como != Coincidencia::EnElContenido);
}

void PruebaBuscador::sugerenciaWeb() {
    Consulta c;
    c.texto = QStringLiteral("algo que no existe");
    c.sugerirWeb = true;
    QVERIFY(m_buscador->buscar(c).sugerenciaWeb);

    // Sin texto no hay nada que buscar en la web.
    c.texto.clear();
    QVERIFY(!m_buscador->buscar(c).sugerenciaWeb);

    // Y se puede apagar.
    c.texto = QStringLiteral("toll");
    c.sugerirWeb = false;
    QVERIFY(!m_buscador->buscar(c).sugerenciaWeb);
}

void PruebaBuscador::diceDondeResaltar() {
    const Resultados r = buscar(QStringLiteral("purga"));
    const QList<Resultado> filas = r.enOrden();
    QCOMPARE(filas.size(), 1);

    const Resultado& x = filas.first();
    QCOMPARE(x.nombre(), QStringLiteral("toll-purga.sql"));
    QCOMPARE(x.resalteDesde, 5);
    QCOMPARE(x.resalteLargo, 5);
    QCOMPARE(x.nombre().mid(x.resalteDesde, x.resalteLargo), QStringLiteral("purga"));

    // Con acentos el resalte se mide en caracteres, no en bytes.
    const Resultados s = buscar(QStringLiteral("03"));
    const QList<Resultado> otras = s.enOrden();
    QVERIFY(!otras.isEmpty());
    const Resultado& y = otras.first();
    QCOMPARE(y.nombre().mid(y.resalteDesde, y.resalteLargo), QStringLiteral("03"));
}

void PruebaBuscador::unIndiceVacioNoRompeNada() {
    Indice vacio;
    QVERIFY(vacio.abrir(QStringLiteral(":memory:")));
    Buscador b(vacio);
    QVERIFY(b.recargar());
    QCOMPARE(b.enMemoria(), 0);

    Consulta c;
    c.texto = QStringLiteral("lo que sea");
    const Resultados r = b.buscar(c);
    QCOMPARE(r.total(), 0);
    QVERIFY(r.grupos.isEmpty());

    c.texto = QStringLiteral("*.jpg");
    const Resultados p = b.buscar(c);
    QVERIFY(p.modoPatron);
    QCOMPARE(p.grupos.at(0).coincidencias, 0);
}

LEMON_PRUEBA(PruebaBuscador);

#include "tst_buscador.moc"
