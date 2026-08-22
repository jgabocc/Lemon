// Que Lemon hable el idioma de quien lo mira, y que siga hablándolo dentro de
// tres semanas.
//
// Lo primero es fácil de conseguir una vez. Lo segundo no: basta con que
// alguien escriba una frase suelta dentro de una llamada de interfaz para que
// esa frase se quede en un idioma para siempre, y nadie se entera hasta que lo
// ve un usuario. Por eso aquí se recorre el código y se falla si aparece una.
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QtTest>

#include "lemon/Ordenes.h"
#include "lemon/Textos.h"
#include "prueba.h"

using namespace lemon;

namespace {

// Las llamadas por las que un texto llega a los ojos de alguien.
//
// Se mira aquí y no en cualquier cadena del código porque no todo lo que parece
// una frase lo es: hay consultas de SQL, claves de ajustes y nombres de objeto
// que se leen igual y no los ve nadie.
const char* const kLlamadasDeInterfaz[] = {
    "setText",        "setToolTip",       "setPlaceholderText",
    "setWindowTitle", "setStatusTip",     "drawText",
    "establecerResumen",                  "establecerTexto",
    "establecerAtajos",                   "decir",
    "decirEnLaVentana",                   "grupo",
    "filaInterruptor",                    "filaPastilla",
    "filaSegmentado", "avisarYDesaparecer",
    // Lo que contesta la consola también lo lee una persona. Los nombres de
    // las órdenes y las claves de `--json` no, y por eso no están aquí.
    "Respuesta::ok",  "Respuesta::error", "getText",
    // Y `tr(...)`, que es por donde se coló la primera vez.
    //
    // La fase 0 sacó del código todo lo que se veía —menos esto—: el guardián
    // solo miraba `QStringLiteral` y compañía, así que setenta y dos frases se
    // quedaron dentro, en un solo idioma, dentro de un producto bilingüe.
    "tr",
};

// Dónde se mira.
const char* const kCarpetas[] = {"app/src", "core/src", "cli", "indexador"};

QString raizDelProyecto() {
    return QString::fromUtf8(LEMON_FUENTES);
}

// ¿Esta cadena es prosa para una persona?
//
// Con una letra acentuada, o con un signo de los que solo salen escribiendo
// para alguien, no hay duda. Con dos palabras y mayúscula al principio,
// tampoco.
bool pareceProsa(const QString& t) {
    if (t.size() < 3) return false;

    static const QRegularExpression deProsa(
        QStringLiteral("[\\x{00e1}\\x{00e9}\\x{00ed}\\x{00f3}\\x{00fa}\\x{00f1}"
                       "\\x{00c1}\\x{00c9}\\x{00cd}\\x{00d3}\\x{00da}\\x{00d1}"
                       "\\x{00bf}\\x{00a1}\\x{00ab}\\x{00bb}\\x{2014}\\x{2026}]"));
    if (deProsa.match(t).hasMatch()) return true;

    static const QRegularExpression dosPalabras(
        QStringLiteral("^[A-Z][a-z]+ [a-z]"));
    return dosPalabras.match(t).hasMatch();
}

struct Hallazgo {
    QString archivo;
    int linea = 0;
    QString texto;
};

QList<Hallazgo> literalesEnLasLlamadas() {
    QList<Hallazgo> hallados;

    QString llamadas;
    for (const char* c : kLlamadasDeInterfaz) {
        if (!llamadas.isEmpty()) llamadas += QLatin1Char('|');
        llamadas += QString::fromLatin1(c);
    }
    // Una de esas llamadas, y justo detrás una cadena escrita a mano.
    //
    // Se busca sobre el archivo entero y no línea a línea: una frase larga se
    // parte en varios trozos pegados, y mirando una línea suelta se escapa.
    const QRegularExpression sospechosa(
        QStringLiteral("\\b(%1)\\s*\\(\\s*(?:QStringLiteral|QString::fromUtf8|"
                       "QLatin1String)?\\s*\\(?\\s*\"((?:[^\"\\\\]|\\\\.)*)\"")
            .arg(llamadas));
    // Los trozos pegados de una misma frase: `"uno "\n  "y dos"`.
    const QRegularExpression pegado(QStringLiteral("\"\\s*\\n\\s*\""));
    // Los comentarios, fuera: ahí sí se escribe en un solo idioma.
    const QRegularExpression comentario(QStringLiteral("(?m)^\\s*//.*$"));

    for (const char* carpeta : kCarpetas) {
        const QDir d(QDir(raizDelProyecto()).filePath(QString::fromLatin1(carpeta)));
        for (const QFileInfo& info :
             d.entryInfoList({QStringLiteral("*.cpp")}, QDir::Files, QDir::Name)) {
            QFile f(info.absoluteFilePath());
            if (!f.open(QIODevice::ReadOnly)) continue;

            QString texto = QString::fromUtf8(f.readAll());
            texto.replace(comentario, QString());

            // Pegar los trozos deja la frase entera, pero mueve las líneas. Se
            // apunta dónde estaba cada una antes de tocar nada.
            QString junto = texto;
            junto.replace(pegado, QString());

            auto it = sospechosa.globalMatch(junto);
            while (it.hasNext()) {
                const QRegularExpressionMatch m = it.next();
                const QString frase = m.captured(2);
                if (!pareceProsa(frase)) continue;

                // La línea, contando saltos hasta donde empieza.
                const int linea =
                    static_cast<int>(QStringView(junto).left(m.capturedStart())
                                         .count(QLatin1Char('\n'))) + 1;
                hallados.append({QString::fromLatin1(carpeta) + QLatin1Char('/')
                                     + info.fileName(),
                                 linea, frase});
            }
        }
    }
    return hallados;
}

// Y el barrido ancho: los archivos cuyo oficio es hablarle a alguien.
//
// Ahí no hace falta que la frase esté dentro de una llamada conocida: cualquier
// frase escrita a mano es una frase que se queda en un idioma. Se miran estos y
// no todo el código porque en el resto hay consultas de SQL y órdenes de
// PowerShell que se leen igual y no las ve nadie.
const char* const kArchivosQueHablan[] = {
    "app/src/AplicacionLemon.cpp", "app/src/AtenderOrdenes.cpp",
    "app/src/Bienvenida.cpp",      "app/src/BotonBarra.cpp",
    "app/src/DelegadoResultado.cpp",
    "app/src/IconoBandeja.cpp",    "app/src/ModeloResultados.cpp",
    "app/src/PanelDetalles.cpp",   "app/src/PiezasComandos.cpp",
    "app/src/PiezasConfig.cpp",    "app/src/Recorte.cpp",
    "app/src/ServidorOrdenes.cpp", "app/src/VentanaLemon.cpp",
    "app/src/VistaConfiguracion.cpp",
    "core/src/Buscador.cpp",       "core/src/Herramientas.cpp",
    "core/src/Ordenes.cpp",        "core/src/Portapapeles.cpp",
    "core/src/ProgresoDeTexto.cpp",
    "cli/main.cpp",                "app/src/CampoBusqueda.cpp",
    "app/src/PieVentana.cpp",      "core/src/plataforma/AtajoGlobal.cpp",
};

// El indexador no está en la lista a propósito: lo lanza Lemon con la consola
// escondida y su ayuda solo la lee quien trabaja en el código. Va en inglés
// directamente, sin pasar por el catálogo.

// Lo que parece prosa y no lo es.
//
// Un nombre propio no se traduce: «Visual Studio Code» se llama igual en todas
// partes, y meterlo en el catálogo solo daría trabajo a quien traduzca.
bool esNombrePropio(const QString& t) {
    static const QRegularExpression soloNombre(
        QStringLiteral("^[A-Z][\\w.+#-]*(?: [A-Z0-9][\\w.+#-]*)*$"));
    return soloNombre.match(t).hasMatch();
}

QList<Hallazgo> prosaEnLosArchivosQueHablan() {
    QList<Hallazgo> hallados;

    const QRegularExpression cadena(QStringLiteral(
        "(?:QStringLiteral|QString::fromUtf8|QLatin1String|\\btr)"
        "\\(\\s*\"((?:[^\"\\\\]|\\\\.)*)\""));
    const QRegularExpression pegado(QStringLiteral("\"\\s*\\n\\s*\""));
    const QRegularExpression comentario(QStringLiteral("(?m)^\\s*//.*$"));

    for (const char* cual : kArchivosQueHablan) {
        const QString rel = QString::fromLatin1(cual);
        QFile f(QDir(raizDelProyecto()).filePath(rel));
        if (!f.open(QIODevice::ReadOnly)) continue;

        QString texto = QString::fromUtf8(f.readAll());
        texto.replace(comentario, QString());
        texto.replace(pegado, QString());

        auto it = cadena.globalMatch(texto);
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            const QString frase = m.captured(1);
            if (!pareceProsa(frase) || esNombrePropio(frase)) continue;
            const int linea =
                static_cast<int>(
                    QStringView(texto).left(m.capturedStart()).count(QLatin1Char('\n')))
                + 1;
            hallados.append({rel, linea, frase});
        }
    }
    return hallados;
}

}  // namespace

class PruebaIdiomas : public QObject {
    Q_OBJECT

private slots:
    void cleanup();

    void ningunaFraseSueltaEnLasLlamadasDeInterfaz();
    void ningunaFraseSueltaEnLosArchivosQueHablan();
    void losDosIdiomasEstanEnteros();
    void elIdiomaSaleDelSistemaYSePuedeCambiar();
    void losMarcadoresVanPorSuNombre();
    void losPluralesSalenDeUnaRegla();
    void losNumerosSiguenAlPaisYNoAlIdioma();
    void recortarNoParteUnaLetraPorLaMitad();
    void laConsolaNoCambiaConElIdioma();
};

void PruebaIdiomas::cleanup() {
    Textos::establecerIdioma(QStringLiteral("es"));
    Formato::establecerRegion(QStringLiteral("es-ES"));
}

// El guardián. Sin esto, la regresión vuelve sola en tres semanas.
void PruebaIdiomas::ningunaFraseSueltaEnLasLlamadasDeInterfaz() {
    const QList<Hallazgo> sueltas = literalesEnLasLlamadas();
    if (sueltas.isEmpty()) return;

    QString queja = QStringLiteral("\nHay %1 frase(s) escritas dentro del código:\n")
                        .arg(sueltas.size());
    for (const Hallazgo& h : sueltas)
        queja += QStringLiteral("  %1:%2  «%3»\n")
                     .arg(h.archivo)
                     .arg(h.linea)
                     .arg(h.texto);
    queja += QStringLiteral(
        "\nVan a core/textos/en.txt y es.txt con una clave, y aquí se pide con\n"
        "T(Txt::la_clave). Si se quedan aquí, se quedan en un solo idioma.\n");
    QFAIL(qPrintable(queja));
}

// Lo mismo, pero mirando entero cada archivo cuyo oficio es hablar.
void PruebaIdiomas::ningunaFraseSueltaEnLosArchivosQueHablan() {
    const QList<Hallazgo> sueltas = prosaEnLosArchivosQueHablan();
    if (sueltas.isEmpty()) return;

    QString queja = QStringLiteral("\nHay %1 frase(s) escritas dentro del código:\n")
                        .arg(sueltas.size());
    for (const Hallazgo& h : sueltas)
        queja += QStringLiteral("  %1:%2  «%3»\n")
                     .arg(h.archivo)
                     .arg(h.linea)
                     .arg(h.texto);
    QFAIL(qPrintable(queja));
}

// Los dos se mantienen enteros a la vez. Que falte una clave lo caza la
// compilación, no esto; aquí se comprueba que ninguna se quedó en blanco.
void PruebaIdiomas::losDosIdiomasEstanEnteros() {
    QCOMPARE(Textos::idiomas(), QStringList({QStringLiteral("en"), QStringLiteral("es")}));

    for (const QString& cual : Textos::idiomas()) {
        Textos::establecerIdioma(cual);
        for (int i = 0; i < kCuantosTextos; ++i) {
            const QString t = Textos::de(static_cast<Txt>(i));
            QVERIFY2(!t.trimmed().isEmpty(),
                     qPrintable(QStringLiteral("%1: el texto %2 está en blanco")
                                    .arg(cual)
                                    .arg(i)));
        }
    }
}

void PruebaIdiomas::elIdiomaSaleDelSistemaYSePuedeCambiar() {
    Textos::establecerIdioma(QStringLiteral("en"));
    QCOMPARE(Textos::idioma(), QStringLiteral("en"));
    QCOMPARE(T(Txt::boton_ajustes), QStringLiteral("Settings"));

    Textos::establecerIdioma(QStringLiteral("es"));
    QCOMPARE(T(Txt::boton_ajustes), QString::fromUtf8("Configuración"));

    // Uno que no existe no rompe nada ni deja media ventana en blanco.
    Textos::establecerIdioma(QStringLiteral("kl"));
    QCOMPARE(Textos::idioma(), QStringLiteral("es"));

    // Y «auto» vuelve al del sistema, sea cual sea.
    Textos::establecerIdioma(QStringLiteral("auto"));
    QVERIFY(Textos::idiomas().contains(Textos::idioma()));
}

// Pegar trozos solo sale bien en la lengua en que se pegaron. Con marcadores
// con nombre, cada lengua los pone donde le toque.
void PruebaIdiomas::losMarcadoresVanPorSuNombre() {
    Textos::establecerIdioma(QStringLiteral("es"));
    QCOMPARE(QString(F(Txt::bienvenida_paso)
                         .con(QStringLiteral("n"), 2)
                         .con(QStringLiteral("total"), 6)),
             QStringLiteral("2 de 6"));

    Textos::establecerIdioma(QStringLiteral("en"));
    QCOMPARE(QString(F(Txt::bienvenida_paso)
                         .con(QStringLiteral("n"), 2)
                         .con(QStringLiteral("total"), 6)),
             QStringLiteral("2 of 6"));

    // El orden en que se rellenan da igual: van por nombre, no por posición.
    QCOMPARE(QString(F(Txt::bienvenida_paso)
                         .con(QStringLiteral("total"), 6)
                         .con(QStringLiteral("n"), 2)),
             QStringLiteral("2 of 6"));
}

void PruebaIdiomas::losPluralesSalenDeUnaRegla() {
    Textos::establecerIdioma(QStringLiteral("es"));
    QCOMPARE(QString(F(Txt::pie_resultados, 1).con(QStringLiteral("n"), 1)),
             QStringLiteral("1 resultado"));
    QCOMPARE(QString(F(Txt::pie_resultados, 3).con(QStringLiteral("n"), 3)),
             QStringLiteral("3 resultados"));
    // Cero va con «lo demás»: se dice «0 resultados», no «0 resultado».
    QCOMPARE(QString(F(Txt::pie_resultados, 0).con(QStringLiteral("n"), 0)),
             QStringLiteral("0 resultados"));

    Textos::establecerIdioma(QStringLiteral("en"));
    QCOMPARE(QString(F(Txt::pie_resultados, 1).con(QStringLiteral("n"), 1)),
             QStringLiteral("1 result"));
    QCOMPARE(QString(F(Txt::pie_resultados, 0).con(QStringLiteral("n"), 0)),
             QStringLiteral("0 results"));
}

// Son dos cosas distintas: el idioma es de quien mira, el país es de dónde
// está. Se puede tener Lemon en inglés viviendo en España.
void PruebaIdiomas::losNumerosSiguenAlPaisYNoAlIdioma() {
    Textos::establecerIdioma(QStringLiteral("en"));
    Formato::establecerRegion(QStringLiteral("es-ES"));
    QCOMPARE(Formato::numero(1284617), QStringLiteral("1.284.617"));

    Formato::establecerRegion(QStringLiteral("de-DE"));
    QCOMPARE(Formato::numero(1284617), QStringLiteral("1.284.617"));

    Formato::establecerRegion(QStringLiteral("en-US"));
    QCOMPARE(Formato::numero(1284617), QStringLiteral("1,284,617"));

    // Y un número dentro de una frase también, sin que nadie lo formatee a mano.
    Textos::establecerIdioma(QStringLiteral("es"));
    QCOMPARE(QString(F(Txt::pie_resultados, 1284617).con(QStringLiteral("n"), 1284617)),
             QStringLiteral("1,284,617 resultados"));
}

void PruebaIdiomas::recortarNoParteUnaLetraPorLaMitad() {
    QCOMPARE(Formato::recortar(QStringLiteral("corto"), 20), QStringLiteral("corto"));

    // Un emoji ocupa dos posiciones en la cadena y es una sola letra. Cortar
    // por posiciones lo parte y deja un símbolo roto.
    const QString conEmoji = QString::fromUtf8("\U0001F34B\U0001F34B\U0001F34B\U0001F34B");
    const QString cortado = Formato::recortar(conEmoji, 3);
    QVERIFY(!cortado.contains(QChar(0xFFFD)));
    for (int i = 0; i < cortado.size(); ++i)
        if (cortado.at(i).isHighSurrogate())
            QVERIFY2(i + 1 < cortado.size() && cortado.at(i + 1).isLowSurrogate(),
                     "se partio un caracter por la mitad");

    // Una letra con su acento aparte tampoco se separa de su acento.
    const QString conAcento = QString::fromUtf8("aaaéaa");
    const QString otro = Formato::recortar(conAcento, 4);
    QVERIFY(!otro.startsWith(QChar(0x0301)));
    QVERIFY(!otro.endsWith(QChar(0x0301)));
}

// La consola es contrato. Lo que un script lee no puede cambiar porque la
// ventana esté en otro idioma.
void PruebaIdiomas::laConsolaNoCambiaConElIdioma() {
    QStringList enIngles;
    Textos::establecerIdioma(QStringLiteral("en"));
    for (const DefinicionOrden& d : catalogoDeOrdenes()) {
        enIngles.append(d.nombre);
        for (const Opcion& o : d.opciones) enIngles.append(o.nombre);
    }

    QStringList enEspanol;
    Textos::establecerIdioma(QStringLiteral("es"));
    for (const DefinicionOrden& d : catalogoDeOrdenes()) {
        enEspanol.append(d.nombre);
        for (const Opcion& o : d.opciones) enEspanol.append(o.nombre);
    }
    QCOMPARE(enEspanol, enIngles);

    // Y las claves de `--json`, igual.
    Peticion orden;
    orden.nombre = QStringLiteral("search");
    Textos::establecerIdioma(QStringLiteral("es"));
    const QStringList claves = orden.aJson().keys();
    Textos::establecerIdioma(QStringLiteral("en"));
    QCOMPARE(orden.aJson().keys(), claves);
}

LEMON_PRUEBA(PruebaIdiomas);

#include "tst_idiomas.moc"
