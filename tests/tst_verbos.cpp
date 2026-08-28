// Los verbos: lo que una macro puede pedir.
//
// La regla que gobierna la subfase 2.2 es **el intérprete pide; Lemon hace**
// (`MACROS.md` §4). Aquí se comprueba el lado del intérprete —que empaqueta
// bien, que los alias llevan al mismo sitio, que lo que vuelve es una tabla
// usable y que **ningún verbo hace nada por su cuenta**— con un cartero de
// mentira que apunta lo que le piden y contesta lo que se le diga.
//
// Sin levantar un proceso y sin tocar un solo archivo: lo que hace Lemon con la
// petición se prueba aparte, en `PruebaAcciones` —que mueve archivos de verdad—
// y en los casos de `lemon test`, que corren el ejemplo de §1 de punta a punta.
#include <QJsonArray>
#include <QJsonObject>
#include <QtTest>

#include "Interprete.h"
#include "Verbos.h"
#include "prueba.h"

using namespace lemon;

namespace {

struct CarteroDeMentira {
    QString ultimoVerbo;
    QJsonObject ultimosArgumentos;
    int cuantasVeces = 0;
    QJsonValue queContestar;
    QString queFallo;   // si no está vacío, el verbo falla con esto

    Interprete::Cartero comoFuncion() {
        return [this](const QString& verbo, const QJsonObject& args,
                      QJsonValue* valor, QString* porque) {
            ultimoVerbo = verbo;
            ultimosArgumentos = args;
            ++cuantasVeces;
            if (!queFallo.isEmpty()) {
                *porque = queFallo;
                return false;
            }
            *valor = queContestar;
            return true;
        };
    }
};

// Todo lo que la tabla `lemon` tendría que tener: cada verbo por su nombre
// canónico y por su alias.
QStringList loQueDebeHaber() {
    QStringList l;
    QStringList familias;
    for (const DefinicionVerbo& d : catalogoDeVerbos()) {
        const QString nombre = QString::fromLatin1(d.nombre);
        l.append(nombre);
        l.append(QString::fromLatin1(d.alias));

        // Las familias que ademas se ven con punto —`lemon.db.query`— ponen su
        // nombre en la tabla de arriba. Salen del catalogo y no de una lista
        // escrita aqui: si manana hay una familia mas, esta prueba se entera
        // sola en vez de quedarse corta en silencio.
        for (const QByteArray& familia : familiasDeVerbos()) {
            const QString prefijo = QString::fromLatin1(familia) + QLatin1Char('_');
            const QString comoSeLlama = QString::fromLatin1(familia);
            if (nombre.startsWith(prefijo) && !familias.contains(comoSeLlama))
                familias.append(comoSeLlama);
        }
    }
    l.append(familias);

    // Y lo que le dan de fuera, que no es un verbo: `lemon.input` —y su nombre
    // de siempre, `lemon.entrada`— es **una tabla con datos**, no una puerta.
    // No pide nada, no sale a ningun sitio y no hace falta permiso para leerla:
    // es lo que hace que una macro pueda ser un paso de un flujo y recibir lo
    // que trajo el paso de antes.
    //
    // Va aqui, en la lista de lo que debe haber, para que siga siendo verdad
    // que la tabla es **exactamente** lo que alguien decidio poner: dejarla
    // fuera obligaria a relajar la comprobacion, y ese es justo el agujero por
    // el que un dia entra un verbo que nadie puso.
    l.append(QStringLiteral("input"));
    l.append(QStringLiteral("entrada"));

    l.sort();
    return l;
}

// Y que la forma con punto **llega al mismo sitio** que la del guion bajo.
//
// Tenerla en la tabla no dice nada: lo que hay que comprobar es que
// `lemon.db.query` es el verbo `db_query` y no otra cosa que se llama parecido.
bool laFamiliaLlevaAlMismoVerbo(Interprete& i, CarteroDeMentira& cartero,
                                const char* conPunto, const char* canonico) {
    cartero.ultimoVerbo.clear();
    const Interprete::Resultado r = i.correr(
        QStringLiteral("lemon.%1(\"x\")").arg(QString::fromLatin1(conPunto)));
    if (!r.bien) return false;
    return cartero.ultimoVerbo == QLatin1String(canonico);
}

}  // namespace

class PruebaVerbos : public QObject {
    Q_OBJECT

private slots:
    void sinCarteroNoHayTablaLemon();
    void laTablaLemonEsExactamenteElCatalogo();
    void yElCanarioLoCaza();
    void cadaVerboEmpaquetaSusArgumentos();
    void losAliasEnEspanolLlevanAlCanonico();
    void loQueDevuelveUnVerboEsUnaTablaUsable();
    void unVerboQueFallaSePuedeAtrapar();
    void unVerboConMalosArgumentosNiSiquieraSale();
    void ningunVerboHaceNadaPorSuCuenta();
    void cadaVerboDeclaraSuPermiso();
    void loQueLeDanDeFueraLlegaALaMacro();
    void sinEntradaEsUnaTablaVacia();
};

// Sin cartero no hay verbos: es exactamente lo que era la subfase 2.1.
// Lo que le dan de fuera **llega de verdad a la macro**.
//
// Y se pide desde Lua, no se mira la tabla de C++: la tabla `lemon` se arma al
// poner el cartero, que pasa **antes** de que llegue la orden con la entrada,
// asi que la primera version se armaba vacia y ya no se volvia a tocar.
// `lemon.input` estaba siempre vacio por mucho que se le pasara algo.
//
// Se veia como un flujo que corria entero y en verde, con una macro dentro
// diciendo que no le habia llegado nada.
void PruebaVerbos::loQueLeDanDeFueraLlegaALaMacro() {
    Interprete i;
    CarteroDeMentira cartero;
    i.establecerCartero(cartero.comoFuncion());

    // Puesto **despues** del cartero, que es el orden real: la entrada no se
    // conoce hasta que llega la orden de correr.
    QJsonObject entrada;
    entrada.insert(QStringLiteral("tasa"), QStringLiteral("787.5196"));
    i.establecerEntrada(entrada);

    const Interprete::Resultado r =
        i.correr(QStringLiteral("return lemon.input.tasa"));
    QVERIFY2(r.bien, qPrintable(r.porque));
    QCOMPARE(r.valor, QStringLiteral("787.5196"));

    // Y por su nombre de siempre, como todo lo demas.
    const Interprete::Resultado b =
        i.correr(QStringLiteral("return lemon.entrada.tasa"));
    QVERIFY2(b.bien, qPrintable(b.porque));
    QCOMPARE(b.valor, QStringLiteral("787.5196"));
}

// Sin entrada, es una tabla vacia y no un `nil`: `lemon.input.loQueSea` tiene
// que poder preguntarse sin reventar la macro en la primera linea.
void PruebaVerbos::sinEntradaEsUnaTablaVacia() {
    Interprete i;
    CarteroDeMentira cartero;
    i.establecerCartero(cartero.comoFuncion());

    const Interprete::Resultado r = i.correr(
        QStringLiteral("if lemon.input.noHay == nil then return 'vacia' end"));
    QVERIFY2(r.bien, qPrintable(r.porque));
    QCOMPARE(r.valor, QStringLiteral("vacia"));
}

void PruebaVerbos::sinCarteroNoHayTablaLemon() {
    Interprete i;
    QVERIFY(i.vale());
    QVERIFY(!i.globales().contains(QStringLiteral("lemon")));

    CarteroDeMentira cartero;
    i.establecerCartero(cartero.comoFuncion());
    QVERIFY(i.globales().contains(QStringLiteral("lemon")));
}

// El mismo criterio que con los globales: **el conjunto entero**, no nombre a
// nombre. Un verbo de más en la tabla es una puerta que nadie decidió abrir.
void PruebaVerbos::laTablaLemonEsExactamenteElCatalogo() {
    Interprete i;
    CarteroDeMentira cartero;
    i.establecerCartero(cartero.comoFuncion());

    // Se le pregunta a la tabla ya montada, que es lo único que dice lo que de
    // verdad quedó dentro.
    const Interprete::Resultado r = i.correr(QStringLiteral(
        "local n = {} for k in pairs(lemon) do n[#n+1] = k end "
        "table.sort(n) return table.concat(n, ',')"));
    QVERIFY2(r.bien, qPrintable(r.porque));

    QStringList hay = r.valor.split(QLatin1Char(','), Qt::SkipEmptyParts);
    hay.sort();
    const QStringList debe = loQueDebeHaber();

    QStringList deMas;
    for (const QString& n : hay)
        if (!debe.contains(n)) deMas.append(n);
    QVERIFY2(deMas.isEmpty(),
             qPrintable(QStringLiteral("la tabla lemon tiene lo que nadie puso: %1")
                            .arg(deMas.join(QStringLiteral(", ")))));
    QCOMPARE(hay, debe);

    // Y las dos formas llevan al mismo verbo. `lemon.db.query` tiene que ser
    // `db_query`: una tabla con el nombre puesto y nada detras seria una
    // documentacion que miente.
    QVERIFY(laFamiliaLlevaAlMismoVerbo(i, cartero, "db.query", "db_query"));
    QVERIFY(laFamiliaLlevaAlMismoVerbo(i, cartero, "db.schema", "db_schema"));
    QVERIFY(laFamiliaLlevaAlMismoVerbo(i, cartero, "api.run", "api_run"));

    // `run` **si** esta desde la 2.8: es la salida a Windows, y va la ultima a
    // proposito porque es todo el riesgo junto. Que este en la tabla no quiere
    // decir que una macro pueda usarlo: su permiso no se concede nunca en
    // silencio, y eso se comprueba aparte.
    QVERIFY(hay.contains(QStringLiteral("run")));
    QVERIFY(hay.contains(QStringLiteral("ejecutar")));
    // `api` **ya si**, desde la fase F, pero como familia y no como verbo: lo
    // que hay bajo ese nombre es una tabla con `run` y `request` dentro, que es
    // como esta escrito en `MACROS.md`. Que este ahi no quiere decir que una
    // macro pueda usarlo: `net` no se concede nunca en silencio, y sin lista de
    // dominios no llega a ninguna parte.
    QVERIFY(hay.contains(QStringLiteral("api")));
    QVERIFY(hay.contains(QStringLiteral("db")));

    // Y las dos de Lemon Pie, tambien como familias. `web` lleva el permiso de
    // navegador, que no se concede nunca en silencio y que sin lista de sitios
    // no llega a ninguna parte — igual que `net`.
    QVERIFY(hay.contains(QStringLiteral("web")));
    QVERIFY(hay.contains(QStringLiteral("evidence")));
    QVERIFY(laFamiliaLlevaAlMismoVerbo(i, cartero, "web.click", "web_click"));
    QVERIFY(laFamiliaLlevaAlMismoVerbo(i, cartero, "evidence.note", "evidence_note"));
}

// Una prueba de seguridad que nunca se ha visto fallar no es una prueba.
void PruebaVerbos::yElCanarioLoCaza() {
    const QStringList debe = loQueDebeHaber();

    QStringList hayConUnoDeMas = debe;
    hayConUnoDeMas.append(QStringLiteral("puertaTrasera"));

    QStringList deMas;
    for (const QString& n : hayConUnoDeMas)
        if (!debe.contains(n)) deMas.append(n);
    QCOMPARE(deMas, QStringList{QStringLiteral("puertaTrasera")});
}

void PruebaVerbos::cadaVerboEmpaquetaSusArgumentos() {
    Interprete i;
    CarteroDeMentira cartero;
    i.establecerCartero(cartero.comoFuncion());
    cartero.queContestar = QJsonValue(true);

    const Interprete::Resultado r =
        i.correr(QStringLiteral("return lemon.move('D:/a/uno.txt', 'D:/b')"));
    QVERIFY2(r.bien, qPrintable(r.porque));
    QCOMPARE(cartero.ultimoVerbo, QStringLiteral("move"));
    QCOMPARE(cartero.ultimosArgumentos.value(QStringLiteral("1")).toString(),
             QStringLiteral("D:/a/uno.txt"));
    QCOMPARE(cartero.ultimosArgumentos.value(QStringLiteral("2")).toString(),
             QStringLiteral("D:/b"));

    // Una tabla viaja como objeto: es lo que usa
    // `lemon.search(texto, { folder = ... })`, que es el ejemplo de §1.
    i.correr(QStringLiteral("lemon.search('*.pdf', { folder = 'D:/x', limit = 5 })"));
    QCOMPARE(cartero.ultimoVerbo, QStringLiteral("search"));
    const QJsonObject opciones =
        cartero.ultimosArgumentos.value(QStringLiteral("2")).toObject();
    QCOMPARE(opciones.value(QStringLiteral("folder")).toString(), QStringLiteral("D:/x"));
    QCOMPARE(opciones.value(QStringLiteral("limit")).toInt(), 5);

    // Y un número sigue siendo un número, no su texto.
    i.correr(QStringLiteral("lemon.progress(3, 7, 'yendo')"));
    QCOMPARE(cartero.ultimosArgumentos.value(QStringLiteral("1")).toInt(), 3);
    QCOMPARE(cartero.ultimosArgumentos.value(QStringLiteral("2")).toInt(), 7);
}

// Los nombres en español valen y van a seguir valiendo, pero **lo que viaja por
// la tubería es siempre el canónico**: una macro escrita en Madrid tiene que
// correr en Berlín, y del otro lado nadie tiene que saber que existían.
void PruebaVerbos::losAliasEnEspanolLlevanAlCanonico() {
    Interprete i;
    CarteroDeMentira cartero;
    i.establecerCartero(cartero.comoFuncion());
    cartero.queContestar = QJsonValue(true);

    int probados = 0;
    for (const DefinicionVerbo& d : catalogoDeVerbos()) {
        if (d.minimo > 1) continue;   // con uno basta para ver por dónde sale
        const QString conElAlias =
            d.minimo == 0
                ? QStringLiteral("lemon.%1()").arg(QLatin1String(d.alias))
                : QStringLiteral("lemon.%1('x')").arg(QLatin1String(d.alias));
        const Interprete::Resultado r = i.correr(conElAlias);
        QVERIFY2(r.bien, qPrintable(QStringLiteral("%1: %2")
                                        .arg(QLatin1String(d.alias), r.porque)));
        QCOMPARE(cartero.ultimoVerbo, QString::fromLatin1(d.nombre));
        ++probados;
    }
    QVERIFY2(probados >= 8, "casi ningun verbo se probo por su alias");
}

// Lo que devuelve tiene que ser **una tabla de Lua usable**, no una cadena que
// la macro tenga que analizar. El ejemplo de §1 escribe `cosa.extension` sin
// mirar nada.
void PruebaVerbos::loQueDevuelveUnVerboEsUnaTablaUsable() {
    Interprete i;
    CarteroDeMentira cartero;
    i.establecerCartero(cartero.comoFuncion());

    QJsonArray lista;
    for (const char* nombre : {"foto.jpg", "informe.pdf"}) {
        QJsonObject o;
        o.insert(QStringLiteral("path"),
                 QStringLiteral("D:/d/") + QLatin1String(nombre));
        o.insert(QStringLiteral("name"), QLatin1String(nombre));
        o.insert(QStringLiteral("extension"),
                 QString::fromLatin1(nombre).section(QLatin1Char('.'), -1));
        o.insert(QStringLiteral("size"), 1234);
        lista.append(o);
    }
    cartero.queContestar = lista;

    // Contarla, recorrerla e ir por sus campos. Si esto funciona, es una tabla.
    const Interprete::Resultado cuantos =
        i.correr(QStringLiteral("return #lemon.search('*')"));
    QVERIFY2(cuantos.bien, qPrintable(cuantos.porque));
    QCOMPARE(cuantos.valor, QStringLiteral("2"));

    const Interprete::Resultado campos = i.correr(QStringLiteral(
        "local t = lemon.search('*') local r = '' "
        "for _, c in ipairs(t) do r = r .. c.name .. '|' .. c.extension .. ';' end "
        "return r"));
    QVERIFY2(campos.bien, qPrintable(campos.porque));
    QCOMPARE(campos.valor, QStringLiteral("foto.jpg|jpg;informe.pdf|pdf;"));

    // Y un entero vuelve como entero, sin un «.0» colgando: `cosa.size` se
    // enseña tal cual en una macro.
    const Interprete::Resultado tamano =
        i.correr(QStringLiteral("return tostring(lemon.search('*')[1].size)"));
    QCOMPARE(tamano.valor, QStringLiteral("1234"));

    // Un verbo que no devuelve nada da `nil`, no una cadena vacía: es lo que
    // contesta `details` de algo que no está, y la macro lo distingue.
    cartero.queContestar = QJsonValue();
    const Interprete::Resultado nada =
        i.correr(QStringLiteral("return type(lemon.details('D:/x'))"));
    QCOMPARE(nada.valor, QStringLiteral("nil"));
}

// Un verbo que falla es un error de Lua, y la macro puede atraparlo y decidir.
void PruebaVerbos::unVerboQueFallaSePuedeAtrapar() {
    Interprete i;
    CarteroDeMentira cartero;
    i.establecerCartero(cartero.comoFuncion());
    cartero.queFallo = QStringLiteral("no hay nada en D:/no-existe");

    const Interprete::Resultado sinAtrapar =
        i.correr(QStringLiteral("return lemon.details('D:/no-existe')"));
    QVERIFY(!sinAtrapar.bien);
    QVERIFY2(sinAtrapar.porque.contains(QStringLiteral("D:/no-existe")),
             qPrintable(sinAtrapar.porque));

    const Interprete::Resultado atrapado = i.correr(QStringLiteral(
        "local bien = pcall(function() return lemon.details('D:/x') end) "
        "if bien then return 'paso' end return 'atrapado'"));
    QVERIFY2(atrapado.bien, qPrintable(atrapado.porque));
    QCOMPARE(atrapado.valor, QStringLiteral("atrapado"));
}

// Con los argumentos mal, la petición **no sale del proceso**. Lemon no tiene
// que defenderse de lo que ya se ve desde dentro.
void PruebaVerbos::unVerboConMalosArgumentosNiSiquieraSale() {
    Interprete i;
    CarteroDeMentira cartero;
    i.establecerCartero(cartero.comoFuncion());
    cartero.queContestar = QJsonValue(true);

    const int antes = cartero.cuantasVeces;

    const Interprete::Resultado faltan = i.correr(QStringLiteral("return lemon.move()"));
    QVERIFY(!faltan.bien);
    QVERIFY2(faltan.porque.contains(QStringLiteral("move")), qPrintable(faltan.porque));

    const Interprete::Resultado sobran =
        i.correr(QStringLiteral("return lemon.exists('a', 'b', 'c')"));
    QVERIFY(!sobran.bien);

    QCOMPARE(cartero.cuantasVeces, antes);
}

// La regla de la subfase, comprobada: **ningún verbo hace nada por su cuenta**.
//
// Con un cartero que siempre dice que no, **todos** tienen que fallar. Si alguno
// funcionara, es que estaba haciendo el trabajo aquí dentro en vez de pedirlo.
void PruebaVerbos::ningunVerboHaceNadaPorSuCuenta() {
    Interprete i;
    CarteroDeMentira cartero;
    cartero.queFallo = QStringLiteral("no");
    i.establecerCartero(cartero.comoFuncion());

    for (const DefinicionVerbo& d : catalogoDeVerbos()) {
        QStringList args;
        for (int n = 0; n < d.minimo; ++n) args.append(QStringLiteral("'x'"));
        const Interprete::Resultado r =
            i.correr(QStringLiteral("return lemon.%1(%2)")
                         .arg(QLatin1String(d.nombre), args.join(QLatin1Char(','))));
        QVERIFY2(!r.bien, qPrintable(QStringLiteral("«%1» hizo algo sin preguntar")
                                         .arg(QLatin1String(d.nombre))));
    }
    // Y todos preguntaron: ninguno se qued\u00f3 corto por el camino.
    QCOMPARE(cartero.cuantasVeces, int(catalogoDeVerbos().size()));
}

// Los permisos no se comprueban hasta la 2.3, pero **cada verbo ya declara el
// suyo**: así 2.3 solo tiene que añadir la comprobación, no reescribir cómo
// pasan las peticiones.
void PruebaVerbos::cadaVerboDeclaraSuPermiso() {
    for (const DefinicionVerbo& d : catalogoDeVerbos()) {
        // `Ninguno` es una respuesta válida —hablar con quien la ejecuta no
        // alcanza nada— pero solo para los que hablan.
        const QString nombre = QString::fromLatin1(d.nombre);
        const bool soloHabla = nombre == QLatin1String("say")
                               || nombre == QLatin1String("message")
                               || nombre == QLatin1String("progress")
                               || nombre == QLatin1String("ask")
                               || nombre == QLatin1String("pick_file");
        // Y los de Lemon Pie que **solo describen el caso**: declarar un caso,
        // abrir un paso, decir el esperado, comparar dos textos. Ninguno
        // alcanza nada de fuera, y pedirles permiso seria pedir permiso para
        // escribir un comentario.
        //
        // Los que si tocan algo —`evidence.query` consulta una base,
        // `evidence.shot` mira el navegador— llevan **el permiso de lo que
        // hacen**, y por eso no estan en esta lista.
        static const QStringList kSoloDescriben = {
            QStringLiteral("case"),           QStringLiteral("step_start"),
            QStringLiteral("step_end"),       QStringLiteral("expected"),
            QStringLiteral("actual"),         QStringLiteral("selectors"),
            QStringLiteral("assert_equal"),   QStringLiteral("assert_true"),
            QStringLiteral("assert_contains"),QStringLiteral("assert_match"),
            QStringLiteral("assert_rows"),    QStringLiteral("evidence_note"),
            QStringLiteral("evidence_table"), QStringLiteral("evidence_json"),
        };
        if (soloHabla || kSoloDescriben.contains(nombre)) {
            QCOMPARE(d.permiso, Permiso::Ninguno);
            continue;
        }
        QVERIFY2(d.permiso != Permiso::Ninguno,
                 qPrintable(QStringLiteral("«%1» no dice a qué permiso pertenece")
                                .arg(nombre)));
        // Y el nombre del permiso es estable: de él depende que una macro
        // arranque, así que no puede depender del idioma.
        Permiso p = Permiso::Ninguno;
        QVERIFY(permisoDesdeNombre(nombreDePermiso(d.permiso), &p));
        QCOMPARE(p, d.permiso);
    }

    // Los ocho de §6 existen todos, aunque `run` y `net` todavía no tengan verbo.
    for (const char* n : {"read", "open", "move", "trash", "favorites", "clipboard",
                          "run", "net"}) {
        Permiso p = Permiso::Ninguno;
        QVERIFY2(permisoDesdeNombre(QString::fromLatin1(n), &p), n);
    }
}

LEMON_PRUEBA(PruebaVerbos);

#include "tst_verbos.moc"
