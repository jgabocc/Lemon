// Mover, copiar, renombrar y crear carpetas, con archivos de verdad.
//
// Estas cuatro no existían hasta la fase 2.2. `lemon.move` las necesitaba, y
// **no se escribieron dentro del verbo**: un verbo de macro es otra puerta a lo
// que Lemon ya sabe hacer, no un sitio donde meter lógica nueva. Viven en
// `Acciones`, que es donde vive todo lo que Lemon hace con lo que encuentras, y
// van por el shell de Windows como el resto.
//
// Lo que se comprueba aquí es lo que el encargo pide una por una: qué pasa
// cuando la ruta no existe, cuando en el destino ya hay algo con ese nombre, y
// qué queda en el disco de verdad después.
#include <QDir>
#include <QGuiApplication>
#include <QClipboard>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "Acciones.h"
#include "prueba.h"

using namespace lemon;

namespace {

bool escribir(const QString& ruta, const QByteArray& que = "hola") {
    QDir().mkpath(QFileInfo(ruta).absolutePath());
    QFile f(ruta);
    if (!f.open(QIODevice::WriteOnly)) return false;
    return f.write(que) == que.size();
}

QByteArray leer(const QString& ruta) {
    QFile f(ruta);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return f.readAll();
}

}  // namespace

class PruebaMover : public QObject {
    Q_OBJECT

private slots:
    void moverLlevaElArchivoYLoQuitaDeDonde();
    void moverCreaLaCarpetaDeDestinoSiNoEsta();
    void siEnElDestinoYaHayUnoConEseNombreNoSePisa();
    void copiarDejaElOriginalDondeEstaba();
    void renombrarNoSacaNadaDeSuCarpeta();
    void loQueNoExisteNoSeMueveYSeDice();
    void crearCarpetaQueYaEstaNoEsUnFallo();

    // ── varios de una vez (fase N) ───────────────────────────
    void moverDoceConUnNombreRepetidoNoPierdeNinguno();
    void copiarVariosDejaLosOriginales();
    void cortarNoMueveNadaHastaQueSePega();
    void loCopiadoSePegaSinQuitarloDeDonde();
    void sinNadaEnElPortapapelesNoSePegaNada();

    // El portapapeles **es uno solo y es del equipo**, no de esta prueba: lo que
    // se deje puesto se lo encuentra la siguiente. Ya paso una vez.
    void cleanupTestCase() {
        if (QClipboard* p = QGuiApplication::clipboard()) p->clear();
    }
};

void PruebaMover::moverLlevaElArchivoYLoQuitaDeDonde() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString de = dir.filePath(QStringLiteral("descargas/foto.jpg"));
    const QString a = dir.filePath(QStringLiteral("descargas/Imagenes"));
    QVERIFY(escribir(de, "una foto"));

    QVERIFY(Acciones::mover(de, a));

    // Y esto es lo que de verdad importa: que **esté allí y no aquí**.
    QVERIFY2(QFile::exists(QDir(a).filePath(QStringLiteral("foto.jpg"))),
             "no llego a su sitio");
    QVERIFY2(!QFile::exists(de), "se quedo tambien donde estaba");
    QCOMPARE(leer(QDir(a).filePath(QStringLiteral("foto.jpg"))), QByteArray("una foto"));
}

// El destino de `move` es **la carpeta** donde va a quedar, no la ruta final: es
// lo que espera quien escribe una macro que ordena descargas, y esa carpeta
// normalmente todavía no existe.
void PruebaMover::moverCreaLaCarpetaDeDestinoSiNoEsta() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString de = dir.filePath(QStringLiteral("d/informe.pdf"));
    const QString a = dir.filePath(QStringLiteral("d/Documentos/2026/agosto"));
    QVERIFY(escribir(de));
    QVERIFY(!QDir(a).exists());

    QVERIFY(Acciones::mover(de, a));
    QVERIFY(QFile::exists(QDir(a).filePath(QStringLiteral("informe.pdf"))));
}

// Una macro que ordena descargas **no puede borrar** el archivo que ya estaba
// ahí por tener el mismo nombre. Windows le pone «(2)».
void PruebaMover::siEnElDestinoYaHayUnoConEseNombreNoSePisa() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString de = dir.filePath(QStringLiteral("d/foto.jpg"));
    const QString a = dir.filePath(QStringLiteral("d/Imagenes"));
    QVERIFY(escribir(de, "la nueva"));
    QVERIFY(escribir(QDir(a).filePath(QStringLiteral("foto.jpg")), "la de antes"));

    QVERIFY(Acciones::mover(de, a));

    // La de antes sigue diciendo lo que decía: no se piso.
    QCOMPARE(leer(QDir(a).filePath(QStringLiteral("foto.jpg"))), QByteArray("la de antes"));
    // Y la nueva está, con otro nombre.
    const QStringList hay = QDir(a).entryList(QDir::Files, QDir::Name);
    QCOMPARE(hay.size(), 2);
    QVERIFY2(!QFile::exists(de), "la nueva se quedo sin mover");
}

// ── varios de una vez ──────────────────────────────────────
//
// **El caso que decide si esto vale.** Doce elementos, uno de ellos con el mismo
// nombre que algo que ya está en el destino. Windows, con
// `FOF_RENAMEONCOLLISION`, le pone «(2)» en vez de pisarlo; sin esa bandera, el
// que ya estaba desaparece sin que nadie lo diga.
//
// Se cuenta lo que hay antes y después, que es lo único que dice si se perdió
// algo: que la operación «no diera error» no es lo mismo.
void PruebaMover::moverDoceConUnNombreRepetidoNoPierdeNinguno() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString de = dir.filePath(QStringLiteral("d/muchos"));
    const QString a = dir.filePath(QStringLiteral("d/destino"));

    QStringList cuales;
    for (int n = 0; n < 12; ++n) {
        const QString ruta =
            QDir(de).filePath(QStringLiteral("cosa-%1.txt").arg(n));
        QVERIFY(escribir(ruta, QByteArray::number(n)));
        cuales.append(ruta);
    }
    // Y en el destino, uno que se llama como el primero.
    QVERIFY(escribir(QDir(a).filePath(QStringLiteral("cosa-0.txt")),
                     "el que ya estaba"));
    QCOMPARE(QDir(a).entryList(QDir::Files).size(), 1);

    QVERIFY(Acciones::moverVarios(cuales, a));

    // **Los trece están**: los doce que llegaron y el que ya estaba.
    QCOMPARE(QDir(a).entryList(QDir::Files, QDir::Name).size(), 13);
    // El que estaba sigue diciendo lo que decía: no se pisó.
    QCOMPARE(leer(QDir(a).filePath(QStringLiteral("cosa-0.txt"))),
             QByteArray("el que ya estaba"));
    // Y en el origen no queda ninguno: era mover, no copiar.
    QCOMPARE(QDir(de).entryList(QDir::Files).size(), 0);
}

void PruebaMover::copiarVariosDejaLosOriginales() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString de = dir.filePath(QStringLiteral("d/origen"));
    const QString a = dir.filePath(QStringLiteral("d/copias"));

    QStringList cuales;
    for (int n = 0; n < 3; ++n) {
        const QString ruta = QDir(de).filePath(QStringLiteral("uno-%1.txt").arg(n));
        QVERIFY(escribir(ruta));
        cuales.append(ruta);
    }

    QVERIFY(Acciones::copiarVarios(cuales, a));
    QCOMPARE(QDir(a).entryList(QDir::Files).size(), 3);
    // Y siguen donde estaban.
    QCOMPARE(QDir(de).entryList(QDir::Files).size(), 3);
}

// ── el portapapeles de archivos de Windows ────────────────────────
//
// **Cortar no mueve nada todavía**: mueve el pegar. Un «cortar» que ya borró es
// el fallo del que se habla en internet, y por eso se comprueba mirando el disco
// entre las dos mitades.
void PruebaMover::cortarNoMueveNadaHastaQueSePega() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString uno = dir.filePath(QStringLiteral("d/origen/hoja.txt"));
    const QString a = dir.filePath(QStringLiteral("d/destino"));
    QVERIFY(escribir(uno, "lo de dentro"));

    QVERIFY(Acciones::alPortapapelesDeArchivos({uno}, /*cortar=*/true));

    // **Sigue donde estaba.** Esto es lo que separa a Lemon del fallo del que se
    // habla en internet.
    QVERIFY2(QFile::exists(uno), "cortar movio el archivo, y no tenia que hacerlo");

    bool eraCortar = false;
    const QStringList hay = Acciones::loQueHayParaPegar(&eraCortar);
    QCOMPARE(hay.size(), 1);
    QVERIFY2(eraCortar, "no se distinguio cortar de copiar");

    QCOMPARE(Acciones::pegarEn(a), 1);
    // Y **ahora** si se movio.
    QVERIFY2(!QFile::exists(uno), "al pegar no se llevo el original");
    QCOMPARE(leer(QDir(a).filePath(QStringLiteral("hoja.txt"))),
             QByteArray("lo de dentro"));
}

// El canario del anterior: copiar **no** se lleva el original.
void PruebaMover::loCopiadoSePegaSinQuitarloDeDonde() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString uno = dir.filePath(QStringLiteral("d/origen/hoja.txt"));
    const QString a = dir.filePath(QStringLiteral("d/destino"));
    QVERIFY(escribir(uno));

    QVERIFY(Acciones::alPortapapelesDeArchivos({uno}, /*cortar=*/false));

    bool eraCortar = true;
    Acciones::loQueHayParaPegar(&eraCortar);
    QVERIFY2(!eraCortar, "se tomo un copiar por un cortar");

    QCOMPARE(Acciones::pegarEn(a), 1);
    QVERIFY2(QFile::exists(uno), "copiar y pegar se llevo el original");
    QCOMPARE(QDir(a).entryList(QDir::Files).size(), 1);
}

void PruebaMover::sinNadaEnElPortapapelesNoSePegaNada() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    if (QClipboard* p = QGuiApplication::clipboard()) p->clear();
    QCOMPARE(Acciones::pegarEn(dir.path()), 0);
}

void PruebaMover::copiarDejaElOriginalDondeEstaba() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString de = dir.filePath(QStringLiteral("d/hoja.xlsx"));
    const QString a = dir.filePath(QStringLiteral("d/copias"));
    QVERIFY(escribir(de, "numeros"));

    QVERIFY(Acciones::copiar(de, a));
    QVERIFY2(QFile::exists(de), "copiar se llevo el original");
    QCOMPARE(leer(QDir(a).filePath(QStringLiteral("hoja.xlsx"))), QByteArray("numeros"));
}

// `rename` recibe **un nombre, no una ruta**: una macro no saca algo de su
// carpeta con un renombrado. Para eso está `move`, que en la macro se lee como
// lo que es.
void PruebaMover::renombrarNoSacaNadaDeSuCarpeta() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString de = dir.filePath(QStringLiteral("d/viejo.txt"));
    QVERIFY(escribir(de, "texto"));

    QVERIFY(Acciones::renombrar(de, QStringLiteral("nuevo.txt")));
    QVERIFY(QFile::exists(dir.filePath(QStringLiteral("d/nuevo.txt"))));
    QVERIFY(!QFile::exists(de));

    // Con una ruta dentro, se rechaza: eso sería mover disfrazado.
    const QString ahora = dir.filePath(QStringLiteral("d/nuevo.txt"));
    QVERIFY2(!Acciones::renombrar(ahora, QStringLiteral("../fuera.txt")),
             "un renombrado saco el archivo de su carpeta");
    QVERIFY2(!Acciones::renombrar(ahora, QStringLiteral("sub/otro.txt")),
             "un renombrado metio el archivo en otra carpeta");
    QVERIFY(QFile::exists(ahora));

    // Y si ya hay uno con ese nombre, tampoco: renombrar no pisa nada.
    QVERIFY(escribir(dir.filePath(QStringLiteral("d/ocupado.txt")), "el de antes"));
    QVERIFY(!Acciones::renombrar(ahora, QStringLiteral("ocupado.txt")));
    QCOMPARE(leer(dir.filePath(QStringLiteral("d/ocupado.txt"))), QByteArray("el de antes"));
}

void PruebaMover::loQueNoExisteNoSeMueveYSeDice() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString noEsta = dir.filePath(QStringLiteral("d/fantasma.txt"));
    const QString a = dir.filePath(QStringLiteral("d/donde-sea"));

    QVERIFY(!Acciones::mover(noEsta, a));
    QVERIFY(!Acciones::copiar(noEsta, a));
    QVERIFY(!Acciones::renombrar(noEsta, QStringLiteral("otro.txt")));

    // Y no se crea la carpeta de destino por intentarlo: un fallo no deja
    // rastro.
    QVERIFY2(!QDir(a).exists(), "se creo la carpeta de un movimiento que no paso");

    // Vacíos, tampoco.
    QVERIFY(!Acciones::mover(QString(), a));
    QVERIFY(!Acciones::mover(noEsta, QString()));
    QVERIFY(!Acciones::crearCarpeta(QString()));
}

void PruebaMover::crearCarpetaQueYaEstaNoEsUnFallo() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString c = dir.filePath(QStringLiteral("a/b/c"));

    QVERIFY(Acciones::crearCarpeta(c));
    QVERIFY(QDir(c).exists());
    // Otra vez: ya está, y eso no es un fallo. Una macro que ordena descargas
    // llama a esto una vez por archivo.
    QVERIFY(Acciones::crearCarpeta(c));

    // Pero si donde iba la carpeta hay un archivo, sí lo es: pisarlo sería
    // borrar algo de alguien.
    const QString archivo = dir.filePath(QStringLiteral("a/b/estorbo"));
    QVERIFY(escribir(archivo));
    QVERIFY(!Acciones::crearCarpeta(archivo));
    QVERIFY(QFileInfo(archivo).isFile());
}

LEMON_PRUEBA(PruebaMover);

#include "tst_mover.moc"
