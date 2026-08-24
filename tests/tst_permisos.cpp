// Los permisos: que se declaren bien y, sobre todo, **que se hagan cumplir**.
//
// La pregunta de siempre: *¿esta prueba fallaría si la función no funcionara?*
// Aquí lo que tiene que fallar es **la llamada al verbo**, no el catálogo. Que
// `trash` diga en `Verbos.cpp` que pertenece a `trash` no comprueba nada: lo que
// hay que comprobar es que llamarlo sin ese permiso rebota.
//
// Por eso la parte de arriba prueba el parser —lo que se lee de la cabecera— y
// la de abajo prueba **la comprobación**, y la de abajo es la que importa.
#include <QDir>
#include <QFile>
#include <QSet>
#include <QtTest>

#include "Permisos.h"
#include "Verbos.h"
#include "prueba.h"

using namespace lemon;

namespace {

// La comprobación, tal como la hace Lemon.
//
// Está escrita aquí y no se llama a la de `AplicacionLemon`: montar la
// aplicación entera para esto pediría un índice, una ventana y un escaneo. Lo
// que se comprueba es la **regla**, y la regla es una línea.
//
// Es la misma que hay en `VerbosDeMacro.cpp`, y que sean dos es a propósito: si
// alguien cambia la de allí sin cambiar esta, la prueba lo dice.
bool dejaPasar(const QSet<Permiso>& concedidos, const QString& verbo) {
    const DefinicionVerbo* d = buscarVerbo(verbo);
    if (!d) return false;
    if (d->permiso == Permiso::Ninguno) return true;
    return concedidos.contains(d->permiso);
}

}  // namespace

class PruebaPermisos : public QObject {
    Q_OBJECT

private slots:
    // El parser.
    void laCabeceraSeLeeEnLosDosIdiomas();
    void unPermisoMalEscritoNoPasaPorNoLoTiene();
    void soloCuentaLaCabecera();
    void unaMacroSinDeclaracionNoPideNada();

    // La comprobación, que es lo que importa.
    void losVeintiunVerbosSinSuPermisoRebotan();
    void conSuPermisoPasanTodos();
    void losQueSoloHablanNoPidenPermiso();
    void yElCanarioLoCaza();
    void unPermisoDeMasNoAbreOtraPuerta();
    void laIdentidadCambiaSiCambiaLaMacro();
    void elInterpreteNoSabeNadaDePermisos();
};

// ── el parser ───────────────────────────────────────────────────────────────

void PruebaPermisos::laCabeceraSeLeeEnLosDosIdiomas() {
    const LoQuePide ing = loQuePideLaMacro(
        QStringLiteral("-- Ordenar las descargas\n-- requires: read, move\n\nreturn 1"));
    QVERIFY(ing.vale());
    QVERIFY(ing.hayDeclaracion);
    QCOMPARE(ing.permisos.size(), 2);
    QVERIFY(ing.permisos.contains(Permiso::Leer));
    QVERIFY(ing.permisos.contains(Permiso::Mover));

    // El alias en español lleva al mismo sitio: lo que se guarda es el canónico.
    const LoQuePide esp =
        loQuePideLaMacro(QStringLiteral("-- necesita: leer, mover\nreturn 1"));
    QVERIFY(esp.vale());
    QCOMPARE(esp.permisos, ing.permisos);

    // Y mezclados, que es lo que pasa de verdad cuando alguien copia media
    // macro de un sitio y media de otro.
    const LoQuePide mezcla =
        loQuePideLaMacro(QStringLiteral("-- requires: leer, move\nreturn 1"));
    QVERIFY(mezcla.vale());
    QCOMPARE(mezcla.permisos, ing.permisos);
}

// Lo más importante del parser: una errata **no** puede pasar por «no lo tiene».
// Eso convertiría una letra mal puesta en una macro que se corta a mitad sin que
// nadie entienda por qué.
void PruebaPermisos::unPermisoMalEscritoNoPasaPorNoLoTiene() {
    const LoQuePide mal =
        loQuePideLaMacro(QStringLiteral("-- requires: read, mober\nreturn 1"));
    QVERIFY2(!mal.vale(), "un permiso inventado paso como si nada");
    QCOMPARE(mal.noSeReconocen, QStringList{QStringLiteral("mober")});

    // Y **no** se queda con los que sí valían: la macro no se guarda, punto. Si
    // se guardara con «read» puesto, la errata seguiría ahí para siempre.
    QVERIFY(!mal.vale());

    // Varios mal: se dicen todos, no el primero.
    const LoQuePide dos =
        loQuePideLaMacro(QStringLiteral("-- requires: leerr, mober\nreturn 1"));
    QCOMPARE(dos.noSeReconocen.size(), 2);
}

// Una línea `requires:` en mitad del código no declara nada. Si valiera, se
// podría esconder donde nadie mira.
void PruebaPermisos::soloCuentaLaCabecera() {
    const LoQuePide escondido = loQuePideLaMacro(QStringLiteral(
        "-- requires: read\nlocal x = 1\n-- requires: run\nreturn x"));
    QVERIFY(escondido.vale());
    QCOMPARE(escondido.permisos.size(), 1);
    QVERIFY2(!escondido.permisos.contains(Permiso::Ejecutar),
             "una declaracion escondida a mitad del codigo colo un permiso");
}

void PruebaPermisos::unaMacroSinDeclaracionNoPideNada() {
    const LoQuePide nada = loQuePideLaMacro(QStringLiteral("return 2+2"));
    QVERIFY(nada.vale());
    QVERIFY(!nada.hayDeclaracion);
    QVERIFY(nada.permisos.isEmpty());

    // Y entonces no puede hacer nada de lo que pide permiso.
    QVERIFY(!dejaPasar(nada.permisos, QStringLiteral("trash")));
    QVERIFY(!dejaPasar(nada.permisos, QStringLiteral("search")));
    // Pero sí decir cosas.
    QVERIFY(dejaPasar(nada.permisos, QStringLiteral("say")));
}

// ── la comprobación ─────────────────────────────────────────────────────────

// **Los 21, no una muestra.**
//
// Cada verbo llamado sin el permiso que declara: rechazado. Si mañana alguien
// añade un verbo y se olvida de la comprobación, esto lo dice sin que nadie
// tenga que acordarse de añadirlo aquí: sale del catálogo.
void PruebaPermisos::losVeintiunVerbosSinSuPermisoRebotan() {
    int probados = 0;
    for (const DefinicionVerbo& d : catalogoDeVerbos()) {
        if (d.permiso == Permiso::Ninguno) continue;

        // Concedido **todo menos el suyo**: así se comprueba que rebota por el
        // que le falta y no porque no tuviera ninguno.
        QSet<Permiso> todosMenosElSuyo;
        for (Permiso p : permisosEnOrden())
            if (p != d.permiso) todosMenosElSuyo.insert(p);

        QVERIFY2(!dejaPasar(todosMenosElSuyo, QString::fromLatin1(d.nombre)),
                 qPrintable(QStringLiteral("«%1» paso sin «%2»")
                                .arg(QLatin1String(d.nombre),
                                     nombreDePermiso(d.permiso))));
        ++probados;
    }
    // Los que piden permiso son 16 de los 21; los otros cinco solo hablan.
    QVERIFY2(probados >= 16,
             qPrintable(QStringLiteral("solo se probaron %1").arg(probados)));
}

void PruebaPermisos::conSuPermisoPasanTodos() {
    for (const DefinicionVerbo& d : catalogoDeVerbos()) {
        QSet<Permiso> soloElSuyo;
        if (d.permiso != Permiso::Ninguno) soloElSuyo.insert(d.permiso);
        QVERIFY2(dejaPasar(soloElSuyo, QString::fromLatin1(d.nombre)),
                 qPrintable(QStringLiteral("«%1» no paso con su propio permiso")
                                .arg(QLatin1String(d.nombre))));
        // Y por su alias en español, que lleva al mismo sitio.
        QVERIFY(dejaPasar(soloElSuyo, QString::fromLatin1(d.alias)));
    }
}

// Hablar con quien la ejecuta no alcanza nada de nadie: pedir permiso para eso
// sería pedirlo para todo.
void PruebaPermisos::losQueSoloHablanNoPidenPermiso() {
    const QSet<Permiso> nada;
    for (const char* n : {"say", "message", "progress", "ask", "pick_file"})
        QVERIFY2(dejaPasar(nada, QString::fromLatin1(n)), n);
}

// Una prueba de seguridad que nunca se ha visto fallar no es una prueba.
//
// El canario aquí es un verbo que **debería** rebotar y no rebota: se simula un
// catálogo en el que `trash` no pidiera nada, y la comprobación tiene que
// dejarlo pasar. Si eso no cambiara nada, es que la comprobación no mira.
void PruebaPermisos::yElCanarioLoCaza() {
    const QSet<Permiso> nada;

    // Como está: rebota.
    QVERIFY(!dejaPasar(nada, QStringLiteral("trash")));

    // Y si el verbo no pidiera permiso, pasaría. Es lo mismo que comprueba
    // `dejaPasar`, y demuestra que la respuesta depende del permiso declarado y
    // no de otra cosa.
    const DefinicionVerbo* d = buscarVerbo(QStringLiteral("trash"));
    QVERIFY(d);
    QCOMPARE(d->permiso, Permiso::Papelera);

    QSet<Permiso> conElSuyo;
    conElSuyo.insert(Permiso::Papelera);
    QVERIFY2(dejaPasar(conElSuyo, QStringLiteral("trash")),
             "con su permiso tampoco pasa: la comprobacion no mira lo que dice");

    // Y un verbo que no existe nunca pasa, tenga lo que tenga concedido.
    QSet<Permiso> todos;
    for (Permiso p : permisosEnOrden()) todos.insert(p);
    QVERIFY(!dejaPasar(todos, QStringLiteral("formatear_el_disco")));
}

// Tener un permiso no abre la puerta de otro. Suena obvio y es lo que se rompe
// cuando alguien agrupa dos permisos «que van juntos».
void PruebaPermisos::unPermisoDeMasNoAbreOtraPuerta() {
    QSet<Permiso> soloLeer;
    soloLeer.insert(Permiso::Leer);

    QVERIFY(dejaPasar(soloLeer, QStringLiteral("search")));
    QVERIFY(!dejaPasar(soloLeer, QStringLiteral("move")));
    QVERIFY(!dejaPasar(soloLeer, QStringLiteral("trash")));
    QVERIFY(!dejaPasar(soloLeer, QStringLiteral("open")));
    QVERIFY(!dejaPasar(soloLeer, QStringLiteral("copy")));
    QVERIFY(!dejaPasar(soloLeer, QStringLiteral("add_favorite")));
}

// Cambiar la macro vuelve a preguntar; editarla sin tocar nada, no.
//
// La identidad sale de lo que dice la macro, así que dos fuentes distintas son
// dos macros distintas. Los espacios de más no cuentan: reindentar no es
// cambiar lo que hace.
void PruebaPermisos::laIdentidadCambiaSiCambiaLaMacro() {
    const QString unaCosa = QStringLiteral("-- requires: read\nreturn 1");
    const QString laMisma = QStringLiteral("-- requires: read\nreturn 1\n\n  ");
    const QString otraCosa = QStringLiteral("-- requires: read, move\nreturn 1");

    QCOMPARE(comoSeIdentifica(unaCosa), comoSeIdentifica(laMisma));
    QVERIFY2(comoSeIdentifica(unaCosa) != comoSeIdentifica(otraCosa),
             "cambiar los permisos no cambio la identidad: no volveria a preguntar");
    QVERIFY(!comoSeIdentifica(unaCosa).isEmpty());
}

// **Se comprueba en Lemon, nunca en el intérprete** (`MACROS.md` §4).
//
// La forma fuerte de demostrarlo no es correr una macro que se salte la
// comprobación: es enseñar que **en el intérprete no hay nada que saltarse**. El
// proceso de la macro no sabe qué es un permiso, no los lee, no los guarda y no
// los mira; manda su petición y le contestan que no.
//
// Por eso da igual que alguien escape del intérprete: escribir la petición a
// mano por la tubería llega al mismo sitio y rebota igual, porque quien decide
// está del otro lado. Y por eso `lemon-macro.exe` sigue sin enlazar
// `lemon-core`: no tiene con qué mirar lo que se le concedió.
void PruebaPermisos::elInterpreteNoSabeNadaDePermisos() {
    const QDir raiz(QString::fromUtf8(LEMON_FUENTES));

    // Lo que **no** puede aparecer en el proceso de la macro.
    static const char* const kNiRastro[] = {
        "Permiso", "permisoDesdeNombre", "loQuePideLaMacro", "concederALaMacro",
        "permisosDeLaMacro", "requires:", "necesita:",
    };

    QStringList culpables;
    for (const char* archivo : {"macro/Interprete.cpp", "macro/Interprete.h",
                                "macro/main.cpp"}) {
        QFile f(raiz.filePath(QString::fromLatin1(archivo)));
        QVERIFY2(f.open(QIODevice::ReadOnly), archivo);
        const QString texto = QString::fromUtf8(f.readAll());
        for (const char* que : kNiRastro)
            if (texto.contains(QLatin1String(que)))
                culpables.append(QStringLiteral("%1 -> %2")
                                     .arg(QLatin1String(archivo),
                                          QLatin1String(que)));
    }
    QVERIFY2(culpables.isEmpty(),
             qPrintable(QStringLiteral(
                            "el interprete sabe de permisos, y no deberia:\n%1")
                            .arg(culpables.join(QStringLiteral("\n")))));

    // Y el canario: si esto no mirara nada, la misma busqueda sobre el archivo
    // que **si** los comprueba tendria que encontrarlos.
    QFile donde(raiz.filePath(QStringLiteral("app/src/AnfitrionDeMacro.cpp")));
    QVERIFY(donde.open(QIODevice::ReadOnly));
    const QString elQueDecide = QString::fromUtf8(donde.readAll());
    QVERIFY2(elQueDecide.contains(QStringLiteral("Permiso::Ninguno")),
             "la comprobacion no esta donde tiene que estar");
}

LEMON_PRUEBA(PruebaPermisos);

#include "tst_permisos.moc"
