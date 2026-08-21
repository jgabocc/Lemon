// Las exclusiones: por ruta y por patron, y que no se lleven por delante lo
// que solo se parece.
#include <QtTest>

#include "lemon/Ajustes.h"
#include "lemon/Exclusiones.h"
#include "lemon/Indice.h"
#include "prueba.h"

using namespace lemon;

class PruebaExclusiones : public QObject {
    Q_OBJECT

private slots:
    void deFabricaSobranWindowsYLaCarpetaDeLemon();
    void sinReglasNoExcluyeNada();
    void porRuta();
    void unaRutaParecidaNoCuenta();
    void porPatron();
    void patronesConInterrogante();
    void noAdmiteReglasVaciasNiRepetidas();
    void seQuitanReglas();
    void seGuardanYSeRecuperan();
    void coincidePatronSuelto();
};

// De fabrica sobran dos cosas, y las dos por un motivo concreto.
//
// La carpeta de Windows, porque ahi dentro no hay nada que el usuario busque.
// Y la carpeta donde Lemon guarda lo suyo, porque se escribe sin parar: si
// entrara, cada escritura del propio indice acabaria en el diario del disco, el
// vigilante la leeria, y Lemon se pasaria el dia detectandose a si mismo.
//
// Todo lo demas —y sobre todo, todo lo del usuario— se indexa igual.
void PruebaExclusiones::deFabricaSobranWindowsYLaCarpetaDeLemon() {
    const Exclusiones e = Exclusiones::porDefecto();
    QVERIFY(!e.vacio());
    QCOMPARE(e.reglas().size(), 2);
    for (const Exclusion& r : e.reglas())
        QVERIFY(r.clase == ClaseExclusion::Ruta);

    // La carpeta de Lemon, con lo que haya dentro.
    const QString suya = Ajustes::carpetaDatos();
    QVERIFY(!suya.isEmpty());
    QVERIFY(e.excluye(suya, QStringLiteral("Lemon")));
    QVERIFY(e.excluye(suya + QStringLiteral("\\index.db"), QStringLiteral("index.db")));

    // Donde esta Windows se le pregunta al sistema, no se supone.
    const QString windows = Exclusiones::carpetaDeWindows();
    QVERIFY(!windows.isEmpty());
    QVERIFY2(windows.endsWith(QStringLiteral("Windows"), Qt::CaseInsensitive),
             qPrintable(windows));

    QVERIFY(e.excluye(windows, QStringLiteral("Windows")));
    QVERIFY(e.excluye(windows + QStringLiteral("\\System32\\kernel32.dll"),
                      QStringLiteral("kernel32.dll")));
    QVERIFY(e.excluye(windows + QStringLiteral("\\WinSxS\\lo que sea\\a.dll"),
                      QStringLiteral("a.dll")));

    // Y nada mas. Los archivos del usuario entran todos.
    for (const char* ruta : {"D:\\Proyectos\\atsol\\notas.txt",
                             "C:\\Users\\gabriel\\Desktop\\garita-03.jpg",
                             "C:\\Program Files\\DBeaver\\dbeaver.exe",
                             "D:\\algo\\node_modules"}) {
        const QString r = QString::fromLatin1(ruta);
        QVERIFY2(!e.excluye(r, r.mid(r.lastIndexOf(QLatin1Char('\\')) + 1)),
                 qPrintable(r));
    }
    // Una carpeta que solo empieza parecido tampoco cuenta.
    QVERIFY(!e.excluye(windows + QStringLiteral("Viejo\\a.dll"), QStringLiteral("a.dll")));

    // Son reglas como cualquier otra: se pueden quitar las dos.
    Exclusiones sinEllas = Exclusiones::porDefecto();
    while (!sinEllas.reglas().isEmpty()) {
        const Exclusion primera = sinEllas.reglas().at(0);
        QVERIFY(sinEllas.quitar(primera));
    }
    QVERIFY(sinEllas.vacio());
    QVERIFY(!sinEllas.excluye(windows + QStringLiteral("\\System32\\kernel32.dll"),
                              QStringLiteral("kernel32.dll")));
}

void PruebaExclusiones::sinReglasNoExcluyeNada() {
    const Exclusiones e;
    QVERIFY(e.vacio());
    QVERIFY(!e.excluye(QStringLiteral("C:\\Windows\\System32\\kernel32.dll"),
                       QStringLiteral("kernel32.dll")));
    QVERIFY(!e.excluye(QStringLiteral("D:\\algo\\node_modules"),
                       QStringLiteral("node_modules")));
}

void PruebaExclusiones::porRuta() {
    Exclusiones e;
    QVERIFY(e.anadirRuta(QStringLiteral("D:\\Proyectos\\atsol\\assets")));

    QVERIFY(e.excluye(QStringLiteral("D:\\Proyectos\\atsol\\assets"),
                      QStringLiteral("assets")));
    QVERIFY(e.excluye(QStringLiteral("D:\\Proyectos\\atsol\\assets\\capturas\\uno.jpg"),
                      QStringLiteral("uno.jpg")));
    // Sin distinguir mayusculas: Windows tampoco las distingue.
    QVERIFY(e.excluye(QStringLiteral("d:\\proyectos\\ATSOL\\Assets\\dos.png"),
                      QStringLiteral("dos.png")));

    QVERIFY(!e.excluye(QStringLiteral("D:\\Proyectos\\atsol\\scripts\\uno.sql"),
                       QStringLiteral("uno.sql")));

    // La barra final da igual.
    Exclusiones f;
    QVERIFY(f.anadirRuta(QStringLiteral("D:\\Temporales\\")));
    QVERIFY(f.excluye(QStringLiteral("D:\\Temporales\\algo.txt"), QStringLiteral("algo.txt")));
}

void PruebaExclusiones::unaRutaParecidaNoCuenta() {
    Exclusiones e;
    QVERIFY(e.anadirRuta(QStringLiteral("D:\\datos")));

    QVERIFY(e.excluye(QStringLiteral("D:\\datos\\uno.txt"), QStringLiteral("uno.txt")));
    // "D:\datos2" empieza igual pero no esta dentro de "D:\datos".
    QVERIFY(!e.excluye(QStringLiteral("D:\\datos2\\uno.txt"), QStringLiteral("uno.txt")));
    QVERIFY(!e.excluye(QStringLiteral("D:\\datosviejos"), QStringLiteral("datosviejos")));
}

void PruebaExclusiones::porPatron() {
    Exclusiones e;
    QVERIFY(e.anadirPatron(QStringLiteral("node_modules")));
    QVERIFY(e.anadirPatron(QStringLiteral("*.tmp")));

    QVERIFY(e.excluye(QStringLiteral("D:\\app\\node_modules"),
                      QStringLiteral("node_modules")));
    QVERIFY(e.excluye(QStringLiteral("C:\\otro\\node_modules"),
                      QStringLiteral("node_modules")));
    QVERIFY(e.excluye(QStringLiteral("D:\\app\\borrame.tmp"), QStringLiteral("borrame.tmp")));
    QVERIFY(e.excluye(QStringLiteral("D:\\app\\BORRAME.TMP"), QStringLiteral("BORRAME.TMP")));

    QVERIFY(!e.excluye(QStringLiteral("D:\\app\\node_modules_viejo"),
                       QStringLiteral("node_modules_viejo")));
    QVERIFY(!e.excluye(QStringLiteral("D:\\app\\bueno.txt"), QStringLiteral("bueno.txt")));
    // El patron mira el nombre, no la ruta entera.
    QVERIFY(!e.excluye(QStringLiteral("D:\\tmp\\bueno.txt"), QStringLiteral("bueno.txt")));
}

void PruebaExclusiones::patronesConInterrogante() {
    Exclusiones e;
    QVERIFY(e.anadirPatron(QStringLiteral("garita-0?.jpg")));

    QVERIFY(e.excluye(QStringLiteral("D:\\x\\garita-03.jpg"), QStringLiteral("garita-03.jpg")));
    QVERIFY(e.excluye(QStringLiteral("D:\\x\\garita-07.jpg"), QStringLiteral("garita-07.jpg")));
    QVERIFY(!e.excluye(QStringLiteral("D:\\x\\garita-003.jpg"),
                       QStringLiteral("garita-003.jpg")));
    QVERIFY(!e.excluye(QStringLiteral("D:\\x\\garita-.jpg"), QStringLiteral("garita-.jpg")));
}

void PruebaExclusiones::noAdmiteReglasVaciasNiRepetidas() {
    Exclusiones e;
    QVERIFY(!e.anadirPatron(QString()));
    QVERIFY(!e.anadirPatron(QStringLiteral("   ")));
    QVERIFY(!e.anadirRuta(QStringLiteral("")));
    QVERIFY(e.vacio());

    QVERIFY(e.anadirPatron(QStringLiteral("*.tmp")));
    QVERIFY(!e.anadirPatron(QStringLiteral("*.tmp")));
    QVERIFY(!e.anadirPatron(QStringLiteral("*.TMP")));  // no distingue mayusculas
    QCOMPARE(e.reglas().size(), 1);

    // La misma cadena como ruta si es otra regla distinta.
    QVERIFY(e.anadirRuta(QStringLiteral("*.tmp")));
    QCOMPARE(e.reglas().size(), 2);
}

void PruebaExclusiones::seQuitanReglas() {
    Exclusiones e;
    e.anadirPatron(QStringLiteral("*.tmp"));
    e.anadirRuta(QStringLiteral("D:\\Temporales"));
    QCOMPARE(e.reglas().size(), 2);

    QVERIFY(e.quitar({ClaseExclusion::Patron, QStringLiteral("*.tmp"), true}));
    QCOMPARE(e.reglas().size(), 1);
    QVERIFY(!e.excluye(QStringLiteral("D:\\x\\a.tmp"), QStringLiteral("a.tmp")));
    QVERIFY(e.excluye(QStringLiteral("D:\\Temporales\\a.txt"), QStringLiteral("a.txt")));

    QVERIFY(!e.quitar({ClaseExclusion::Patron, QStringLiteral("no-esta"), true}));

    e.limpiar();
    QVERIFY(e.vacio());
}

void PruebaExclusiones::seGuardanYSeRecuperan() {
    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));

    Exclusiones e;
    e.anadirRuta(QStringLiteral("D:\\Temporales"));
    e.anadirPatron(QStringLiteral("node_modules"));
    QVERIFY(e.guardar(i));

    Exclusiones leidas;
    QVERIFY(leidas.cargar(i));
    QCOMPARE(leidas.reglas().size(), 2);
    QVERIFY(leidas.excluye(QStringLiteral("D:\\Temporales\\a.txt"), QStringLiteral("a.txt")));
    QVERIFY(leidas.excluye(QStringLiteral("C:\\p\\node_modules"),
                           QStringLiteral("node_modules")));
}

void PruebaExclusiones::coincidePatronSuelto() {
    QVERIFY(coincidePatron(QStringLiteral("*.jpg"), QStringLiteral("garita-03.jpg")));
    QVERIFY(coincidePatron(QStringLiteral("*.JPG"), QStringLiteral("garita-03.jpg")));
    QVERIFY(coincidePatron(QStringLiteral("toll*.sql"),
                           QStringLiteral("toll-purga-mensual.sql")));
    QVERIFY(coincidePatron(QStringLiteral("gari?a-03.jpg"), QStringLiteral("garita-03.jpg")));
    QVERIFY(coincidePatron(QStringLiteral("*"), QStringLiteral("cualquier cosa")));
    QVERIFY(coincidePatron(QStringLiteral("a*b*c"), QStringLiteral("axxbyyc")));

    QVERIFY(!coincidePatron(QStringLiteral("*.jpg"), QStringLiteral("garita-03.jpeg")));
    QVERIFY(!coincidePatron(QStringLiteral("toll*.sql"), QStringLiteral("otro-toll.sql")));
    QVERIFY(!coincidePatron(QStringLiteral("a*b*c"), QStringLiteral("axxbyy")));
    QVERIFY(!coincidePatron(QStringLiteral("exacto"), QStringLiteral("exacto2")));

    // Sin acentos: escribir deprisa tambien encuentra.
    QVERIFY(coincidePatron(QStringLiteral("garita*"), QString::fromUtf8("garíta-03.jpg")));
}

LEMON_PRUEBA(PruebaExclusiones);

#include "tst_exclusiones.moc"
