// La wiki: que se pueda construir, que no mienta y que no llame a nadie.
//
// Lo que se comprueba aquí es lo que la haría inútil: un enlace roto, una
// petición a un dominio de fuera, una construcción que da algo distinto cada
// vez, o una orden nueva de la consola que no aparece porque alguien se olvidó
// de escribirla dos veces.
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "Markdown.h"
#include "Paginas.h"
#include "Plantilla.h"
#include "lemon/Ordenes.h"
#include "prueba.h"

using namespace lemon;

namespace {

QString leer(const QString& ruta) {
    QFile f(ruta);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    return QString::fromUtf8(f.readAll());
}

QString raizDelProyecto() { return QString::fromUtf8(LEMON_FUENTES); }

}  // namespace

class PruebaWiki : public QObject {
    Q_OBJECT

private slots:
    void elMarkdownSeConvierteEnteroYBien();
    void losTitulosTienenEnlacePermanenteYEstable();
    void construirDosVecesDaExactamenteLoMismo();
    void ningunEnlaceRotoNiAnclaQueNoExista();
    void ningunaPeticionAUnDominioDeFuera();
    void seAbreConDobleClicYElBuscadorFunciona();
    void unaOrdenNuevaApareceSinTocarLaWiki();
    void lasDosLenguasTienenLasMismasPaginas();
    void ningunaPaginaEnseniaElOtroIdioma();
    void lasCapturasDeLaAyudaCuadranConSuCaso();
};

void PruebaWiki::elMarkdownSeConvierteEnteroYBien() {
    QList<Seccion> secciones;
    const QString html = Markdown::aHtml(QStringLiteral(R"(# Título

Un párrafo con **fuerte**, *énfasis*, `código` y un [enlace](otra.html).

## Una lista

- uno
- dos

1. primero
2. segundo

> Una cita.

| a | b |
|---|---|
| 1 | 2 |

```
un bloque
con **asteriscos** que no son negrita
```

---
)"),
                                         &secciones);

    QVERIFY(html.contains(QStringLiteral("<h1 id=\"titulo\"")));
    QVERIFY(html.contains(QStringLiteral("<strong>fuerte</strong>")));
    QVERIFY(html.contains(QStringLiteral("<em>énfasis</em>")));
    QVERIFY(html.contains(QStringLiteral("<code>código</code>")));
    QVERIFY(html.contains(QStringLiteral("<a href=\"otra.html\">enlace</a>")));
    QVERIFY(html.contains(QStringLiteral("<ul>")));
    QVERIFY(html.contains(QStringLiteral("<ol>")));
    QVERIFY(html.contains(QStringLiteral("<blockquote>")));
    QVERIFY(html.contains(QStringLiteral("<table>")));
    QVERIFY(html.contains(QStringLiteral("<th>a</th>")));
    QVERIFY(html.contains(QStringLiteral("<hr>")));

    // Dentro de un bloque de código no hay negrita: hay asteriscos.
    QVERIFY(html.contains(QStringLiteral("con **asteriscos**")));

    QCOMPARE(secciones.size(), 2);
    QCOMPARE(secciones.first().ancla, QStringLiteral("titulo"));
}

// El enlace permanente es lo que se manda por ahí cuando alguien dice «mira
// esto». Si cambia, el enlace se rompe.
void PruebaWiki::losTitulosTienenEnlacePermanenteYEstable() {
    QCOMPARE(Markdown::anclaDe(QStringLiteral("Cómo está hecho")),
             QStringLiteral("como-esta-hecho"));
    // Con acentos o sin ellos, el mismo: se pliega como se pliega todo en Lemon.
    QCOMPARE(Markdown::anclaDe(QStringLiteral("Como esta hecho")),
             Markdown::anclaDe(QStringLiteral("Cómo está hecho")));
    // Y la puntuación no deja guiones colgando.
    QCOMPARE(Markdown::anclaDe(QStringLiteral("4. Rendimiento —")),
             QStringLiteral("4-rendimiento"));
}

void PruebaWiki::construirDosVecesDaExactamenteLoMismo() {
    QTemporaryDir uno, dos;
    QVERIFY(uno.isValid() && dos.isValid());

    QString porque;
    QVERIFY2(Paginas::construir(raizDelProyecto(), uno.path(), &porque) > 0,
             qPrintable(porque));
    QVERIFY2(Paginas::construir(raizDelProyecto(), dos.path(), &porque) > 0,
             qPrintable(porque));

    // Byte a byte. Si algo cambiara entre dos construcciones seguidas —una
    // fecha, un orden que depende de un hash— cada commit traería un diff
    // entero de la wiki y nadie podría ver qué cambió de verdad.
    QDirIterator it(uno.path(), QDir::Files, QDirIterator::Subdirectories);
    int cuantos = 0;
    while (it.hasNext()) {
        const QString a = it.next();
        const QString rel = QDir(uno.path()).relativeFilePath(a);
        const QString b = QDir(dos.path()).filePath(rel);
        QVERIFY2(QFile::exists(b), qPrintable(rel));
        QCOMPARE(leer(a), leer(b));
        ++cuantos;
    }
    QVERIFY(cuantos > 10);
}

void PruebaWiki::ningunEnlaceRotoNiAnclaQueNoExista() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString porque;
    QVERIFY2(Paginas::construir(raizDelProyecto(), dir.path(), &porque) > 0,
             qPrintable(porque));

    static const QRegularExpression deEnlace(
        QStringLiteral("(?:href|src)=\"([^\"#:]+)(#[^\"]*)?\""));

    QStringList rotos;
    QDirIterator it(dir.path(), {QStringLiteral("*.html")}, QDir::Files,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString archivo = it.next();
        const QDir suya = QFileInfo(archivo).absoluteDir();
        const QString html = leer(archivo);

        auto cada = deEnlace.globalMatch(html);
        while (cada.hasNext()) {
            const QString destino = cada.next().captured(1);
            if (destino.isEmpty()) continue;
            if (!QFileInfo::exists(suya.absoluteFilePath(destino)))
                rotos.append(QStringLiteral("%1 → %2")
                                 .arg(QFileInfo(archivo).fileName(), destino));
        }
    }
    QVERIFY2(rotos.isEmpty(), qPrintable(rotos.join(QStringLiteral("\n"))));
}

// Se abre sin internet y se puede meter en el paquete del producto.
void PruebaWiki::ningunaPeticionAUnDominioDeFuera() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString porque;
    QVERIFY(Paginas::construir(raizDelProyecto(), dir.path(), &porque) > 0);

    QStringList culpables;
    QDirIterator it(dir.path(), {QStringLiteral("*.html"), QStringLiteral("*.css"),
                                 QStringLiteral("*.js")},
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString archivo = it.next();
        const QString texto = leer(archivo);
        // Se miran las peticiones, no las menciones: un enlace dentro de un
        // párrafo es texto, y una etiqueta que trae algo de fuera no lo es.
        static const QRegularExpression trae(
            QStringLiteral("(?:src|href)=\"https?://|@import|fonts\\.googleapis"));
        if (trae.match(texto).hasMatch())
            culpables.append(QFileInfo(archivo).fileName());
    }
    QVERIFY2(culpables.isEmpty(), qPrintable(culpables.join(QStringLiteral(", "))));
}

// Abrir `index.html` con doble clic tiene que dar una wiki entera, buscador
// incluido.
//
// Esto se escribió después de verlo fallar: el índice del buscador se traía con
// `XMLHttpRequest`, que funciona servido por HTTP y **falla en silencio** en
// `file://`, porque un navegador no deja que una página del disco pida otro
// archivo, ni el de al lado. La wiki se veía perfecta y el buscador no
// encontraba nada, sin decir por qué. La prueba de «nada de fuera» no lo cazó:
// miraba dominios, y esto no era un dominio.
void PruebaWiki::seAbreConDobleClicYElBuscadorFunciona() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString porque;
    QVERIFY2(Paginas::construir(raizDelProyecto(), dir.path(), &porque) > 0,
             qPrintable(porque));

    // Nada que vaya a buscar un archivo al vuelo, venga de donde venga.
    static const QRegularExpression pide(
        QStringLiteral("XMLHttpRequest|\\bfetch\\s*\\(|navigator\\.sendBeacon|"
                       "new\\s+EventSource|new\\s+WebSocket|import\\s*\\("));

    QStringList culpables;
    QDirIterator it(dir.path(), {QStringLiteral("*.html"), QStringLiteral("*.js")},
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString archivo = it.next();
        if (pide.match(leer(archivo)).hasMatch())
            culpables.append(QFileInfo(archivo).fileName());
    }
    QVERIFY2(culpables.isEmpty(), qPrintable(culpables.join(QStringLiteral(", "))));

    // Y el índice del buscador está ahí, puesto por un guión que la página carga.
    const QString indice =
        leer(QDir(dir.path()).filePath(QStringLiteral("buscar.js")));
    QVERIFY(indice.startsWith(QStringLiteral("window.LEMON_INDICE=")));
    QVERIFY(indice.contains(QStringLiteral("\"lang\":\"es\"")));
    QVERIFY(indice.contains(QStringLiteral("\"lang\":\"en\"")));

    // Cada página lo trae, y antes del guión que lo usa.
    const QString html =
        leer(QDir(dir.path()).filePath(QStringLiteral("en/cli.html")));
    QVERIFY(html.contains(QStringLiteral("<script src=\"../buscar.js\"></script>")));
    QVERIFY(html.indexOf(QStringLiteral("buscar.js"))
            < html.indexOf(QStringLiteral("wiki.js")));

    // Y no queda ningún `buscar.json` huérfano al que nadie apunte.
    QVERIFY(!QFile::exists(QDir(dir.path()).filePath(QStringLiteral("buscar.json"))));
}

// La página de la consola sale del propio catálogo. Es lo que hace que no pueda
// quedarse vieja.
void PruebaWiki::unaOrdenNuevaApareceSinTocarLaWiki() {
    const QString md = Paginas::consolaEnMarkdown(QStringLiteral("en"));

    for (const DefinicionOrden& d : catalogoDeOrdenes()) {
        QVERIFY2(md.contains(QStringLiteral("## %1").arg(d.nombre)),
                 qPrintable(QStringLiteral("la wiki no nombra «%1»").arg(d.nombre)));
        QVERIFY2(md.contains(d.comoSeUsa),
                 qPrintable(QStringLiteral("falta cómo se usa «%1»").arg(d.nombre)));
        // Y sus alias, que valen y van a seguir valiendo: si no salen, nadie
        // sabe que existen.
        for (const QString& a : d.alias)
            QVERIFY2(md.contains(QStringLiteral("`%1`").arg(a)),
                     qPrintable(QStringLiteral("falta el alias «%1»").arg(a)));
    }

    // Y los códigos de salida, que es lo que mira un script.
    for (const QJsonValue& v : codigosDeSalida())
        QVERIFY(md.contains(QStringLiteral("`%1`")
                                .arg(v.toObject().value(QStringLiteral("code")).toInt())));
}

// Media wiki en cada idioma es peor que ninguna, y no se ve hasta que alguien
// la abre.
void PruebaWiki::lasDosLenguasTienenLasMismasPaginas() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString porque;
    QVERIFY(Paginas::construir(raizDelProyecto(), dir.path(), &porque) > 0);

    const QStringList en =
        QDir(QDir(dir.path()).filePath(QStringLiteral("en"))).entryList(QDir::Files,
                                                                       QDir::Name);
    const QStringList es =
        QDir(QDir(dir.path()).filePath(QStringLiteral("es"))).entryList(QDir::Files,
                                                                       QDir::Name);
    QVERIFY(!en.isEmpty());
    QCOMPARE(en, es);

    // Y el selector de idioma conserva la página donde estás.
    const QString html =
        leer(QDir(dir.path()).filePath(QStringLiteral("en/cli.html")));
    QVERIFY(html.contains(QStringLiteral("../es/cli.html")));
}

// Las mismas páginas en los dos idiomas no basta: pueden estar las catorce y
// que siete de ellas enseñen el mismo texto en español.
//
// Eso es lo que pasaba. `macros`, `history` y `by-hand` leían el mismo archivo
// para los dos idiomas, y la referencia del código sacaba las cabeceras, que
// están comentadas en español. La wiki decía catorce páginas y cuatro de las
// inglesas no lo eran. Se veía perfecta y nadie lo notó hasta que se miró.
void PruebaWiki::ningunaPaginaEnseniaElOtroIdioma() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString porque;
    QVERIFY2(Paginas::construir(raizDelProyecto(), dir.path(), &porque) > 0,
             qPrintable(porque));

    // Se compara el texto, no el HTML: la plantilla, el menú y el pie ya vienen
    // traducidos y sacarían adelante una página que por dentro es toda igual.
    static const QRegularExpression etiquetas(QStringLiteral("<[^>]*>"));
    static const QRegularExpression espacios(QStringLiteral("\\s+"));
    const auto soloTexto = [](QString html) {
        html.remove(etiquetas);
        return html.replace(espacios, QStringLiteral(" ")).trimmed();
    };

    QStringList iguales;
    const QDir carpetaEn(QDir(dir.path()).filePath(QStringLiteral("en")));
    for (const QString& nombre :
         carpetaEn.entryList({QStringLiteral("*.html")}, QDir::Files, QDir::Name)) {
        const QString en = soloTexto(leer(carpetaEn.filePath(nombre)));
        const QString es = soloTexto(
            leer(QDir(dir.path()).filePath(QStringLiteral("es/") + nombre)));
        QVERIFY2(!en.isEmpty(), qPrintable(nombre));
        if (en == es) iguales.append(nombre);
    }

    QVERIFY2(iguales.isEmpty(),
             qPrintable(QStringLiteral(
                            "estas páginas dicen lo mismo en los dos idiomas, o "
                            "sea que una de las dos no está traducida:\n%1")
                            .arg(iguales.join(QStringLiteral("\n")))));

    // Y la otra mitad: cada cabecera pública tiene que traer su bloque en
    // inglés, porque de ahí sale la página de la referencia del código.
    const QDir cabeceras(
        QDir(raizDelProyecto()).filePath(QStringLiteral("core/include/lemon")));
    QStringList sinIngles;
    for (const QFileInfo& f :
         cabeceras.entryInfoList({QStringLiteral("*.h")}, QDir::Files, QDir::Name)) {
        const QString texto = leer(f.absoluteFilePath());
        if (!texto.contains(QString::fromUtf8("\u2500\u2500 EN")))
            sinIngles.append(f.fileName());
    }
    QVERIFY2(sinIngles.isEmpty(),
             qPrintable(QStringLiteral("sin cabecera en inglés: %1")
                            .arg(sinIngles.join(QStringLiteral(", ")))));
}

// Las capturas de la ayuda: que existan, que las haga alguien, y que no sobre
// ninguna.
//
// Hay tres piezas y tienen que cuadrar las tres. El caso `ayuda.lemontest` las
// **hace**, `AYUDA.md` y `AYUDA.en.md` las **ensenan**, y en `wiki/capturas`
// **estan**. Cada pareja que se descuadra rompe la ayuda de una manera
// distinta, y ninguna de las tres se rompe con un error:
//
//   - una captura que el caso hace y nadie ensena se queda ahi, vieja, sin que
//     se note;
//   - una que la ayuda ensena y el caso no hace sale como un hueco;
//   - y una que la ayuda ensena con otro nombre —renombrar «favoritos.png» sin
//     tocar el texto— ensena otra cosa, que es lo peor de los tres: quien lee
//     se cree lo que ve.
//
// De ahi que se comprueben las tres a la vez. Lo que se protege es el orden:
// **primero las capturas, despues la wiki**. Si alguien publica sin rehacerlas,
// los nombres siguen cuadrando y esto no lo caza; pero si alguien cambia el
// caso, la ayuda o los archivos por separado, se entera en la misma vuelta.
void PruebaWiki::lasCapturasDeLaAyudaCuadranConSuCaso() {
    const QDir raiz(raizDelProyecto());

    // ── lo que hace el caso ──────────────────────────────────────────────
    const QString guion =
        leer(raiz.filePath(QStringLiteral("pruebas/capturas/ayuda.lemontest")));
    QVERIFY2(!guion.isEmpty(), "no esta el caso de las capturas");

    static const QRegularExpression queRetrata(
        QStringLiteral("screenshot:\\s*wiki/capturas/([A-Za-z0-9_.-]+\\.png)"));
    QStringList lasQueHaceElCaso;
    auto i = queRetrata.globalMatch(guion);
    while (i.hasNext()) lasQueHaceElCaso.append(i.next().captured(1));
    QVERIFY2(!lasQueHaceElCaso.isEmpty(), "el caso no retrata nada");

    // ── lo que ensena la ayuda, en los dos idiomas ───────────────────────
    static const QRegularExpression queEnsena(
        QStringLiteral("!\\[[^\\]]*\\]\\(capturas/([A-Za-z0-9_.-]+\\.png)\\)"));
    const auto ensenadasPor = [&](const QString& doc) {
        QStringList v;
        auto m = queEnsena.globalMatch(leer(raiz.filePath(doc)));
        while (m.hasNext()) v.append(m.next().captured(1));
        return v;
    };
    const QStringList enEspanol = ensenadasPor(QStringLiteral("AYUDA.md"));
    const QStringList enIngles = ensenadasPor(QStringLiteral("AYUDA.en.md"));
    QVERIFY2(!enEspanol.isEmpty(), "la ayuda no ensena ninguna captura");

    // Las dos ayudas ensenan las mismas, en el mismo orden: si una seccion se
    // traduce y se le olvida la imagen, la inglesa se queda coja.
    QCOMPARE(enIngles, enEspanol);

    // ── y lo que hay en el disco ─────────────────────────────────────────
    const QDir carpeta(raiz.filePath(QStringLiteral("wiki/capturas")));
    const QStringList enElDisco =
        carpeta.entryList({QStringLiteral("*.png")}, QDir::Files, QDir::Name);

    QStringList quejas;
    for (const QString& c : lasQueHaceElCaso) {
        if (!enElDisco.contains(c))
            quejas.append(QStringLiteral("el caso hace «%1» y no esta en wiki/capturas")
                              .arg(c));
        if (!enEspanol.contains(c))
            quejas.append(QStringLiteral("el caso hace «%1» y la ayuda no la ensena")
                              .arg(c));
    }
    for (const QString& c : enEspanol) {
        if (!enElDisco.contains(c))
            quejas.append(QStringLiteral("la ayuda ensena «%1» y no existe").arg(c));
        if (!lasQueHaceElCaso.contains(c))
            quejas.append(
                QStringLiteral("la ayuda ensena «%1» y nadie la hace: se quedara vieja")
                    .arg(c));
    }
    for (const QString& c : enElDisco)
        if (!lasQueHaceElCaso.contains(c))
            quejas.append(QStringLiteral("«%1» esta en wiki/capturas y ya no la hace nadie")
                              .arg(c));

    QVERIFY2(quejas.isEmpty(), qPrintable(quejas.join(QStringLiteral("\n"))));
}

LEMON_PRUEBA(PruebaWiki);

#include "tst_wiki.moc"
