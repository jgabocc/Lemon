// Los comodines, caso por caso.
//
// La especificacion manda que el nombre se busque con GLOB. El buscador
// trabaja sobre una copia del indice en memoria por rapidez, asi que aqui se
// comprueban dos cosas: que cada patron devuelva lo que tiene que devolver, y
// que lo que devuelve coincida exactamente con lo que dice el GLOB de la
// propia base.
#include <QtTest>

#include "lemon/Buscador.h"
#include "lemon/Indice.h"
#include "prueba.h"

using namespace lemon;

namespace {

const int KB = 1024;
const int MB = 1024 * KB;

// El disco del mockup, con sus tamanos.
struct Muestra {
    const char* ruta;
    qint64 tamano;
    bool carpeta;
};

const Muestra kMuestras[] = {
    {"D:\\Proyectos", 0, true},
    {"D:\\Proyectos\\atsol", 0, true},
    {"D:\\Proyectos\\atsol\\assets", 0, true},
    {"D:\\Proyectos\\atsol\\assets\\capturas", 0, true},
    {"D:\\Proyectos\\atsol\\scripts", 0, true},
    {"D:\\Proyectos\\atsol\\tests", 0, true},
    {"D:\\Proyectos\\kapisoft-pos", 0, true},
    {"D:\\Proyectos\\atsol\\tests\\TollTransactionTests.cs", 48 * KB, false},
    {"D:\\Proyectos\\atsol\\scripts\\US759588-archivado-tolls.sql", 31 * KB, false},
    {"D:\\Proyectos\\atsol\\scripts\\toll-purga-mensual.sql", 9 * KB, false},
    {"D:\\Proyectos\\atsol\\assets\\toll-plate-sample.png", 880 * KB, false},
    {"D:\\Proyectos\\atsol\\assets\\lane-overview.png", 1400 * KB, false},
    {"D:\\Proyectos\\atsol\\assets\\capturas\\garita-03.jpg", 2100 * KB, false},
    {"D:\\Proyectos\\atsol\\assets\\capturas\\placa-nocturna.jpg", 3200 * KB, false},
    {"D:\\Proyectos\\atsol\\assets\\capturas\\peaje-entrada.jpg", 2700 * KB, false},
    {"D:\\Proyectos\\atsol\\assets\\toll-alerta-sonido.mp3", 1200 * KB, false},
    {"C:\\Users\\gabriel\\Pictures\\mostrador-kapisoft.jpg", 4600 * KB, false},
    {"C:\\Users\\gabriel\\Downloads\\Toll_Report_2026-08.xlsx", 2100 * KB, false},
    {"C:\\Users\\gabriel\\Documents\\tolling-arquitectura.pdf", 6800 * KB, false},
    {"C:\\Users\\gabriel\\Desktop\\notas-tolls.txt", 4 * KB, false},
    {"C:\\Windows\\System32\\kernel32.dll", 772 * KB, false},
    {"C:\\Windows\\System32\\drivers\\etc\\hosts", 2 * KB, false},
};

void llenar(Indice& i) {
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    QVERIFY(i.comenzarLote());
    quint64 ref = 100;
    for (const Muestra& m : kMuestras) {
        const QString ruta = QString::fromLatin1(m.ruta);
        Entrada e;
        e.volumen = ruta.left(2);
        e.ruta = ruta;
        e.nombre = ruta.mid(ruta.lastIndexOf(QLatin1Char('\\')) + 1);
        const int punto = e.nombre.lastIndexOf(QLatin1Char('.'));
        if (punto > 0 && !m.carpeta) e.extension = e.nombre.mid(punto + 1).toLower();
        e.tamano = m.carpeta ? Entrada::tamanoDesconocido : m.tamano;
        e.tipo = m.carpeta ? TipoEntrada::Carpeta : TipoEntrada::Archivo;
        e.ref = ref++;
        e.refPadre = 5;
        QVERIFY(i.anadir(e));
    }
    QVERIFY(i.terminarLote());
}

QStringList nombresDe(const Resultados& r) {
    QStringList n;
    for (const Resultado& x : r.enOrden()) n.append(x.nombre());
    n.sort();
    return n;
}

}  // namespace

class PruebaComodines : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();

    void porExtension();
    void porElPrincipioDelNombre();
    void unCaracterCualquiera();
    void limitadoAUnaCarpeta();
    void casosSueltos_data();
    void casosSueltos();
    void coincideConElGlobDeLaBase_data();
    void coincideConElGlobDeLaBase();
    void laCabeceraLlevaElTotalYElPeso();
    void enModoPatronNoSeMezclaNadaMas();
    void sePuedenApagarLosComodines();

private:
    Indice m_indice;
    Buscador* m_buscador = nullptr;
    Resultados patron(const QString& texto, int limite = 100) const;
};

void PruebaComodines::initTestCase() {
    llenar(m_indice);
    m_buscador = new Buscador(m_indice);
    QVERIFY(m_buscador->recargar());
    QCOMPARE(m_buscador->enMemoria(), int(std::size(kMuestras)));
}

Resultados PruebaComodines::patron(const QString& texto, int limite) const {
    Consulta c;
    c.texto = texto;
    c.limite = limite;
    c.sugerirWeb = false;
    return m_buscador->buscar(c);
}

void PruebaComodines::porExtension() {
    const Resultados r = patron(QStringLiteral("*.jpg"));
    QVERIFY(r.modoPatron);
    QCOMPARE(nombresDe(r),
             (QStringList{QStringLiteral("garita-03.jpg"),
                          QStringLiteral("mostrador-kapisoft.jpg"),
                          QStringLiteral("peaje-entrada.jpg"),
                          QStringLiteral("placa-nocturna.jpg")}));
}

void PruebaComodines::porElPrincipioDelNombre() {
    const Resultados r = patron(QStringLiteral("toll*.sql"));
    QCOMPARE(nombresDe(r), QStringList{QStringLiteral("toll-purga-mensual.sql")});
}

void PruebaComodines::unCaracterCualquiera() {
    const Resultados r = patron(QStringLiteral("gari?a-03.jpg"));
    QCOMPARE(nombresDe(r), QStringList{QStringLiteral("garita-03.jpg")});
}

void PruebaComodines::limitadoAUnaCarpeta() {
    const Resultados r =
        patron(QStringLiteral("D:\\Proyectos\\atsol\\assets\\*.png"));
    QCOMPARE(nombresDe(r), (QStringList{QStringLiteral("lane-overview.png"),
                                        QStringLiteral("toll-plate-sample.png")}));

    // La carpeta incluye lo que cuelga de ella, igual que en la maqueta: las
    // tres capturas estan en una subcarpeta y aun asi cuentan.
    const Resultados r2 =
        patron(QStringLiteral("D:\\Proyectos\\atsol\\assets\\*.jpg"));
    QCOMPARE(nombresDe(r2).size(), 3);

    // Apuntando directamente a la subcarpeta salen las mismas.
    const Resultados r3 =
        patron(QStringLiteral("D:\\Proyectos\\atsol\\assets\\capturas\\*.jpg"));
    QCOMPARE(nombresDe(r3), nombresDe(r2));

    // Y lo que esta fuera de esa carpeta no entra.
    QVERIFY(!nombresDe(r2).contains(QStringLiteral("mostrador-kapisoft.jpg")));
}

void PruebaComodines::casosSueltos_data() {
    QTest::addColumn<QString>("patron");
    QTest::addColumn<QStringList>("esperado");

    auto caso = [](const char* nombre, const char* p, const QStringList& e) {
        QTest::newRow(nombre) << QString::fromLatin1(p) << e;
    };

    caso("todo", "*", QStringList{});  // se comprueba aparte por el tamano
    caso("extension png", "*.png",
         {QStringLiteral("lane-overview.png"), QStringLiteral("toll-plate-sample.png")});
    caso("extension sql", "*.sql",
         {QStringLiteral("US759588-archivado-tolls.sql"),
          QStringLiteral("toll-purga-mensual.sql")});
    caso("extension mp3", "*.mp3", {QStringLiteral("toll-alerta-sonido.mp3")});
    caso("extension dll", "*.dll", {QStringLiteral("kernel32.dll")});
    caso("sin extension", "hosts", {});  // sin comodin no es modo patron
    caso("nombre entero", "kernel32.dll", {});
    caso("principio", "toll*", {QStringLiteral("TollTransactionTests.cs"),
                                QStringLiteral("Toll_Report_2026-08.xlsx"),
                                QStringLiteral("toll-alerta-sonido.mp3"),
                                QStringLiteral("toll-plate-sample.png"),
                                QStringLiteral("toll-purga-mensual.sql"),
                                QStringLiteral("tolling-arquitectura.pdf")});
    caso("principio con extension", "toll*.png",
         {QStringLiteral("toll-plate-sample.png")});
    caso("final", "*tests.cs", {QStringLiteral("TollTransactionTests.cs")});
    caso("en medio", "*purga*", {QStringLiteral("toll-purga-mensual.sql")});
    // Dos "a" en el nombre, con lo que sea por delante, en medio y detras.
    caso("dos estrellas", "*a*a*",
         {QStringLiteral("TollTransactionTests.cs"),
          QStringLiteral("US759588-archivado-tolls.sql"),
          QStringLiteral("capturas"),
          QStringLiteral("garita-03.jpg"),
          QStringLiteral("mostrador-kapisoft.jpg"),
          QStringLiteral("peaje-entrada.jpg"),
          QStringLiteral("placa-nocturna.jpg"),
          QStringLiteral("toll-alerta-sonido.mp3"),
          QStringLiteral("toll-plate-sample.png"),
          QStringLiteral("toll-purga-mensual.sql"),
          QStringLiteral("tolling-arquitectura.pdf")});
    caso("interrogante al final", "hosts?", {});
    caso("interrogante suelto", "?osts", {QStringLiteral("hosts")});
    caso("cinco interrogantes", "?????", {QStringLiteral("atsol"),
                                          QStringLiteral("hosts"),
                                          QStringLiteral("tests")});
    caso("mayusculas", "*.JPG",
         {QStringLiteral("garita-03.jpg"), QStringLiteral("mostrador-kapisoft.jpg"),
          QStringLiteral("peaje-entrada.jpg"), QStringLiteral("placa-nocturna.jpg")});
    caso("nombre en mayusculas", "TOLL*.SQL",
         {QStringLiteral("toll-purga-mensual.sql")});
    caso("carpeta con estrella", "D:\\Proyectos\\atsol\\scripts\\*",
         {QStringLiteral("US759588-archivado-tolls.sql"),
          QStringLiteral("toll-purga-mensual.sql")});
    caso("carpeta que no existe", "Z:\\ni\\idea\\*.txt", {});
    caso("carpeta con patron parcial", "D:\\Proyectos\\atsol\\scripts\\toll*",
         {QStringLiteral("toll-purga-mensual.sql")});
    caso("solo carpetas por nombre", "capturas*", {QStringLiteral("capturas")});
    caso("guion", "garita-*", {QStringLiteral("garita-03.jpg")});
    caso("guion bajo", "*_Report*", {QStringLiteral("Toll_Report_2026-08.xlsx")});
    caso("numeros", "*2026*", {QStringLiteral("Toll_Report_2026-08.xlsx")});
    caso("nada coincide", "*.zip", {});
    caso("extension inventada", "*.qqq", {});
    // Nada tiene dos puntos en el nombre, asi que no coincide nada.
    caso("estrella entre puntos", "*.*.*", {});
    caso("acento sin acento", "*arquitectura*",
         {QStringLiteral("tolling-arquitectura.pdf")});
    caso("interrogante y estrella", "?oll*",
         {QStringLiteral("TollTransactionTests.cs"),
          QStringLiteral("Toll_Report_2026-08.xlsx"),
          QStringLiteral("toll-alerta-sonido.mp3"),
          QStringLiteral("toll-plate-sample.png"),
          QStringLiteral("toll-purga-mensual.sql"),
          QStringLiteral("tolling-arquitectura.pdf")});
    caso("barra final", "D:\\Proyectos\\atsol\\assets\\capturas\\*",
         {QStringLiteral("garita-03.jpg"), QStringLiteral("peaje-entrada.jpg"),
          QStringLiteral("placa-nocturna.jpg")});
}

void PruebaComodines::casosSueltos() {
    QFETCH(QString, patron);
    QFETCH(QStringList, esperado);

    const Resultados r = this->patron(patron);
    if (!tieneComodines(patron)) {
        // Sin comodines no se entra en modo patron: se comprueba y se acaba.
        QVERIFY(!r.modoPatron);
        return;
    }
    QVERIFY(r.modoPatron);

    if (patron == QLatin1String("*")) {
        // El asterisco solo se lo lleva todo.
        QCOMPARE(r.grupos.size(), 1);
        QCOMPARE(r.grupos.at(0).coincidencias, qint64(std::size(kMuestras)));
        return;
    }

    QStringList salio = nombresDe(r);
    QStringList quiero = esperado;
    quiero.sort();
    QCOMPARE(salio, quiero);
}

void PruebaComodines::coincideConElGlobDeLaBase_data() {
    QTest::addColumn<QString>("patron");
    for (const char* p : {"*.jpg", "*.png", "*.sql", "toll*", "toll*.sql", "*tests.cs",
                          "*purga*", "?osts", "?????", "*a*a*", "*.JPG", "TOLL*.SQL",
                          "garita-*", "*_Report*", "*2026*", "*.zip", "capturas*",
                          "*.*.*", "?oll*", "*arquitectura*"})
        QTest::newRow(p) << QString::fromLatin1(p);
}

void PruebaComodines::coincideConElGlobDeLaBase() {
    QFETCH(QString, patron);

    // Lo que dice el buscador, que trabaja en memoria.
    QStringList enMemoria = nombresDe(this->patron(patron));

    // Lo que dice GLOB dentro de la propia base.
    QStringList enLaBase;
    for (const Entrada& e : m_indice.porPatronDeNombre(patron, 1000))
        enLaBase.append(e.nombre);
    enLaBase.sort();

    QCOMPARE(enMemoria, enLaBase);
}

void PruebaComodines::laCabeceraLlevaElTotalYElPeso() {
    const Resultados r = patron(QStringLiteral("*.jpg"));
    QCOMPARE(r.grupos.size(), 1);
    const Grupo& g = r.grupos.at(0);
    QVERIFY(g.clase == ClaseGrupo::Patron);
    QCOMPARE(g.coincidencias, 4);
    QCOMPARE(g.peso, qint64((2100 + 3200 + 2700 + 4600) * KB));

    // Aunque solo quepan dos en pantalla, la cabecera sigue diciendo cuatro.
    const Resultados corto = patron(QStringLiteral("*.jpg"), 2);
    QCOMPARE(corto.grupos.at(0).coincidencias, 4);
    QCOMPARE(corto.grupos.at(0).filas.size(), 2);
    QCOMPARE(corto.grupos.at(0).peso, qint64((2100 + 3200 + 2700 + 4600) * KB));
}

void PruebaComodines::enModoPatronNoSeMezclaNadaMas() {
    Consulta c;
    c.texto = QStringLiteral("*.png");
    c.sugerirWeb = true;
    const Resultados r = m_buscador->buscar(c);

    QVERIFY(r.modoPatron);
    // Ni aplicaciones ni sugerencia de la web: solo coincidencias.
    QVERIFY(!r.sugerenciaWeb);
    QCOMPARE(r.grupos.size(), 1);
    QVERIFY(r.grupos.at(0).clase == ClaseGrupo::Patron);
}

void PruebaComodines::sePuedenApagarLosComodines() {
    Consulta c;
    c.texto = QStringLiteral("*.jpg");
    c.comodines = false;
    const Resultados r = m_buscador->buscar(c);

    // Apagados, el asterisco es un caracter mas y no encuentra nada.
    QVERIFY(!r.modoPatron);
    QCOMPARE(r.total(), 0);
}

LEMON_PRUEBA(PruebaComodines);

#include "tst_comodines.moc"
