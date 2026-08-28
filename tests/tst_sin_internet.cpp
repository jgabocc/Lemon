// La octava regla: Lemon no habla con internet.
//
// Es el argumento de venta más fuerte que tiene el producto, y una regla que no
// se comprueba se rompe sin que nadie lo note. Aquí no se lee la intención: se
// recorre **todo** el código fuente, no una lista escrita a mano —una lista se
// queda vieja en cuanto alguien añade un archivo— y se busca cualquier cosa que
// pueda sacar un byte del equipo.
//
// Lo único que se permite es la tubería con nombre entre `lemon` y la ventana.
// `QLocalSocket` y `QLocalServer` viven en el módulo de red de Qt por cómo está
// repartido Qt, no porque hablen por red: en Windows son tuberías con nombre y
// no salen de la máquina.
//
// Lo que esta prueba **no** puede ver es lo que haga otro programa que Lemon
// lance: el puente de PowerShell corre las órdenes que tú escribes, y si esas
// órdenes bajan algo, lo bajan ellas. Para eso está `sin-internet.ps1`, que
// corre la suite entera con el tráfico saliente bloqueado de verdad.
#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QtTest>

#include "prueba.h"

namespace {

QString raizDelProyecto() { return QString::fromUtf8(LEMON_FUENTES); }

// Las carpetas del proyecto **no se escriben aquí**. Se leen del `CMakeLists.txt`
// de la raíz, que es donde de verdad se declara qué compone Lemon.
//
// Estaban escritas a mano, y era el mismo agujero que esta prueba dice evitar
// dos párrafos más arriba: se libró de una lista de archivos y se quedó con una
// de carpetas. Una carpeta nueva —el proceso de las macros, sin ir más lejos—
// no la recorría nadie, y la prueba seguía en verde diciendo que había mirado
// todo. Lo que se le añada a Lemon a partir de ahora entra solo.
//
// `third_party` se queda fuera: es código de otros y no se modifica aquí. Lo que
// importa es que Lemon no lo use para salir, y Lemon no tiene con qué.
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

        // `tests` tampoco: nombra lo prohibido a propósito, que es de lo que va.
        //
        // Y `http` tampoco, **y esa es toda la excepción**: es el proceso que
        // dispara las peticiones que tú escribiste (fase F), la única salida
        // prevista de la octava regla y la que `Lemon.md` §0 enmienda por su
        // nombre. Que esté escrita aquí, en una sola línea y con nombre propio,
        // es lo que hace que añadir una segunda salida tenga que ser un acto
        // deliberado: quien la añada tiene que venir a tocar esta lista.
        // Y `sql` tampoco, **por lo mismo**: una conexión a una base de datos
        // sale del equipo igual que una petición, y es igual de tuya —la
        // configuraste tú y la disparas tú—.
        //
        // Y `web` tampoco, que es la tercera y última. Es el proceso del
        // navegador de Lemon Pie, y su enchufe es TCP a `127.0.0.1` contra un
        // puerto que elige el sistema: por ahí no sale nada del equipo. **Quien
        // sale es el navegador**, y eso la octava regla lo dice enmendado y no
        // roto (`Docs/LemonPie.md` §3.5): una macro con permiso de navegador
        // habla con los dominios que declaró, se hacen cumplir interceptando la
        // navegación, y se sigue comprobando con un proxy. Lo que el navegador
        // hace por su cuenta —buscar actualizaciones, mandar métricas— va
        // apagado en los argumentos de arranque, precisamente para que lo que
        // se vea en ese proxy sea solo lo que la macro pidió.
        //
        // Son las tres únicas salidas previstas, y están las tres escritas aquí
        // con nombre propio.
        if (carpeta.startsWith(QLatin1String("third_party")) ||
            carpeta == QLatin1String("tests") ||
            carpeta == QLatin1String("http") ||
            carpeta == QLatin1String("sql") ||
            carpeta == QLatin1String("web")) {
            continue;
        }

        carpetas.append(carpeta);
    }

    return carpetas;
}

// Lo que sacaría algo del equipo. Se busca por lo que se escribe, no por lo que
// se importa: un `#include` se puede omitir con un forward declaration, pero
// para usar la clase hay que nombrarla.
const char* const kProhibido[] = {
    // Qt
    "QNetworkAccessManager", "QNetworkRequest", "QNetworkReply",
    "QNetworkDatagram", "QNetworkInterface", "QNetworkProxyFactory",
    "QTcpSocket", "QTcpServer", "QUdpSocket", "QSslSocket", "QSctpSocket",
    "QHostInfo", "QDnsLookup", "QHttpMultiPart", "QAbstractSocket",
    "QNetworkCookieJar", "QNetworkDiskCache", "QRestAccessManager",
    // Y las bases de datos. Una conexion sale del equipo igual que una
    // peticion, asi que **solo `lemon-sql` puede abrir una**: si aparece aqui,
    // es que alguien puso una salida nueva sin decirlo.
    "QSqlDatabase", "QSqlQuery", "QSqlDriver",
    // Windows. `socket(` y `connect(` no están: son los nombres de Qt también
    // -`QObject::connect`- y una prueba que grita por eso enseña a ignorarla.
    // Lo que hay que abrir para usarlos sí está, y sin eso no compilan.
    "WinHttpOpen", "WinHttpConnect", "InternetOpen", "InternetConnect",
    "URLDownloadToFile", "WSAStartup", "WSASocket", "getaddrinfo",
    "gethostbyname", "winsock", "ws2_32", "wininet", "winhttp",
    // y lo que se trae de fuera
    "libcurl", "curl_easy_init",
    // PowerShell, que es código de Lemon cuando lo escribe Lemon
    "Invoke-WebRequest", "Invoke-RestMethod", "Start-BitsTransfer",
    "System.Net.WebClient", "DownloadString",
};

// La tubería con nombre. Es lo único que se parece a una conexión y no sale del
// equipo, y solo puede estar donde está.
const char* const kTuberia[] = {"QLocalSocket", "QLocalServer"};

// Por camino, no por nombre de archivo: hay cuatro `main.cpp` en el proyecto y
// solo uno de ellos tiene por qué abrir la tubería.
const char* const kDondeValeLaTuberia[] = {"app/src/ServidorOrdenes.cpp",
                                           "app/src/ServidorOrdenes.h",
                                           "cli/main.cpp"};

bool estaEn(const char* const* lista, int cuantos, const QString& que) {
    for (int n = 0; n < cuantos; ++n)
        if (que.endsWith(QLatin1String(lista[n]))) return true;
    return false;
}

// Sin comentarios: «no usamos QNetworkAccessManager» es una frase, no una
// llamada, y hacerla fallar solo enseñaría a no escribirla.
QString sinComentarios(QString texto) {
    static const QRegularExpression deLinea(QStringLiteral("//[^\n]*"));
    static const QRegularExpression deBloque(QStringLiteral("/\\*.*?\\*/"),
                                             QRegularExpression::DotMatchesEverythingOption);
    texto.replace(deBloque, QString());
    texto.replace(deLinea, QString());
    return texto;
}

}  // namespace

class PruebaSinInternet : public QObject {
    Q_OBJECT

private slots:
    void seRecorreTodoLoQueCompoLemon();
    void elCodigoNoTieneNiUnaLineaDeRed();
    void laTuberiaConNombreEsLoUnicoQueSeParece();
    void nadieSeTraeElModuloDeRedSinNecesitarlo();
};

// Que la lista de carpetas siga saliendo de donde tiene que salir.
//
// Sin esto, un `CMakeLists.txt` que dejara de leerse dejaría la lista vacía y la
// prueba de abajo pasaría habiendo mirado cero archivos. La comprobación de que
// miró más de cincuenta lo taparía a medias; esto lo dice claro.
void PruebaSinInternet::seRecorreTodoLoQueCompoLemon() {
    const QStringList carpetas = carpetasDelProyecto();

    QVERIFY2(!carpetas.isEmpty(),
             "no se pudo leer qué carpetas componen Lemon del CMakeLists de la raíz");

    for (const QString& carpeta : carpetas) {
        const QString donde = QDir(raizDelProyecto()).filePath(carpeta);
        QVERIFY2(QDir(donde).exists(),
                 qPrintable(QStringLiteral("el CMakeLists nombra '%1' y no está")
                                .arg(carpeta)));
    }

    // Las que había escritas a mano siguen estando: si alguna desapareciera de
    // la lista automática, esto lo diría en lugar de dejar de mirarla en silencio.
    for (const char* imprescindible : {"core", "app", "cli", "indexador"}) {
        QVERIFY2(carpetas.contains(QString::fromLatin1(imprescindible)),
                 qPrintable(QStringLiteral("'%1' dejó de recorrerse")
                                .arg(QString::fromLatin1(imprescindible))));
    }
}

void PruebaSinInternet::elCodigoNoTieneNiUnaLineaDeRed() {
    QStringList culpables;
    int mirados = 0;

    for (const QString& carpeta : carpetasDelProyecto()) {
        const QString donde = QDir(raizDelProyecto()).filePath(carpeta);
        QDirIterator it(donde,
                        {QStringLiteral("*.cpp"), QStringLiteral("*.h"),
                         QStringLiteral("*.ps1")},
                        QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString archivo = it.next();
            QFile f(archivo);
            if (!f.open(QIODevice::ReadOnly)) continue;
            const QString texto = sinComentarios(QString::fromUtf8(f.readAll()));
            ++mirados;

            for (const char* que : kProhibido) {
                if (!texto.contains(QLatin1String(que))) continue;
                culpables.append(QStringLiteral("%1 → %2")
                                     .arg(QFileInfo(archivo).fileName(),
                                          QString::fromLatin1(que)));
            }
        }
    }

    QVERIFY2(mirados > 50, "no se encontró el código fuente");
    QVERIFY2(culpables.isEmpty(),
             qPrintable(QStringLiteral(
                            "Lemon no habla con internet, y esto sí lo haría:\n%1")
                            .arg(culpables.join(QStringLiteral("\n")))));
}

// Que la tubería siga siendo local, y que siga estando solo donde tiene que
// estar. Si aparece en un archivo nuevo, es que alguien está montando otro
// canal y hay que mirarlo.
void PruebaSinInternet::laTuberiaConNombreEsLoUnicoQueSeParece() {
    QStringList fuera;

    for (const QString& carpeta : carpetasDelProyecto()) {
        const QString donde = QDir(raizDelProyecto()).filePath(carpeta);
        QDirIterator it(donde, {QStringLiteral("*.cpp"), QStringLiteral("*.h")},
                        QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString archivo = QDir::fromNativeSeparators(it.next());
            const QString nombre = QFileInfo(archivo).fileName();
            if (estaEn(kDondeValeLaTuberia,
                       int(std::size(kDondeValeLaTuberia)), archivo))
                continue;

            QFile f(archivo);
            if (!f.open(QIODevice::ReadOnly)) continue;
            const QString texto = sinComentarios(QString::fromUtf8(f.readAll()));

            for (const char* que : kTuberia)
                if (texto.contains(QLatin1String(que)))
                    fuera.append(QStringLiteral("%1 → %2")
                                     .arg(nombre, QString::fromLatin1(que)));
        }
    }
    QVERIFY2(fuera.isEmpty(), qPrintable(fuera.join(QStringLiteral("\n"))));
}

// `lemon-core` no necesita el módulo de red y no lo enlaza. Enlazarlo «por si
// acaso» es lo que hace que un día alguien lo use sin que nadie se entere: si
// no está, no compila, y eso es una conversación.
void PruebaSinInternet::nadieSeTraeElModuloDeRedSinNecesitarlo() {
    QFile f(QDir(raizDelProyecto()).filePath(QStringLiteral("core/CMakeLists.txt")));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QString texto = QString::fromUtf8(f.readAll());

    // Las lineas que enlazan, no el archivo entero: el archivo lleva un
    // comentario que explica justo esto y nombra el modulo.
    const QString marca = QStringLiteral("target_link_libraries(lemon-core");
    int cuantas = 0;
    for (int n = texto.indexOf(marca); n >= 0; n = texto.indexOf(marca, n + 1)) {
        const int cierra = texto.indexOf(QLatin1Char(')'), n);
        QVERIFY(cierra > n);
        const QString linea = texto.mid(n, cierra - n);
        QVERIFY2(!linea.contains(QStringLiteral("Qt6::Network")),
                 "lemon-core no usa la red: no tiene por que enlazarla");
        ++cuantas;
    }
    QVERIFY2(cuantas > 0, "no se encontro como enlaza lemon-core");
}

LEMON_PRUEBA(PruebaSinInternet);

#include "tst_sin_internet.moc"
