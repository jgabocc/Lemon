// El catálogo de órdenes de la consola.
//
// Lo que se comprueba aquí es que escribir mal una orden lo diga al instante y
// con un código distinto según el motivo, sin tener que hablar con nadie: si
// para saber que te has equivocado hace falta que Lemon esté corriendo, la
// consola no sirve para un script.
#include <QSet>
#include <QtTest>

#include "lemon/Ordenes.h"
#include "prueba.h"

using namespace lemon;

class PruebaOrdenes : public QObject {
    Q_OBJECT

private slots:
    void estanTodasLasDeLaEspecificacion();
    void todasAdmitenJson();
    void seEntiendeLoQueSeEscribe();
    void lasOpcionesConValorSeAdmitenDeLasDosFormas();
    void loQueNoSeEntiendeLoDice();
    void laAyudaHablaDeTodas();
    void laPeticionVaYVuelveEnJson();
    void laRespuestaVaYVuelveEnJson();

    // La consola es contrato, y el contrato manda en ingles.
    void losNombresCanonicosVanEnIngles();
    void losNombresDeSiempreSiguenValiendo();
    void lasBanderasDeSiempreTambien();
    void loQueViajaEsSiempreLoCanonico();
    void ningunAliasTapaUnaOrden();
    void lasClavesDeJsonVanEnIngles();
};

void PruebaOrdenes::estanTodasLasDeLaEspecificacion() {
    // Las de la sección 4, una por una.
    const QStringList esperadas = {
        QStringLiteral("clip"),      QStringLiteral("install"),
        QStringLiteral("destinations"),
        QStringLiteral("test"),       QStringLiteral("ui"),
        QStringLiteral("macro"),
        QStringLiteral("show"),      QStringLiteral("hide"),
        QStringLiteral("toggle"),    QStringLiteral("quit"),
        QStringLiteral("search"),    QStringLiteral("open"),
        QStringLiteral("reveal"),    QStringLiteral("copy-path"),
        QStringLiteral("trash"),     QStringLiteral("delete"),
        QStringLiteral("assoc"),     QStringLiteral("fav"),
        QStringLiteral("index"),     QStringLiteral("run"),
        QStringLiteral("session"),   QStringLiteral("config"),
        QStringLiteral("theme"),     QStringLiteral("hotkey"),
        QStringLiteral("startup"),   QStringLiteral("context-menu"),
        QStringLiteral("doctor"),    QStringLiteral("version"),
        // Fase D: el registro de la empresa.
        QStringLiteral("audit"),
        // Fase G: las bases de datos, que valen **sin la ventana**.
        QStringLiteral("db"),
        // Fase F: las peticiones a APIs, que valen igual sin ella.
        QStringLiteral("api"),
        // Fase R0: el banco de pruebas, que tambien vale sin ventana —y ahi es
        // donde mas hace falta que valga: en un agente de integracion continua
        // una regresion se caza el dia que entra—.
        QStringLiteral("bench"),
        // Los flujos: encadenar consulta, peticion y macro. En la consola
        // porque es **donde mas valen**: un flujo es lo que se deja corriendo
        // por la noche desde el planificador de tareas de la empresa, que es
        // quien programa. Lemon obedece; no es un cron.
        QStringLiteral("flow"),
        // Lemon Pie: un caso web y su informe. En la consola **antes que en
        // ninguna otra parte**, porque lo que se lanza desde un agente de
        // integracion continua es esto, y ahi no hay escritorio.
        QStringLiteral("pie"),
    };
    for (const QString& e : esperadas)
        QVERIFY2(buscarOrden(e) != nullptr,
                 qPrintable(QStringLiteral("falta la orden %1").arg(e)));
    QCOMPARE(catalogoDeOrdenes().size(), esperadas.size());
}

void PruebaOrdenes::todasAdmitenJson() {
    // «--json en cualquier comando», dice la especificación.
    for (const DefinicionOrden& d : catalogoDeOrdenes()) {
        bool hay = false;
        for (const Opcion& o : d.opciones)
            if (o.nombre == QLatin1String("json")) hay = true;
        QVERIFY2(hay, qPrintable(QStringLiteral("%1 no admite --json").arg(d.nombre)));
    }
}

void PruebaOrdenes::seEntiendeLoQueSeEscribe() {
    Peticion p;
    QString error;

    QVERIFY(analizarOrden({QStringLiteral("search"), QStringLiteral("*.jpg"),
                           QStringLiteral("--limit"), QStringLiteral("50")},
                          &p, &error));
    QCOMPARE(p.nombre, QStringLiteral("search"));
    QCOMPARE(p.argumentos, QStringList({QStringLiteral("*.jpg")}));
    QCOMPARE(p.numero(QStringLiteral("limit"), 20), 50);
    QVERIFY(!p.tiene(QStringLiteral("json")));

    QVERIFY(analizarOrden({QStringLiteral("search"), QStringLiteral("factura"),
                           QStringLiteral("--content"), QStringLiteral("--json")},
                          &p, &error));
    QVERIFY(p.tiene(QStringLiteral("content")));
    QVERIFY(p.tiene(QStringLiteral("json")));

    // Un argumento que empieza por guion no se confunde con una opción si va
    // entrecomillado por la consola: llega como argumento y punto.
    QVERIFY(analizarOrden({QStringLiteral("run"), QStringLiteral("Get-Date")}, &p, &error));
    QCOMPARE(p.argumentos.first(), QStringLiteral("Get-Date"));
}

void PruebaOrdenes::lasOpcionesConValorSeAdmitenDeLasDosFormas() {
    Peticion p;
    QString error;

    QVERIFY(analizarOrden({QStringLiteral("search"), QStringLiteral("x"),
                           QStringLiteral("--limit=7")},
                          &p, &error));
    QCOMPARE(p.numero(QStringLiteral("limit"), 0), 7);

    QVERIFY(analizarOrden({QStringLiteral("search"), QStringLiteral("x"),
                           QStringLiteral("--limit"), QStringLiteral("7")},
                          &p, &error));
    QCOMPARE(p.numero(QStringLiteral("limit"), 0), 7);
}

void PruebaOrdenes::loQueNoSeEntiendeLoDice() {
    Peticion p;
    QString error;

    // Una orden que no existe.
    QVERIFY(!analizarOrden({QStringLiteral("buscame-esto")}, &p, &error));
    QVERIFY(error.contains(QStringLiteral("buscame-esto")));
    QVERIFY(error.contains(QStringLiteral("--help")));

    // Faltan datos.
    error.clear();
    QVERIFY(!analizarOrden({QStringLiteral("search")}, &p, &error));
    QVERIFY(error.contains(QStringLiteral("Faltan")));
    QVERIFY(error.contains(QStringLiteral("lemon search")));

    // Sobran datos.
    QVERIFY(!analizarOrden({QStringLiteral("show"), QStringLiteral("de mas")}, &p, &error));

    // Una opción que esa orden no admite.
    error.clear();
    QVERIFY(!analizarOrden(
        {QStringLiteral("search"), QStringLiteral("x"), QStringLiteral("--recursivo")}, &p,
        &error));
    QVERIFY(error.contains(QStringLiteral("--recursivo")));

    // A una opción con valor le falta el valor.
    error.clear();
    QVERIFY(!analizarOrden(
        {QStringLiteral("search"), QStringLiteral("x"), QStringLiteral("--limit")}, &p,
        &error));
    QVERIFY(error.contains(QStringLiteral("--limit")));

    // Y una sin valor no lo acepta.
    QVERIFY(!analizarOrden(
        {QStringLiteral("search"), QStringLiteral("x"), QStringLiteral("--json=si")}, &p,
        &error));

    // Sin nada.
    QVERIFY(!analizarOrden({}, &p, &error));
}

void PruebaOrdenes::laAyudaHablaDeTodas() {
    const QString general = ayudaGeneral();
    for (const DefinicionOrden& d : catalogoDeOrdenes())
        QVERIFY2(general.contains(d.nombre),
                 qPrintable(QStringLiteral("la ayuda no nombra %1").arg(d.nombre)));

    // Y cada una tiene la suya, con cómo se usa.
    for (const DefinicionOrden& d : catalogoDeOrdenes()) {
        const QString suya = ayudaDe(d.nombre);
        QVERIFY(suya.contains(d.queHace));
        QVERIFY(suya.contains(d.comoSeUsa));
    }

    // Pedir la ayuda de algo que no existe lo dice, no se calla.
    QVERIFY(ayudaDe(QStringLiteral("volar")).contains(QStringLiteral("volar")));
}

void PruebaOrdenes::laPeticionVaYVuelveEnJson() {
    Peticion p;
    QString error;
    QVERIFY(analizarOrden({QStringLiteral("search"), QStringLiteral("mi factura.pdf"),
                           QStringLiteral("--limit"), QStringLiteral("5"),
                           QStringLiteral("--json")},
                          &p, &error));

    const Peticion otra = Peticion::desdeJson(p.aJson());
    QCOMPARE(otra.nombre, p.nombre);
    QCOMPARE(otra.argumentos, p.argumentos);
    QCOMPARE(otra.valor(QStringLiteral("limit")), QStringLiteral("5"));
    QVERIFY(otra.tiene(QStringLiteral("json")));
}

void PruebaOrdenes::laRespuestaVaYVuelveEnJson() {
    const Respuesta bien = Respuesta::ok(QStringLiteral("Listo"), 42);
    const Respuesta vuelta = Respuesta::desdeJson(bien.aJson());
    QCOMPARE(vuelta.codigo, salida::bien);
    QCOMPARE(vuelta.texto, QStringLiteral("Listo"));
    QCOMPARE(vuelta.datos.toInt(), 42);
    QVERIFY(vuelta.bien());

    const Respuesta mal = Respuesta::error(QStringLiteral("No está"), salida::noEsta);
    const Respuesta otra = Respuesta::desdeJson(mal.aJson());
    QCOMPARE(otra.codigo, salida::noEsta);
    QVERIFY(!otra.bien());

    // Los cuatro códigos son distintos entre sí: un script tiene que poder
    // saber por qué falló.
    const QList<int> codigos = {salida::bien, salida::fallo, salida::malEscrito,
                                salida::noEsta, salida::sinLemon};
    QCOMPARE(QSet<int>(codigos.constBegin(), codigos.constEnd()).size(), codigos.size());
}

// Un script de integracion continua no puede depender del idioma de quien lo
// escribio: los nombres de las ordenes y de las banderas son ASCII y en ingles.
void PruebaOrdenes::losNombresCanonicosVanEnIngles() {
    for (const DefinicionOrden& d : catalogoDeOrdenes()) {
        for (const QChar c : d.nombre)
            QVERIFY2(c.unicode() < 128,
                     qPrintable(QStringLiteral("la orden %1 no es ASCII").arg(d.nombre)));
        for (const Opcion& o : d.opciones)
            for (const QChar c : o.nombre)
                QVERIFY2(c.unicode() < 128,
                         qPrintable(QStringLiteral("la bandera --%1 de %2 no es ASCII")
                                        .arg(o.nombre, d.nombre)));
    }

    // Y estan las que la fase 0 nombra una por una.
    for (const QString& cual :
         {QStringLiteral("install"), QStringLiteral("search"), QStringLiteral("open"),
          QStringLiteral("fav"), QStringLiteral("clip"), QStringLiteral("index"),
          QStringLiteral("run"), QStringLiteral("config"), QStringLiteral("doctor")}) {
        const DefinicionOrden* d = buscarOrden(cual);
        QVERIFY2(d, qPrintable(QStringLiteral("falta %1").arg(cual)));
        QCOMPARE(d->nombre, cual);
    }
}

// Los de siempre no estan en desuso: valen y van a seguir valiendo.
void PruebaOrdenes::losNombresDeSiempreSiguenValiendo() {
    const QList<QPair<QString, QString>> pares = {
        {QStringLiteral("buscar"), QStringLiteral("search")},
        {QStringLiteral("abrir"), QStringLiteral("open")},
        {QStringLiteral("instalar"), QStringLiteral("install")},
        {QStringLiteral("favoritos"), QStringLiteral("fav")},
        {QStringLiteral("portapapeles"), QStringLiteral("clip")},
        {QStringLiteral("indice"), QStringLiteral("index")},
        {QStringLiteral("ejecutar"), QStringLiteral("run")},
        {QStringLiteral("configuracion"), QStringLiteral("config")},
        {QStringLiteral("salir"), QStringLiteral("quit")},
    };
    for (const auto& par : pares) {
        const DefinicionOrden* d = buscarOrden(par.first);
        QVERIFY2(d, qPrintable(QStringLiteral("%1 dejo de valer").arg(par.first)));
        QCOMPARE(d->nombre, par.second);
    }
}

void PruebaOrdenes::lasBanderasDeSiempreTambien() {
    Peticion orden;
    QString error;
    QVERIFY2(analizarOrden({QStringLiteral("buscar"), QStringLiteral("factura"),
                            QStringLiteral("--limite"), QStringLiteral("5"),
                            QStringLiteral("--contenido")},
                           &orden, &error),
             qPrintable(error));

    // Lo que llega dentro es siempre lo canonico.
    QCOMPARE(orden.nombre, QStringLiteral("search"));
    QCOMPARE(orden.valor(QStringLiteral("limit")), QStringLiteral("5"));
    QVERIFY(orden.tiene(QStringLiteral("content")));
    QVERIFY(!orden.tiene(QStringLiteral("contenido")));

    // Y la forma con igual tambien.
    Peticion otra;
    QVERIFY(analizarOrden({QStringLiteral("search"), QStringLiteral("x"),
                           QStringLiteral("--limite=7")},
                          &otra, &error));
    QCOMPARE(otra.numero(QStringLiteral("limit"), 0), 7);
}

void PruebaOrdenes::loQueViajaEsSiempreLoCanonico() {
    Peticion orden;
    QString error;
    QVERIFY(analizarOrden({QStringLiteral("portapapeles"), QStringLiteral("list")},
                          &orden, &error));

    const Peticion vuelta = Peticion::desdeJson(orden.aJson());
    QCOMPARE(vuelta.nombre, QStringLiteral("clip"));
}

// Si un alias se llamara igual que otra orden, escribirlo dejaria de hacer lo
// que hace desde siempre.
void PruebaOrdenes::ningunAliasTapaUnaOrden() {
    QSet<QString> canonicos;
    for (const DefinicionOrden& d : catalogoDeOrdenes()) canonicos.insert(d.nombre);

    QSet<QString> vistos;
    for (const DefinicionOrden& d : catalogoDeOrdenes()) {
        for (const QString& a : d.alias) {
            QVERIFY2(!canonicos.contains(a),
                     qPrintable(QStringLiteral("el alias %1 tapa una orden").arg(a)));
            QVERIFY2(!vistos.contains(a),
                     qPrintable(QStringLiteral("el alias %1 esta dos veces").arg(a)));
            vistos.insert(a);
        }
    }
}

// `--json` lo lee un programa. Sus claves no cambian con el idioma.
void PruebaOrdenes::lasClavesDeJsonVanEnIngles() {
    Peticion orden;
    orden.nombre = QStringLiteral("search");
    orden.argumentos = {QStringLiteral("factura")};
    orden.opciones.insert(QStringLiteral("limit"), QStringLiteral("5"));

    const QJsonObject o = orden.aJson();
    QCOMPARE(o.keys(), QStringList({QStringLiteral("args"), QStringLiteral("command"),
                                    QStringLiteral("options")}));

    const QJsonObject r = Respuesta::ok(QStringLiteral("hecho"), 1).aJson();
    QCOMPARE(r.keys(), QStringList({QStringLiteral("code"), QStringLiteral("data"),
                                    QStringLiteral("text")}));

    // Y de vuelta se entienden.
    QCOMPARE(Peticion::desdeJson(o).valor(QStringLiteral("limit")), QStringLiteral("5"));
    QCOMPARE(Respuesta::desdeJson(r).texto, QStringLiteral("hecho"));
}

LEMON_PRUEBA(PruebaOrdenes);

#include "tst_ordenes.moc"
