// Los criterios de aceptacion de la fase 3 que se miden con numeros:
//
//   - el indice no puede pasarse de tamano (~350 MB por millon de elementos)
//   - escanear C: entero tiene que costar menos de 60 s en un disco rapido
//   - el numero de elementos tiene que cuadrar con lo que ensena el Explorador
//
// El primero se comprueba siempre, con un arbol sintetico de rutas realistas.
// Los otros dos necesitan leer la tabla maestra del disco, y eso solo se puede
// con permisos de administrador — que es como Lemon se instala. Sin ellos, la
// prueba lo dice y se salta, en vez de fingir que paso.
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>

#include "lemon/Escaner.h"
#include "lemon/Indice.h"
#include "lemon/plataforma/Volumenes.h"
#include "prueba.h"

using namespace lemon;

namespace {

// Cuantas filas se generan para medir la densidad. Con cien mil ya se estabiliza
// y la prueba sigue tardando poco.
constexpr int kFilasDeMuestra = 100000;

// Nombres y carpetas parecidos a los de un disco de trabajo de verdad, para que
// la medida no salga optimista con rutas cortas inventadas.
const char* const kCarpetas[] = {
    "Proyectos\\atsol\\src\\Toll.Domain\\Entities",
    "Proyectos\\atsol\\tests\\Toll.IntegrationTests",
    "Proyectos\\kapisoft-pos\\node_modules\\@angular\\core\\esm2022",
    "Windows\\WinSxS\\amd64_microsoft-windows-shell32_31bf3856ad364e35",
    "Users\\gabriel\\AppData\\Local\\Microsoft\\Edge\\User Data\\Default\\Cache",
    "Program Files\\Microsoft Visual Studio\\2022\\Community\\Common7\\IDE",
};
const char* const kExtensiones[] = {"cs", "sql", "png", "jpg", "dll", "js", "pdf", "txt"};

}  // namespace

class PruebaIndiceGrande : public QObject {
    Q_OBJECT

private slots:
    void elIndiceCabeEnLoPrevisto();
    void elSegundoPaseLeeElDiscoDeVerdad();
    void escanearElDiscoDeVerdad();
};

void PruebaIndiceGrande::elIndiceCabeEnLoPrevisto() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString ruta = dir.filePath(QStringLiteral("medida.db"));

    Indice i;
    QVERIFY2(i.abrir(ruta), qPrintable(i.ultimoError()));

    QElapsedTimer reloj;
    reloj.start();
    QVERIFY(i.comenzarLote());
    for (int n = 0; n < kFilasDeMuestra; ++n) {
        const QString carpeta =
            QLatin1String("C:\\") + QLatin1String(kCarpetas[n % 6]);
        const QString nombre = QStringLiteral("archivo-%1-%2.%3")
                                   .arg(n)
                                   .arg(QStringLiteral("garita-nocturna"))
                                   .arg(QLatin1String(kExtensiones[n % 8]));
        Entrada e;
        e.volumen = QStringLiteral("C:");
        e.ruta = carpeta + QLatin1Char('\\') + nombre;
        e.nombre = nombre;
        e.extension = QLatin1String(kExtensiones[n % 8]);
        e.tamano = 1024LL * (n % 5000);
        e.tipo = TipoEntrada::Archivo;
        e.ref = 1000u + static_cast<quint64>(n);
        e.refPadre = 100u + static_cast<quint64>(n % 6);
        QVERIFY(i.anadir(e));
    }
    QVERIFY(i.terminarLote());
    const qint64 msEscritura = reloj.elapsed();

    QCOMPARE(i.estado().archivos, qint64(kFilasDeMuestra));

    // El tamano real del archivo, con su diario aparte.
    i.cerrar();
    qint64 bytes = QFileInfo(ruta).size();
    for (const QString& extra : {QStringLiteral("-wal"), QStringLiteral("-shm")})
        bytes += QFileInfo(ruta + extra).size();

    const double porElemento = double(bytes) / kFilasDeMuestra;
    const double porMillonMB = porElemento * 1000000.0 / (1024.0 * 1024.0);
    qInfo("%d filas en %lld ms; %.0f bytes por elemento; %.0f MB por millon",
          kFilasDeMuestra, msEscritura, porElemento, porMillonMB);

    // El criterio de la fase: del orden de 350 MB por millon.
    QVERIFY2(porMillonMB < 350.0,
             qPrintable(QStringLiteral("%1 MB por millon").arg(porMillonMB, 0, 'f', 0)));
}

// El segundo pase —peso y fechas— no necesita permisos especiales, así que se
// comprueba contra archivos de verdad creados para la ocasión.
void PruebaIndiceGrande::elSegundoPaseLeeElDiscoDeVerdad() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString carpeta = QDir(dir.path()).absolutePath();
    const QString letra = carpeta.left(2);

    struct { const char* nombre; int bytes; } muestras[] = {
        {"uno.txt", 1000}, {"dos.bin", 25000}, {"tres.dat", 7}};
    for (const auto& m : muestras) {
        QFile f(QDir(carpeta).filePath(QLatin1String(m.nombre)));
        QVERIFY(f.open(QIODevice::WriteOnly));
        QVERIFY(f.write(QByteArray(m.bytes, 'x')) == m.bytes);
        f.close();
    }
    QVERIFY(QDir(carpeta).mkdir(QStringLiteral("dentro")));

    auto volumenes = crearVolumenes();
    auto lector = volumenes->abrir(letra);
    if (!lector) QSKIP("no se pudo abrir la unidad del directorio temporal");

    QHash<QString, DetalleArchivo> vistos;
    const bool ok = lector->detallesDe(QDir::toNativeSeparators(carpeta),
                                       [&](const DetalleArchivo& d) {
                                           vistos.insert(d.nombre, d);
                                       });
    QVERIFY2(ok, "no se pudo enumerar la carpeta");
    QCOMPARE(vistos.size(), 4);

    for (const auto& m : muestras) {
        const DetalleArchivo d = vistos.value(QLatin1String(m.nombre));
        QCOMPARE(d.tamano, qint64(m.bytes));
        QVERIFY(!d.directorio);
        QVERIFY2(d.modificado.isValid(), m.nombre);
        // La fecha tiene que ser de ahora mismo, no de 1601.
        QVERIFY(qAbs(d.modificado.secsTo(QDateTime::currentDateTimeUtc())) < 600);
    }
    QVERIFY(vistos.value(QStringLiteral("dentro")).directorio);
}

void PruebaIndiceGrande::escanearElDiscoDeVerdad() {
    auto volumenes = crearVolumenes();
    QVERIFY(volumenes != nullptr);

    QString letra;
    for (const InfoVolumen& v : volumenes->listar())
        if (v.sirve()) {
            letra = v.letra;
            break;
        }
    if (letra.isEmpty()) QSKIP("este equipo no tiene ninguna unidad con tabla maestra");

    {
        // Se prueba a leer un solo registro: si el sistema no deja, no tiene
        // sentido seguir.
        auto sonda = volumenes->abrir(letra);
        const bool sePuede =
            sonda && sonda->recorrerTablaMaestra([](const RegistroArchivo&) { return false; });
        if (!sePuede)
            QSKIP("leer la tabla maestra necesita permisos de administrador, que es "
                  "como Lemon se instala; vuelve a lanzar las pruebas elevado");
    }

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString ruta = dir.filePath(QStringLiteral("real.db"));

    Indice i;
    QVERIFY(i.abrir(ruta));
    Escaner e(i, *volumenes);

    QElapsedTimer reloj;
    reloj.start();
    QVERIFY2(e.escanearVolumen(letra), "no se pudo leer la tabla maestra");
    const qint64 ms = reloj.elapsed();

    const EstadoIndice st = i.estado();
    i.cerrar();

    qint64 bytes = QFileInfo(ruta).size();
    for (const QString& extra : {QStringLiteral("-wal"), QStringLiteral("-shm")})
        bytes += QFileInfo(ruta + extra).size();
    const double porMillonMB =
        st.elementos() > 0 ? double(bytes) / st.elementos() * 1000000.0 / (1024.0 * 1024.0)
                           : 0.0;

    qInfo("%s: %lld archivos y %lld carpetas en %lld ms; %.0f MB por millon",
          qPrintable(letra), st.archivos, st.carpetas, ms, porMillonMB);

    QVERIFY2(st.elementos() > 1000, "la unidad salio casi vacia: algo no se leyo");
    QVERIFY2(ms < 60000, qPrintable(QStringLiteral("tardo %1 ms").arg(ms)));
    QVERIFY2(porMillonMB < 350.0,
             qPrintable(QStringLiteral("%1 MB por millon").arg(porMillonMB, 0, 'f', 0)));
}

LEMON_PRUEBA(PruebaIndiceGrande);

#include "tst_indice_grande.moc"
