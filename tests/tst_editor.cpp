// El editor de macros: el resaltado y la revisión de sintaxis.
//
// La pregunta de siempre: *¿esta prueba fallaría si la función no funcionara?*
//
// Un resaltador es de lo más fácil de probar mal. «El documento tiene formatos»
// está verde con cualquier cosa; mide el envoltorio y no la cosa. Aquí se
// pregunta por **el color de un carácter concreto**, y los casos elegidos son
// justo los que un resaltador escrito a mano falla: el corchete largo con
// niveles, el `]]` dentro de un `[==[`, el comentario de bloque que cruza
// líneas, y el flotante con exponente.
//
// Y de la revisión, lo que de verdad importa no es que detecte el error: es que
// **no ejecute nada**. Eso tiene canario propio.
#include <QDir>
#include <QSet>
#include <QFile>
#include <QPlainTextDocumentLayout>
#include <QTextDocument>
#include <QtTest>

#include "PanelDeMacros.h"
#include "Guardadas.h"
#include <QLayout>
#include <QPushButton>
#include <QTemporaryDir>
#include "EditorDeMacro.h"
#include "Interprete.h"
#include "QueHaceCadaVerbo.h"
#include "ResaltadorLua.h"
#include "Verbos.h"
#include "prueba.h"

using namespace lemon;

namespace {

// De qué color sale el carácter que está en `donde`.
//
// Se lee del documento ya resaltado, no del resaltador: es lo que se ve.
QColor colorEn(QTextDocument* doc, int donde) {
    const QTextBlock b = doc->findBlock(donde);
    if (!b.isValid()) return {};
    const int dentro = donde - b.position();
    for (const QTextLayout::FormatRange& r : b.layout()->formats())
        if (dentro >= r.start && dentro < r.start + r.length)
            return r.format.foreground().color();
    return {};
}

}  // namespace

class PruebaEditor : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        // Con su disposicion de texto, como la que tiene dentro del editor.
        // Sin ella el documento no llega a colocar nada y los formatos que pone
        // el resaltador no se pueden leer: la prueba mediría el vacío.
        m_doc = new QTextDocument(this);
        m_doc->setDocumentLayout(new QPlainTextDocumentLayout(m_doc));
        m_resaltador = new ResaltadorLua(m_doc);
        m_tema = Tema::oscuro();
        m_resaltador->aplicarTema(m_tema);
    }

    // ── la lista de macros ────────────────────────────────

    // **El hueco crece con cuantas macros haya.**
    //
    // Estaba puesto a 240 pixeles pasara lo que pasara, y a partir de cuatro
    // macros la lista se salia del sitio: el boton de crear una nueva acababa
    // pisando lo de debajo. Cuantas tenga cada uno no lo sabe nadie de antemano.
    //
    // Esta pestana no la probaba nadie, y por eso paso.
    void elHuecoDeLaListaCreceConLasMacros() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray antes = qgetenv("LEMON_DATA_DIR");
        qputenv("LEMON_DATA_DIR", dir.path().toLocal8Bit());

        PanelDeMacros panel;
        panel.aplicarTema(Tema::oscuro());
        panel.recargar();
        const int vacio = panel.sizeHint().height();

        auto ponerUna = [](int n) {
            QString porque;
            const QString fuente =
                QStringLiteral("-- requires: read\nlemon.log(\"la %1\")\n").arg(n);
            const Macro puesta = Guardadas::guardar(
                QStringLiteral("prueba-%1").arg(n), fuente, &porque);
            QVERIFY2(puesta.vale(), qPrintable(porque));
        };

        for (int n = 0; n < 3; ++n) ponerUna(n);
        panel.recargar();
        QCOMPARE(panel.cuantas(), 3);
        const int conTres = panel.sizeHint().height();
        qInfo("  el hueco: vacio %d, con tres %d", vacio, conTres);

        for (int n = 3; n < 8; ++n) ponerUna(n);
        panel.recargar();
        const int conOcho = panel.sizeHint().height();

        qputenv("LEMON_DATA_DIR", antes);

        QVERIFY2(conTres > vacio,
                 qPrintable(QStringLiteral("vacio %1, con tres %2")
                                .arg(vacio)
                                .arg(conTres)));
        QVERIFY2(conOcho > conTres,
                 qPrintable(QStringLiteral("con tres %1, con ocho %2: el hueco "
                                           "no crece y la lista se sale")
                                .arg(conTres)
                                .arg(conOcho)));
    }

    // Y los botones **no son los de Windows**.
    //
    // La regla de la fase N vale para toda la ventana, no solo para los avisos:
    // un gris de sistema en medio del vidrio canta a otra aplicacion. Aqui se
    // comprueba que el tema los alcanza, que es lo que no pasaba.
    void losBotonesDeLaListaLlevanLaPintaDeLemon() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray antes = qgetenv("LEMON_DATA_DIR");
        qputenv("LEMON_DATA_DIR", dir.path().toLocal8Bit());

        QString porque;
        QVERIFY2(Guardadas::guardar(QStringLiteral("con-botones"),
                                    QStringLiteral("-- requires: read\nlemon.log(\"x\")\n"),
                                    &porque)
                     .vale(),
                 qPrintable(porque));

        PanelDeMacros panel;
        panel.recargar();
        panel.aplicarTema(Tema::oscuro());

        const QList<QPushButton*> botones = panel.findChildren<QPushButton*>();
        QVERIFY(!botones.isEmpty());
        for (QPushButton* b : botones)
            QVERIFY2(!b->styleSheet().isEmpty(),
                     qPrintable(QStringLiteral("el boton \"%1\" se queda con la "
                                               "pinta de Windows")
                                    .arg(b->objectName().isEmpty() ? b->text()
                                                                   : b->objectName())));

        // Y la que quita algo se distingue de la que no: el rojo de avisar.
        QPushButton* quitar = panel.findChild<QPushButton*>(
            QStringLiteral("macro-quitar-con-botones"));
        QPushButton* editar = panel.findChild<QPushButton*>(
            QStringLiteral("macro-editar-con-botones"));
        QVERIFY(quitar != nullptr);
        QVERIFY(editar != nullptr);
        QVERIFY2(quitar->styleSheet() != editar->styleSheet(),
                 "quitar y editar se ven igual");

        qputenv("LEMON_DATA_DIR", antes);
    }

    // ── el resaltado ────────────────────────────────────────────────────────

    void unaPalabraClaveYUnaQueNoLoEs() {
        m_doc->setPlainText(QStringLiteral("local x = 1"));
        QCOMPARE(colorEn(m_doc, 0), m_tema.brote);      // «local»
        QVERIFY(colorEn(m_doc, 6) != m_tema.brote);     // «x» no lo es
    }

    // El caso que un resaltador a mano falla: `]]` **dentro** de un corchete
    // largo de nivel 1 no cierra nada.
    void elCorcheteLargoLlevaNivel() {
        const QString fuente =
            QStringLiteral("local s = [==[ aqui hay ]] dentro ]==]\nlocal y = 2");
        m_doc->setPlainText(fuente);

        const int dentroDelCierreFalso = fuente.indexOf(QStringLiteral("]] dentro"));
        QVERIFY(dentroDelCierreFalso > 0);
        // Sigue siendo cadena: si el nivel no se guardara, aquí ya no lo sería.
        QCOMPARE(colorEn(m_doc, dentroDelCierreFalso), m_tema.miel);

        // Y la línea siguiente ya está fuera: el `]==]` sí cerró.
        const int ese = fuente.indexOf(QStringLiteral("local y"));
        QCOMPARE(colorEn(m_doc, ese), m_tema.brote);
    }

    // Un comentario de bloque que cruza líneas se sigue de una a otra.
    void elComentarioDeBloqueCruzaLineas() {
        const QString fuente = QStringLiteral(
            "--[[ esto\nsigue siendo comentario\n]]\nlocal z = 3");
        m_doc->setPlainText(fuente);

        const int enMedio = fuente.indexOf(QStringLiteral("sigue siendo"));
        QCOMPARE(colorEn(m_doc, enMedio), m_tema.textoTenue);

        const int despues = fuente.indexOf(QStringLiteral("local z"));
        QCOMPARE(colorEn(m_doc, despues), m_tema.brote);
    }

    void losNumerosRarosTambienSonNumeros() {
        const QString fuente = QStringLiteral("local a = 0xFF\nlocal b = 1.5e-3");
        m_doc->setPlainText(fuente);
        QCOMPARE(colorEn(m_doc, fuente.indexOf(QStringLiteral("0xFF"))), m_tema.pulpa);
        QCOMPARE(colorEn(m_doc, fuente.indexOf(QStringLiteral("1.5e-3"))), m_tema.pulpa);
    }

    // Lo que enseña la superficie disponible sin leer documentación: el verbo
    // se distingue del resto de la tabla.
    void losVerbosDeLemonSeDistinguen() {
        const QString fuente = QStringLiteral("lemon.trash(x)\nlemon.inventado(x)");
        m_doc->setPlainText(fuente);

        QCOMPARE(colorEn(m_doc, fuente.indexOf(QStringLiteral("trash"))), m_tema.corteza);
        // Uno que no existe **no** se pinta como verbo. Sin esto, el resaltado
        // diría que `lemon.inventado` está disponible.
        QVERIFY(colorEn(m_doc, fuente.indexOf(QStringLiteral("inventado")))
                != m_tema.corteza);
    }

    void laLineaDePermisosSeVeComoLoQueEs() {
        const QString fuente = QStringLiteral("-- requires: read, move\nlocal x = 1");
        m_doc->setPlainText(fuente);
        QCOMPARE(colorEn(m_doc, 3), m_tema.ps);
        // Un comentario corriente no.
        m_doc->setPlainText(QStringLiteral("-- solo un comentario"));
        QCOMPARE(colorEn(m_doc, 3), m_tema.textoTenue);
    }

    void loQueNoSobreviveAlEncierroNoSeResalta() {
        // `io` no está dentro del intérprete. Resaltarlo enseñaría una mentira.
        const QString fuente = QStringLiteral("io.open(x)  string.format(y)");
        m_doc->setPlainText(fuente);
        QVERIFY(colorEn(m_doc, 0) != m_tema.cascara);
        QCOMPARE(colorEn(m_doc, fuente.indexOf(QStringLiteral("string"))),
                 m_tema.cascara);
    }

    // ── las descripciones ───────────────────────────────────────────────────

    void todosLosVerbosTienenSuFrase() {
        // Si se añade un verbo sin describirlo, el autocompletado saldría con
        // media línea. Se comprueban **todos**, no una muestra.
        for (const DefinicionVerbo& v : catalogoDeVerbos()) {
            const QString frase = queHaceElVerbo(QString::fromLatin1(v.nombre));
            QVERIFY2(!frase.isEmpty(), v.nombre);
        }
    }

    // ── el autocompletado, filtrado por permisos ────────────────────────────
    //
    // Esto es lo que hace valer el autocompletado, y es justo lo que se cae sin
    // que nadie lo note: si el filtro dejara de funcionar, la lista seguiría
    // saliendo entera y con buena pinta. Lo que se comprueba es **la marca**.
    void elAutocompletadoApagaLoQueLaMacroNoPuedePedir() {
        EditorDeMacro ed;
        ed.aplicarTema(Tema::oscuro());
        ed.setPlainText(QStringLiteral("-- requires: read\n"));

        const QStringList ofrecidos = ed.loQueSeOfrece(/*trasLemonPunto=*/true);
        QCOMPARE(ofrecidos.size(), catalogoDeVerbos().size());

        const auto lineaDe = [&](const char* verbo) {
            for (const QString& l : ofrecidos)
                if (l.startsWith(QString::fromLatin1(verbo) + QStringLiteral(" ")))
                    return l;
            return QString();
        };

        // `search` pide leer, y leer se declaró: sale limpio.
        const QString buscar = lineaDe("search");
        QVERIFY(!buscar.isEmpty());
        QVERIFY2(!buscar.contains(QLatin1Char('[')), qPrintable(buscar));

        // `move` pide mover, y no se declaró: sale con la razón al lado.
        const QString mover = lineaDe("move");
        QVERIFY(!mover.isEmpty());
        QVERIFY(mover.contains(QLatin1Char('[')));
        QVERIFY(mover.contains(QStringLiteral("move")));

        // Y los que no piden nada nunca salen apagados.
        const QString mensaje = lineaDe("message");
        QVERIFY(!mensaje.isEmpty());
        QVERIFY(!mensaje.contains(QLatin1Char('[')));

        // El canario: al declarar `move`, la marca de `move` se va.
        ed.setPlainText(QStringLiteral("-- requires: read, move\n"));
        const QStringList ahora = ed.loQueSeOfrece(true);
        for (const QString& l : ahora)
            if (l.startsWith(QStringLiteral("move ")))
                QVERIFY(!l.contains(QLatin1Char('[')));
    }

    // Fuera de `lemon.` se ofrece Lua base, y **solo lo que sobrevive al
    // encierro**: ofrecer `io.open` enseñaría una mentira.
    void laListaDeLuaBaseNoOfreceLoQueNoExiste() {
        EditorDeMacro ed;
        const QStringList base = ed.loQueSeOfrece(/*trasLemonPunto=*/false);
        QVERIFY(!base.isEmpty());
        for (const QString& l : base) {
            QVERIFY2(!l.startsWith(QStringLiteral("io.")), qPrintable(l));
            QVERIFY2(!l.startsWith(QStringLiteral("require")), qPrintable(l));
            QVERIFY2(!l.startsWith(QStringLiteral("dofile")), qPrintable(l));
            QVERIFY2(!l.startsWith(QStringLiteral("load")), qPrintable(l));
        }
    }

    // **Lo que se ofrece existe de verdad.**
    //
    // Esta prueba no compara con una lista escrita a mano: le pregunta **al
    // interprete ya montado** que globales le quedaron dentro. Es la unica
    // forma de que no mienta, y valio la pena a la primera: el editor ofrecia
    // `os.time(` y el resaltador coloreaba `utf8` y `coroutine`, y ninguno de
    // los tres existe dentro del encierro. Una lista a mano habria estado verde
    // con las tres mentiras.
    void loQueSeOfreceExisteDeVerdad() {
        Interprete i;
        QVERIFY(i.vale());
        // La lista, **guardada**: `globales()` devuelve por valor, y pedirle
        // `begin()` y `end()` a la llamada dos veces son dos temporales
        // distintos y dos iteradores que no se hablan.
        const QStringList losGlobales = i.globales();
        const QSet<QString> hay(losGlobales.begin(), losGlobales.end());
        QVERIFY(!hay.isEmpty());

        EditorDeMacro ed;
        static const QRegularExpression raiz(
            QStringLiteral("^([A-Za-z_][A-Za-z0-9_]*)"));
        static const QSet<QString> kPalabras = {
            QStringLiteral("for"),   QStringLiteral("if"),     QStringLiteral("then"),
            QStringLiteral("else"),  QStringLiteral("elseif"), QStringLiteral("end"),
            QStringLiteral("while"), QStringLiteral("do"),     QStringLiteral("local"),
            QStringLiteral("function"), QStringLiteral("return"),
            QStringLiteral("break"), QStringLiteral("repeat"), QStringLiteral("until"),
            QStringLiteral("lemon"),
        };

        for (const QString& l : ed.loQueSeOfrece(/*trasLemonPunto=*/false)) {
            const QRegularExpressionMatch m = raiz.match(l.trimmed());
            QVERIFY(m.hasMatch());
            const QString cual = m.captured(1);
            if (kPalabras.contains(cual)) continue;
            QVERIFY2(hay.contains(cual),
                     qPrintable(QStringLiteral("el editor ofrece «%1» y no existe "
                                               "dentro del interprete").arg(l)));
        }
    }

    // ── la revisión de sintaxis ─────────────────────────────────────────────

    void revisarDiceQueCompilaYQueNo() {
        Interprete i;
        QVERIFY(i.vale());

        QVERIFY(i.revisar(QStringLiteral("local x = 1\nreturn x")).bien);
        QVERIFY(i.revisar(QStringLiteral("2+2")).bien);   // también como expresión

        const Interprete::Resultado mal =
            i.revisar(QStringLiteral("local x = 1\nif x then\n"));
        QVERIFY(!mal.bien);
        QVERIFY(!mal.porque.isEmpty());
        QVERIFY(mal.linea > 0);
    }

    // **El canario.** Revisar no ejecuta.
    //
    // Sin esto, `revisar` podría estar llamando a `correr` por dentro y las
    // pruebas de arriba seguirían verdes: una macro que compila y se ejecuta
    // también «compila». Aquí la macro escribe un archivo; si aparece, revisar
    // ejecutó.
    void revisarNoEjecutaNada() {
        const QString testigo =
            QDir(QDir::tempPath()).filePath(QStringLiteral("lemon-canario-revisar"));
        QFile::remove(testigo);

        Interprete i;
        QVERIFY(i.vale());

        // No hay `io` dentro del encierro, así que se usa lo que sí hay: una
        // variable global. Si `revisar` ejecutara, quedaría puesta.
        const Interprete::Resultado r =
            i.revisar(QStringLiteral("canario_de_la_prueba = 1\nreturn 1"));
        QVERIFY(r.bien);

        const Interprete::Resultado despues =
            i.correr(QStringLiteral("return canario_de_la_prueba == nil"));
        QVERIFY(despues.bien);
        QCOMPARE(despues.valor, QStringLiteral("true"));

        QVERIFY(!QFile::exists(testigo));
    }

private:
    QTextDocument* m_doc = nullptr;
    ResaltadorLua* m_resaltador = nullptr;
    Tema m_tema;
};

LEMON_PRUEBA(PruebaEditor);

#include "tst_editor.moc"
