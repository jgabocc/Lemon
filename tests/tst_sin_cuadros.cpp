// Que no quede ni un cuadro de Windows dentro de Lemon.
//
// La pregunta de siempre: *¿esta prueba fallaría si la función no funcionara?*
//
// Aquí lo que se vigila no es que hoy no haya ninguno —eso se arregla una tarde—
// sino que **no vuelva a entrar**. Un `QMessageBox` es tres líneas y aparece
// solo cuando alguien tiene prisa; el que lo escriba se encuentra esto.
//
// ── por qué importa, y no es cuestión de estilo ─────────────────────────────
//
// Un cuadro nativo **se traga el bucle de eventos**: mientras está delante, la
// herramienta de pruebas no puede dar un paso, y todo lo que pregunta se queda
// sin poder automatizarse. Quitarlos no es pintar mejor: es una función que se
// gana. Y de paso le quita la activación a la ventana, que era la señal de «se
// fue a otra cosa» y hacía que Lemon se escondiera solo a mitad de la pregunta.
//
// ── las carpetas salen del CMake ────────────────────────────────────────────
//
// Como en `PruebaSinInternet`, y por lo mismo: una lista escrita a mano se queda
// vieja en cuanto alguien añade un archivo, y la prueba sigue en verde diciendo
// que miró todo.
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QtTest>

#include "prueba.h"

namespace {

QString raizDelProyecto() { return QString::fromUtf8(LEMON_FUENTES); }

// Las carpetas que componen Lemon, del `CMakeLists.txt` de la raíz.
QStringList carpetasDelProyecto() {
    QFile cmake(QDir(raizDelProyecto()).filePath(QStringLiteral("CMakeLists.txt")));
    if (!cmake.open(QIODevice::ReadOnly)) return {};

    const QString texto = QString::fromUtf8(cmake.readAll());
    static const QRegularExpression kSubdirectorio(
        QStringLiteral(R"(add_subdirectory\s*\(\s*([^\s\)]+)\s*\))"));

    QStringList carpetas;
    auto it = kSubdirectorio.globalMatch(texto);
    while (it.hasNext()) {
        const QString carpeta = it.next().captured(1);
        // `third_party` es código de otros. `tests` nombra lo prohibido a
        // propósito, que es de lo que va.
        if (carpeta.startsWith(QLatin1String("third_party"))
            || carpeta == QLatin1String("tests"))
            continue;
        carpetas.append(carpeta);
    }
    return carpetas;
}

// Lo que levanta un cuadro del sistema. Se busca por lo que se escribe, no por
// lo que se importa: un `#include` se puede omitir y la llamada sigue ahí.
const char* const kProhibido[] = {
    "QMessageBox", "QInputDialog", "QErrorMessage", "QProgressDialog",
    "QFontDialog", "QColorDialog", "QWizard", "QDialogButtonBox",
    // `QDialog` a secas también: heredar de él es levantar una ventana aparte
    // con su propio bucle, que es exactamente lo que esta fase viene a quitar.
    "QDialog",
};

// ── lo que se queda nativo, y por qué ───────────────────────────────────────
//
// «Nada nativo» tiene un límite, y conviene escribirlo para que no parezca un
// descuido:
//
// - **El selector de archivos y de carpetas del sistema.** Reemplazarlo es
//   escribir un explorador entero, y el del sistema conoce bibliotecas, redes y
//   accesos recientes. Por eso `QFileDialog` no está en la lista de arriba.
// - **La elevación y el instalador.** Los pinta Windows.
// - **Los dos cuadros de `app/src/main.cpp`**, que se levantan *antes de que
//   exista la ventana*: uno cuando `--nueva-carpeta` falla y Lemon se va sin
//   abrir nada, y otro cuando arrancar falla y no hay ni bandeja. No hay dónde
//   decirlo con la voz de Lemon porque Lemon todavía no está.
//
// Están aquí, uno a uno y con nombre propio, para que añadir un tercero tenga
// que ser un acto deliberado: quien lo añada viene a tocar esta lista.
const char* const kDondeVale[] = {"app/src/main.cpp"};

bool estaEn(const char* const* lista, int cuantos, const QString& que) {
    for (int n = 0; n < cuantos; ++n)
        if (que.endsWith(QLatin1String(lista[n]))) return true;
    return false;
}

// Sin comentarios: «ya no usamos QMessageBox» es una frase, no una llamada, y
// hacerla fallar solo enseñaría a no escribirla.
QString sinComentarios(QString texto) {
    static const QRegularExpression deLinea(QStringLiteral("//[^\n]*"));
    static const QRegularExpression deBloque(
        QStringLiteral("/\\*.*?\\*/"),
        QRegularExpression::DotMatchesEverythingOption);
    texto.replace(deBloque, QString());
    texto.replace(deLinea, QString());
    return texto;
}

}  // namespace

class PruebaSinCuadros : public QObject {
    Q_OBJECT

private slots:
    void seRecorreTodoLoQueComponeLemon();
    void noQuedaNiUnCuadroDeWindows();
    void yElCanarioLoCaza();
};

// Que la lista de carpetas siga saliendo de donde tiene que salir.
//
// Sin esto, un `CMakeLists.txt` que dejara de leerse dejaría la lista vacía y la
// prueba de abajo pasaría habiendo mirado cero archivos.
void PruebaSinCuadros::seRecorreTodoLoQueComponeLemon() {
    const QStringList carpetas = carpetasDelProyecto();
    QVERIFY2(!carpetas.isEmpty(),
             "no se pudo leer qué carpetas componen Lemon del CMakeLists de la raíz");

    for (const QString& carpeta : carpetas) {
        const QString donde = QDir(raizDelProyecto()).filePath(carpeta);
        QVERIFY2(QDir(donde).exists(),
                 qPrintable(QStringLiteral("el CMakeLists nombra '%1' y no está")
                                .arg(carpeta)));
    }
}

void PruebaSinCuadros::noQuedaNiUnCuadroDeWindows() {
    QStringList culpables;
    int cuantosMire = 0;

    for (const QString& carpeta : carpetasDelProyecto()) {
        const QString donde = QDir(raizDelProyecto()).filePath(carpeta);
        QDirIterator it(donde, {QStringLiteral("*.cpp"), QStringLiteral("*.h")},
                        QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString archivo = QDir::fromNativeSeparators(it.next());
            if (estaEn(kDondeVale, int(std::size(kDondeVale)), archivo)) continue;

            QFile f(archivo);
            if (!f.open(QIODevice::ReadOnly)) continue;
            const QString texto = sinComentarios(QString::fromUtf8(f.readAll()));
            ++cuantosMire;

            for (const char* que : kProhibido) {
                if (!texto.contains(QLatin1String(que))) continue;
                culpables.append(QStringLiteral("%1 → %2")
                                     .arg(QDir(raizDelProyecto()).relativeFilePath(
                                              archivo),
                                          QLatin1String(que)));
            }
        }
    }

    // Que de verdad miró algo. Una prueba que recorre cero archivos y no
    // encuentra nada es verde por no haber mirado.
    QVERIFY2(cuantosMire > 50,
             qPrintable(QStringLiteral("solo se miraron %1 archivos")
                            .arg(cuantosMire)));

    QVERIFY2(culpables.isEmpty(),
             qPrintable(QStringLiteral("hay cuadros de Windows dentro de Lemon:\n  %1")
                            .arg(culpables.join(QStringLiteral("\n  ")))));
}

// Una prueba de esta clase que nunca se ha visto fallar no es una prueba.
//
// Se le da un texto con un cuadro dentro y se comprueba que lo caza, y que un
// comentario que lo nombra **no** lo caza: si no, la primera reacción sería
// dejar de escribir la palabra en los comentarios, que es peor que el problema.
void PruebaSinCuadros::yElCanarioLoCaza() {
    const QString conUno = sinComentarios(QStringLiteral(
        "void algo() {\n    QMessageBox::warning(nullptr, \"x\", \"y\");\n}"));
    bool cazado = false;
    for (const char* que : kProhibido)
        if (conUno.contains(QLatin1String(que))) cazado = true;
    QVERIFY2(cazado, "el canario no cazo un QMessageBox escrito a la vista");

    const QString soloUnComentario = sinComentarios(QStringLiteral(
        "// aqui ya no se usa QMessageBox, se usa Preguntar\nvoid algo() {}"));
    bool falsoPositivo = false;
    for (const char* que : kProhibido)
        if (soloUnComentario.contains(QLatin1String(que))) falsoPositivo = true;
    QVERIFY2(!falsoPositivo,
             "una frase en un comentario no puede hacer fallar la prueba");
}

LEMON_PRUEBA(PruebaSinCuadros);

#include "tst_sin_cuadros.moc"
