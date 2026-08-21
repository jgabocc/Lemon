// Lo que Lemon enseña cuando no le has escrito nada, y los nombres cortos.
//
// Tres cosas que van juntas porque se ven a la vez:
//
//   - un favorito se puede llamar como uno quiera y encontrarlo por ese nombre
//   - una cuenta escrita en el buscador sale arriba, sin quitar resultados
//   - al abrir sin escribir salen los favoritos primero y debajo lo último que
//     se estuvo haciendo, para que la ventana no aparezca en blanco
#include <QtTest>

#include "lemon/Buscador.h"
#include "lemon/Indice.h"
#include "prueba.h"

using namespace lemon;

namespace {

void meter(Indice& i, const QString& ruta, bool carpeta, quint64 ref) {
    Entrada e;
    e.volumen = ruta.left(2);
    e.ruta = ruta;
    e.nombre = ruta.mid(ruta.lastIndexOf(QLatin1Char('\\')) + 1);
    e.tipo = carpeta ? TipoEntrada::Carpeta : TipoEntrada::Archivo;
    e.tamano = 1024;
    e.ref = ref;
    e.refPadre = 5;
    QVERIFY(i.anadirSuelta(e));
}

// ¿Sale esta ruta en el grupo que sea?
bool aparece(const Resultados& r, const QString& ruta) {
    for (const Grupo& g : r.grupos)
        for (const Resultado& f : g.filas)
            if (f.entrada.ruta == ruta) return true;
    return false;
}

const Grupo* grupoDe(const Resultados& r, ClaseGrupo clase) {
    for (const Grupo& g : r.grupos)
        if (g.clase == clase) return &g;
    return nullptr;
}

}  // namespace

class PruebaAtajosYFavoritos : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void unAliasEncuentraElFavorito();
    void elAliasSeDiceParaQueSeEntienda();
    void elAliasNoDuplicaLoQueYaSalia();
    void unAliasQueNoEsFavoritoNoEstorba();
    void seQuitanYSeCambian();

    void unaCuentaSaleArribaYNoQuitaResultados();
    void loQueSeCalculaQuedaApuntado();
    void nadaSeApuntaDosVecesSeguidas();

    void alAbrirSinEscribirSalenLosFavoritosYLoUltimo();
    void unComandoDeAntesSeReconoceComoTal();

private:
    Indice m_indice;
    Buscador* m_buscador = nullptr;
    Resultados buscar(const QString& texto);
};

void PruebaAtajosYFavoritos::init() {
    QVERIFY(m_indice.abrir(QStringLiteral(":memory:")));
    quint64 ref = 100;
    meter(m_indice, QStringLiteral("D:\\Proyectos\\TollSuite.IntegrationTests"), true,
          ref++);
    meter(m_indice, QStringLiteral("D:\\Proyectos\\otra cosa"), true, ref++);
    meter(m_indice, QStringLiteral("D:\\Documentos\\presupuesto.xlsx"), false, ref++);
    m_buscador = new Buscador(m_indice);
    m_buscador->recargar();
}

void PruebaAtajosYFavoritos::cleanup() {
    delete m_buscador;
    m_buscador = nullptr;
    m_indice.cerrar();
}

Resultados PruebaAtajosYFavoritos::buscar(const QString& texto) {
    Consulta c;
    c.texto = texto;
    c.limite = 20;
    c.sugerirWeb = false;
    return m_buscador->buscar(c);
}

// ── alias ───────────────────────────────────────────────────────────────────

void PruebaAtajosYFavoritos::unAliasEncuentraElFavorito() {
    const QString ruta = QStringLiteral("D:\\Proyectos\\TollSuite.IntegrationTests");
    QVERIFY(m_indice.anadirFavorito(ruta));
    QVERIFY(m_indice.ponerAlias(QStringLiteral("tolls"), ruta));

    // Escribir "tolls" no se parece en nada al nombre de la carpeta, y aun asi
    // la encuentra: para eso es el alias.
    QVERIFY(aparece(buscar(QStringLiteral("tolls")), ruta));
    // Y por el principio del alias tambien.
    QVERIFY(aparece(buscar(QStringLiteral("tol")), ruta));

    // Sin mayusculas ni acentos de por medio.
    QVERIFY(m_indice.ponerAlias(QString::fromUtf8("Diseño"), ruta));
    QVERIFY(aparece(buscar(QStringLiteral("diseno")), ruta));
}

void PruebaAtajosYFavoritos::elAliasSeDiceParaQueSeEntienda() {
    const QString ruta = QStringLiteral("D:\\Proyectos\\TollSuite.IntegrationTests");
    QVERIFY(m_indice.anadirFavorito(ruta));
    QVERIFY(m_indice.ponerAlias(QStringLiteral("tolls"), ruta));

    const Resultados r = buscar(QStringLiteral("tolls"));
    bool visto = false;
    for (const Grupo& g : r.grupos)
        for (const Resultado& f : g.filas)
            if (f.entrada.ruta == ruta) {
                // Si no se dijera, saldria algo que no se llama como lo escrito
                // y no se entenderia por que esta ahi.
                QCOMPARE(f.alias, QStringLiteral("tolls"));
                visto = true;
            }
    QVERIFY(visto);
}

void PruebaAtajosYFavoritos::elAliasNoDuplicaLoQueYaSalia() {
    const QString ruta = QStringLiteral("D:\\Proyectos\\TollSuite.IntegrationTests");
    QVERIFY(m_indice.anadirFavorito(ruta));
    // Un alias que se parece al nombre de verdad.
    QVERIFY(m_indice.ponerAlias(QStringLiteral("toll"), ruta));

    const Resultados r = buscar(QStringLiteral("toll"));
    int cuantas = 0;
    for (const Grupo& g : r.grupos)
        for (const Resultado& f : g.filas)
            if (f.entrada.ruta == ruta) ++cuantas;
    QCOMPARE(cuantas, 1);
}

void PruebaAtajosYFavoritos::unAliasQueNoEsFavoritoNoEstorba() {
    // Los alias son cosa de los favoritos, pero si queda uno colgado de algo
    // que ya no lo es, no puede romper la busqueda.
    const QString ruta = QStringLiteral("D:\\Proyectos\\otra cosa");
    QVERIFY(m_indice.ponerAlias(QStringLiteral("zzz"), ruta));
    const Resultados r = buscar(QStringLiteral("zzz"));
    QVERIFY(aparece(r, ruta));

    // Y buscar otra cosa no lo saca.
    QVERIFY(!aparece(buscar(QStringLiteral("presupuesto")), ruta));
}

void PruebaAtajosYFavoritos::seQuitanYSeCambian() {
    const QString ruta = QStringLiteral("D:\\Proyectos\\TollSuite.IntegrationTests");
    const QString otra = QStringLiteral("D:\\Proyectos\\otra cosa");
    QVERIFY(m_indice.ponerAlias(QStringLiteral("tolls"), ruta));
    QCOMPARE(m_indice.aliasDe(ruta), QStringList({QStringLiteral("tolls")}));

    // El mismo alias apuntando a otro sitio: se muda, no se duplica.
    QVERIFY(m_indice.ponerAlias(QStringLiteral("tolls"), otra));
    QVERIFY(m_indice.aliasDe(ruta).isEmpty());
    QCOMPARE(m_indice.aliasDe(otra), QStringList({QStringLiteral("tolls")}));
    QCOMPARE(m_indice.alias().size(), 1);

    QVERIFY(m_indice.quitarAlias(QStringLiteral("tolls")));
    QVERIFY(m_indice.alias().isEmpty());
    QVERIFY(!m_indice.quitarAlias(QStringLiteral("tolls")));

    // Uno en blanco no se guarda.
    QVERIFY(!m_indice.ponerAlias(QStringLiteral("   "), ruta));
}

// ── cuentas ─────────────────────────────────────────────────────────────────

void PruebaAtajosYFavoritos::unaCuentaSaleArribaYNoQuitaResultados() {
    const Resultados r = buscar(QStringLiteral("5*5"));
    QVERIFY(r.hayCuenta);
    QCOMPARE(r.cuenta, QStringLiteral("25"));

    QVERIFY(!r.grupos.isEmpty());
    QCOMPARE(r.grupos.first().clase, ClaseGrupo::Cuenta);
    QCOMPARE(r.grupos.first().filas.size(), 1);
    QCOMPARE(r.grupos.first().filas.first().nombre(), QStringLiteral("25"));
    // Debajo se ve la cuenta que se escribio, para saber de donde sale.
    QCOMPARE(r.grupos.first().filas.first().subtitulo, QStringLiteral("5*5"));

    // Y una busqueda normal no trae ninguna cuenta.
    QVERIFY(!buscar(QStringLiteral("presupuesto")).hayCuenta);
}

void PruebaAtajosYFavoritos::loQueSeCalculaQuedaApuntado() {
    QVERIFY(m_indice.apuntarActividad(ClaseActividad::Cuenta,
                                      QStringLiteral("5*5 = 25"), QStringLiteral("25")));
    QVERIFY(m_indice.apuntarActividad(ClaseActividad::Abierto,
                                      QStringLiteral("presupuesto.xlsx"),
                                      QStringLiteral("D:\\Documentos\\presupuesto.xlsx")));

    const QList<Actividad> ultimas = m_indice.ultimaActividad(10);
    QCOMPARE(ultimas.size(), 2);
    // Lo mas reciente va primero.
    QCOMPARE(ultimas.first().texto, QStringLiteral("presupuesto.xlsx"));
    QCOMPARE(ultimas.first().clase, ClaseActividad::Abierto);
    QCOMPARE(ultimas.last().texto, QStringLiteral("5*5 = 25"));
    QVERIFY(ultimas.first().cuando.isValid());

    QVERIFY(m_indice.olvidarLaActividad());
    QVERIFY(m_indice.ultimaActividad(10).isEmpty());
}

void PruebaAtajosYFavoritos::nadaSeApuntaDosVecesSeguidas() {
    // Repetir la misma cuenta llenaria la lista de copias de lo mismo.
    for (int i = 0; i < 5; ++i)
        QVERIFY(m_indice.apuntarActividad(ClaseActividad::Cuenta,
                                          QStringLiteral("2+2 = 4")));
    QCOMPARE(m_indice.ultimaActividad(10).size(), 1);

    // Pero otra cosa por medio sí se apunta.
    QVERIFY(m_indice.apuntarActividad(ClaseActividad::Cuenta, QStringLiteral("3+3 = 6")));
    QCOMPARE(m_indice.ultimaActividad(10).size(), 2);
}

// ── al abrir sin escribir nada ──────────────────────────────────────────────

void PruebaAtajosYFavoritos::alAbrirSinEscribirSalenLosFavoritosYLoUltimo() {
    QVERIFY(m_indice.anadirFavorito(QStringLiteral("D:\\Proyectos\\otra cosa")));
    QVERIFY(m_indice.apuntarActividad(ClaseActividad::Cuenta,
                                      QStringLiteral("1200/800 = 1,5"),
                                      QStringLiteral("1,5")));

    const Resultados r = buscar(QString());
    QVERIFY(r.sinTexto);

    const Grupo* favs = grupoDe(r, ClaseGrupo::Favoritos);
    const Grupo* hecho = grupoDe(r, ClaseGrupo::Actividad);
    QVERIFY2(favs, "no salieron los favoritos");
    QVERIFY2(hecho, "no salio lo ultimo que se hizo");

    // Los favoritos van arriba del todo.
    QCOMPARE(r.grupos.first().clase, ClaseGrupo::Favoritos);
    // Y lo que se hizo, lo ultimo.
    QCOMPARE(r.grupos.last().clase, ClaseGrupo::Actividad);
    QCOMPARE(hecho->filas.first().nombre(), QStringLiteral("1200/800 = 1,5"));
}

// Pulsar lo que se hizo no siempre hace lo mismo: un archivo se abre, una
// cuenta se copia y un comando vuelve a la sesion. Para poder distinguirlos,
// el resultado tiene que llevar consigo de que clase era.
void PruebaAtajosYFavoritos::unComandoDeAntesSeReconoceComoTal() {
    QVERIFY(m_indice.apuntarActividad(ClaseActividad::Comando,
                                      QStringLiteral("Get-Service | Sort-Object Name")));
    QVERIFY(m_indice.apuntarActividad(ClaseActividad::Abierto,
                                      QStringLiteral("presupuesto.xlsx"),
                                      QStringLiteral("D:\\Documentos\\presupuesto.xlsx")));

    // Los resultados se guardan en una variable: `grupoDe` devuelve un puntero
    // a algo que vive dentro de ellos, y pasarle un temporal deja el puntero
    // apuntando a memoria ya liberada.
    const Resultados r = buscar(QString());
    const Grupo* hecho = grupoDe(r, ClaseGrupo::Actividad);
    QVERIFY2(hecho, "no salio lo ultimo que se hizo");
    QCOMPARE(hecho->filas.size(), 2);

    // Lo mas reciente primero: el archivo, que no es un comando.
    const Resultado& archivo = hecho->filas.first();
    QCOMPARE(archivo.claseActividad, ClaseActividad::Abierto);
    QVERIFY(!archivo.esComandoDeAntes());

    const Resultado& comando = hecho->filas.last();
    QCOMPARE(comando.claseActividad, ClaseActividad::Comando);
    QVERIFY(comando.esComandoDeAntes());
    QCOMPARE(comando.titulo, QStringLiteral("Get-Service | Sort-Object Name"));
}

LEMON_PRUEBA(PruebaAtajosYFavoritos);

#include "tst_atajos_favoritos.moc"
