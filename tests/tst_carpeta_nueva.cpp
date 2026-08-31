// «Nueva carpeta con Lemon»: pedir el nombre y crearla con él.
//
// ── qué pasaba ──────────────────────────────────────────────────────────────
//
// La entrada del menú del clic derecho creaba una carpeta llamada «Nueva
// carpeta» y dejaba al Explorador enseñándola con el nombre seleccionado, para
// que quien la pidió terminara de escribirlo allí. Es un paso de más y no se
// entiende: se le pide una carpeta a Lemon y Lemon te devuelve al Explorador a
// medio hacer.
//
// ── qué se comprueba ────────────────────────────────────────────────────────
//
// Sobre todo lo que **no** se puede llamar una carpeta en Windows, que es lo
// que nadie tiene por qué saberse: los caracteres prohibidos, el punto y el
// espacio del final —que Windows se come sin avisar, y entonces la carpeta no
// se llama como se escribió— y los nombres reservados desde los tiempos del
// DOS. Sin esto, escribir uno de ellos no hacía nada y no decía nada.
#include <QDir>
#include <QLineEdit>
#include <QTemporaryDir>
#include <QtTest>

#include "Acciones.h"
#include "PedirNombre.h"
#include "lemon/Textos.h"
#include "lemon/Theme.h"
#include "prueba.h"

using namespace lemon;

class PruebaCarpetaNueva : public QObject {
    Q_OBJECT

private slots:
    void init();

    void elNombreQueSeProponeEsUnoLibre();
    void unNombreNormalVale();
    void losCaracteresProhibidosSeDicen();
    void elPuntoYElEspacioDelFinalSeDicen();
    void losNombresReservadosDeWindowsSeDicen();
    void unaCarpetaQueYaEstaSeDice();
    void laCreaConElNombreQueSeLeDio();
    void loQueNoValeNoCreaNada();
    void seDibujaEntera();

private:
    QTemporaryDir m_dir;
};

void PruebaCarpetaNueva::init() { QVERIFY(m_dir.isValid()); }

void PruebaCarpetaNueva::elNombreQueSeProponeEsUnoLibre() {
    const QString base = T(Txt::accion_carpetaNueva);
    QCOMPARE(Acciones::nombreLibreParaCarpeta(m_dir.path()), base);

    // Con la primera puesta, se propone la segunda: el mismo criterio que el
    // Explorador.
    QVERIFY(QDir(m_dir.path()).mkdir(base));
    QCOMPARE(Acciones::nombreLibreParaCarpeta(m_dir.path()),
             QStringLiteral("%1 (2)").arg(base));
}

void PruebaCarpetaNueva::unNombreNormalVale() {
    for (const QString& bueno : {QStringLiteral("Facturas"),
                                 QStringLiteral("2026 · cierre"),
                                 QStringLiteral("mañana"),
                                 QStringLiteral("a.b.c"),
                                 QStringLiteral("CONtabilidad")}) {
        const QString queja = Acciones::porQueNoValeEseNombre(bueno, m_dir.path());
        QVERIFY2(queja.isEmpty(),
                 qPrintable(QStringLiteral("«%1» debería valer y dice: %2")
                                .arg(bueno, queja)));
    }
}

void PruebaCarpetaNueva::losCaracteresProhibidosSeDicen() {
    // Uno por cada carácter que Windows no deja.
    for (const QString& malo : {QStringLiteral("a/b"), QStringLiteral("a\\b"),
                                QStringLiteral("a:b"), QStringLiteral("a*b"),
                                QStringLiteral("a?b"), QStringLiteral("a\"b"),
                                QStringLiteral("a<b"), QStringLiteral("a>b"),
                                QStringLiteral("a|b")}) {
        QVERIFY2(!Acciones::porQueNoValeEseNombre(malo, m_dir.path()).isEmpty(),
                 qPrintable(QStringLiteral("«%1» pasó y no debería").arg(malo)));
    }

    // Y vacío tampoco vale, ni un puñado de espacios.
    QVERIFY(!Acciones::porQueNoValeEseNombre(QString(), m_dir.path()).isEmpty());
    QVERIFY(!Acciones::porQueNoValeEseNombre(QStringLiteral("   "), m_dir.path()).isEmpty());
}

// El punto del final Windows se lo come sin avisar, y entonces la carpeta no se
// llama como se escribió: eso se dice. Los espacios de los lados se recortan y
// ya está, que rechazar « Enero » por un espacio que ni se ve es pasarse.
void PruebaCarpetaNueva::elPuntoYElEspacioDelFinalSeDicen() {
    QVERIFY(!Acciones::porQueNoValeEseNombre(QStringLiteral("informes."), m_dir.path())
                 .isEmpty());
    QVERIFY(Acciones::porQueNoValeEseNombre(QStringLiteral("informes "), m_dir.path())
                .isEmpty());
    // Pero un punto en medio sí vale.
    QVERIFY(Acciones::porQueNoValeEseNombre(QStringLiteral("v1.2"), m_dir.path()).isEmpty());
}

void PruebaCarpetaNueva::losNombresReservadosDeWindowsSeDicen() {
    for (const QString& malo : {QStringLiteral("CON"), QStringLiteral("nul"),
                                QStringLiteral("Prn"), QStringLiteral("COM1"),
                                QStringLiteral("LPT9"), QStringLiteral("NUL.txt")}) {
        QVERIFY2(!Acciones::porQueNoValeEseNombre(malo, m_dir.path()).isEmpty(),
                 qPrintable(QStringLiteral("«%1» pasó y no debería").arg(malo)));
    }
}

void PruebaCarpetaNueva::unaCarpetaQueYaEstaSeDice() {
    QVERIFY(QDir(m_dir.path()).mkdir(QStringLiteral("Facturas")));
    const QString queja =
        Acciones::porQueNoValeEseNombre(QStringLiteral("Facturas"), m_dir.path());
    QVERIFY2(!queja.isEmpty(), "no dijo que ya estaba");
    QVERIFY2(queja.contains(QStringLiteral("Facturas")), qPrintable(queja));

    // Sin decir dónde, no se puede saber si está: entonces el nombre vale.
    QVERIFY(Acciones::porQueNoValeEseNombre(QStringLiteral("Facturas")).isEmpty());
}

void PruebaCarpetaNueva::laCreaConElNombreQueSeLeDio() {
    const QString creada =
        Acciones::crearCarpetaNueva(m_dir.path(), QStringLiteral("Cierre 2026"));
    QVERIFY2(!creada.isEmpty(), "no se creó");
    QVERIFY(QDir(m_dir.path()).exists(QStringLiteral("Cierre 2026")));
    QVERIFY2(creada.endsWith(QStringLiteral("Cierre 2026")), qPrintable(creada));

    // Los espacios de los lados se quitan: nadie quiere una carpeta que se
    // llame « Cierre ».
    QVERIFY(!Acciones::crearCarpetaNueva(m_dir.path(), QStringLiteral("  Enero  ")).isEmpty());
    QVERIFY(QDir(m_dir.path()).exists(QStringLiteral("Enero")));
}

// Y lo que no vale no crea nada a medias.
void PruebaCarpetaNueva::loQueNoValeNoCreaNada() {
    const int antes = QDir(m_dir.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size();
    for (const QString& malo : {QStringLiteral("a/b"), QStringLiteral("NUL"),
                                QStringLiteral("acaba."), QString()}) {
        QVERIFY2(Acciones::crearCarpetaNueva(m_dir.path(), malo).isEmpty(),
                 qPrintable(QStringLiteral("«%1» creó algo").arg(malo)));
    }
    QCOMPARE(QDir(m_dir.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size(), antes);
}

void PruebaCarpetaNueva::seDibujaEntera() {
    PedirNombre pedir(m_dir.path());
    pedir.aplicarTema(Tema::oscuro());

    // De entrada trae puesto un nombre libre: quien quiera ese acepta con Enter
    // y no tiene que escribir nada.
    QCOMPARE(pedir.nombre(), Acciones::nombreLibreParaCarpeta(m_dir.path()));

    const QPixmap foto = pedir.grab();
    QVERIFY(!foto.isNull());
    const QString donde =
        QDir(QDir::tempPath()).filePath(QStringLiteral("lemon-carpeta-nueva.png"));
    QVERIFY(foto.save(donde));
    qInfo("la ventanita de la carpeta nueva (%d x %d): %s", foto.width(), foto.height(),
          qPrintable(donde));

    // Y con una queja puesta: crece para que quepa, que un aviso que se sale
    // del cristal es peor que no darlo.
    auto* campo = pedir.findChild<QLineEdit*>(QStringLiteral("folder-name"));
    QVERIFY2(campo, "no hay campo donde escribir");
    campo->setText(QStringLiteral("informes."));
    QTest::keyClick(campo, Qt::Key_Return);
    qApp->processEvents();
    const QPixmap conQueja = pedir.grab();
    QVERIFY2(conQueja.height() > foto.height(), "no creció para el aviso");
    const QString otra =
        QDir(QDir::tempPath()).filePath(QStringLiteral("lemon-carpeta-queja.png"));
    QVERIFY(conQueja.save(otra));
    qInfo("y con el aviso (%d x %d): %s", conQueja.width(), conQueja.height(),
          qPrintable(otra));

    // Y nada se creó: la queja no es un aviso decorativo.
    QVERIFY(!QDir(m_dir.path()).exists(QStringLiteral("informes.")));
}

LEMON_PRUEBA(PruebaCarpetaNueva);

#include "tst_carpeta_nueva.moc"
