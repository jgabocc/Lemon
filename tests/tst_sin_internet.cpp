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

// Las carpetas del proyecto. `third_party` no: SQLite es de otros y no se
// modifica aquí; lo que importa es que Lemon no lo use para salir, y Lemon no
// tiene con qué.
const char* const kCarpetas[] = {"core", "app", "cli", "indexador", "wiki"};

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
    void elCodigoNoTieneNiUnaLineaDeRed();
    void laTuberiaConNombreEsLoUnicoQueSeParece();
    void nadieSeTraeElModuloDeRedSinNecesitarlo();
};

void PruebaSinInternet::elCodigoNoTieneNiUnaLineaDeRed() {
    QStringList culpables;
    int mirados = 0;

    for (const char* carpeta : kCarpetas) {
        const QString donde =
            QDir(raizDelProyecto()).filePath(QString::fromLatin1(carpeta));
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

    for (const char* carpeta : kCarpetas) {
        const QString donde =
            QDir(raizDelProyecto()).filePath(QString::fromLatin1(carpeta));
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
