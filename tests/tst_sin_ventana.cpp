// `lemon macro` sin ventana: lo que hace, y sobre todo lo que **no** hace.
//
// La pregunta de siempre: *¿esta prueba fallaría si la función no funcionara?*
//
// Lo que hay que comprobar aquí no es que la macro corra. Es que **la consola no
// concede permisos**. Si esa puerta se abriera, la pantalla de permisos entera
// dejaría de significar nada, y una prueba que solo mirara «la macro corrió»
// estaría verde justo en ese caso.
//
// Por eso el caso central es al revés: una macro que pide algo que no se le ha
// concedido **no corre**, y lo dice. Y el canario es que la misma macro, con el
// permiso concedido en el índice, sí corre: sin él, una comprobación que
// rechazara siempre —o un `run` roto— pasaría por «bien hecho».
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "Guardadas.h"
#include "Permisos.h"
#include "SinVentana.h"
#include "lemon/Indice.h"
#include "lemon/Ordenes.h"
#include "prueba.h"

using namespace lemon;

namespace {

Peticion correr(const QString& fuente) {
    Peticion p;
    p.nombre = QStringLiteral("macro");
    p.argumentos = {QStringLiteral("run")};
    p.opciones.insert(QStringLiteral("source"), fuente);
    return p;
}

}  // namespace

class PruebaSinVentana : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QVERIFY(m_dir.isValid());
        // Su propia carpeta de datos: esto no toca el indice de nadie.
        m_habia = qgetenv("LEMON_DATA_DIR");
        qputenv("LEMON_DATA_DIR", m_dir.path().toLocal8Bit());

        // Y su propio indice, que es de donde se leen los permisos concedidos.
        m_indice = QDir(m_dir.path()).filePath(QStringLiteral("lemon.db"));
    }

    void cleanupTestCase() {
        // **Se devuelve lo que habia**, no se quita.
        //
        // El corredor de pruebas le da a todo el proceso una carpeta de datos
        // temporal; quitarla dejaria a las clases siguientes escribiendo en la
        // instalacion de verdad. Y el orden en que corren las clases depende
        // del orden de enlazado, asi que "la mia va la ultima" no es una
        // garantia de nada.
        qputenv("LEMON_DATA_DIR", m_habia);
    }

    // Una macro que no pide nada corre sin preguntar nada.
    void unaMacroQueNoPideNadaCorre() {
        bool sePudo = false;
        const int codigo = macroSinVentana(correr(QStringLiteral("return 2+2")),
                                           /*enJson=*/false, &sePudo);
        QVERIFY(sePudo);
        QCOMPARE(codigo, int(salida::bien));
    }

    // **El caso que importa.** Pide leer, nadie se lo concedio: no corre.
    void sinConcederNoCorre() {
        const QString fuente =
            QStringLiteral("-- requires: read\nreturn lemon.search(\"*.pdf\")");
        bool sePudo = false;
        const int codigo = macroSinVentana(correr(fuente), false, &sePudo);
        QVERIFY(sePudo);
        QCOMPARE(codigo, int(salida::fallo));
    }

    // El canario: con el permiso concedido en el indice, la misma macro corre.
    //
    // Sin esto, una comprobacion que rechazara **siempre** dejaria verde la
    // prueba de arriba y nadie notaria que `run` no funciona.
    void concedidoEnLaPantallaSiCorre() {
        const QString fuente =
            QStringLiteral("-- requires: read\nreturn 7");

        Indice indice;
        QVERIFY(indice.abrir(m_indice));
        QVERIFY(indice.concederALaMacro(comoSeIdentifica(fuente),
                                        {QStringLiteral("read")}));
        indice.cerrar();

        bool sePudo = false;
        const int codigo = macroSinVentana(correr(fuente), false, &sePudo);
        QVERIFY(sePudo);
        QCOMPARE(codigo, int(salida::bien));
    }

    // Un permiso mal escrito no pasa por «no lo tiene», tampoco aqui.
    void unPermisoMalEscritoSeRechaza() {
        bool sePudo = false;
        const int codigo = macroSinVentana(
            correr(QStringLiteral("-- requires: mober\nreturn 1")), false, &sePudo);
        QVERIFY(sePudo);
        QCOMPARE(codigo, int(salida::malEscrito));
    }

    // `add` se trae un archivo, y `list` lo enseña. Las dos sin ventana.
    void traerseUnaMacroDeUnArchivoYListarla() {
        const QString ruta =
            QDir(m_dir.path()).filePath(QStringLiteral("saludar.lua"));
        QFile f(ruta);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("-- Saludar\nreturn \"hola\"\n");
        f.close();

        Peticion p;
        p.nombre = QStringLiteral("macro");
        p.argumentos = {QStringLiteral("add"), ruta};
        bool sePudo = false;
        QCOMPARE(macroSinVentana(p, false, &sePudo), int(salida::bien));
        QVERIFY(sePudo);

        // Y esta guardada de verdad, no solo dijo que si.
        const Macro m = Guardadas::porId(QStringLiteral("saludar"));
        QVERIFY(m.vale());
        QVERIFY(m.fuente.contains(QStringLiteral("hola")));

        Peticion l;
        l.nombre = QStringLiteral("macro");
        l.argumentos = {QStringLiteral("list")};
        QCOMPARE(macroSinVentana(l, false, &sePudo), int(salida::bien));
    }

    // Las canonicas en ingles, los alias en espanol, **y una sola tabla**.
    //
    // Dos tablas es donde una se queda corta y «ejecutar» funciona con Lemon
    // abierto y no sin él. Aqui se comprueba desde la puerta que no tiene
    // ventana, que es la que se olvidaria.
    void losAliasEnEspanolValenTambienSinVentana() {
        Peticion p;
        p.nombre = QStringLiteral("macro");
        p.argumentos = {QStringLiteral("ejecutar")};
        p.opciones.insert(QStringLiteral("source"), QStringLiteral("return 3"));
        bool sePudo = false;
        QCOMPARE(macroSinVentana(p, false, &sePudo), int(salida::bien));
        QVERIFY(sePudo);

        Peticion l;
        l.nombre = QStringLiteral("macro");
        l.argumentos = {QStringLiteral("lista")};
        QCOMPARE(macroSinVentana(l, false, &sePudo), int(salida::bien));

        // Y el canario: una palabra que no es alias de nada no se inventa.
        QCOMPARE(subordenDeMacro(QStringLiteral("ejecutar")), QStringLiteral("run"));
        QCOMPARE(subordenDeMacro(QStringLiteral("bailar")), QStringLiteral("bailar"));
    }

    // Lo que no se sabe hacer sin ventana se dice, no se finge.
    void loQueNoSeSabeHacerSeDice() {
        Peticion p;
        p.nombre = QStringLiteral("macro");
        p.argumentos = {QStringLiteral("star"), QStringLiteral("saludar")};
        bool sePudo = true;
        macroSinVentana(p, false, &sePudo);
        QVERIFY(!sePudo);
    }

private:
    QTemporaryDir m_dir;
    QByteArray m_habia;
    QString m_indice;
};

LEMON_PRUEBA(PruebaSinVentana);

#include "tst_sin_ventana.moc"
