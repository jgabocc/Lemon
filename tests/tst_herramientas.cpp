// El catálogo de herramientas que Lemon sabe instalar.
//
// Lo que más importa aquí es que la palabra que las pide no le quite
// resultados a nadie: quien busca un archivo suyo que se llame "instalador"
// tiene que encontrarlo, no una lista de programas.
#include <QtTest>

#include "lemon/Herramientas.h"
#include "prueba.h"

using namespace lemon;

class PruebaHerramientas : public QObject {
    Q_OBJECT

private slots:
    void laPalabraNoLeQuitaResultadosANadie();
    void sinNadaDetrasSalenTodas();
    void seBuscanPorNombreYSinAcentos();
    void cadaUnaEstaCompletaYNoSeRepite();
    void estanLasQueUnDesarrolladorEspera();
};

// "instalar" a secas las pide; "instalador" es una palabra como cualquier otra
// y tiene que seguir buscando archivos.
void PruebaHerramientas::laPalabraNoLeQuitaResultadosANadie() {
    QString resto;
    QVERIFY(pideInstalar(QStringLiteral("instalar"), &resto));
    QVERIFY(resto.isEmpty());

    QVERIFY(pideInstalar(QStringLiteral("instalar git"), &resto));
    QCOMPARE(resto, QStringLiteral("git"));

    // Con mayúsculas, igual.
    QVERIFY(pideInstalar(QStringLiteral("INSTALAR docker"), &resto));
    QCOMPARE(resto, QStringLiteral("docker"));

    // Y esto no.
    QVERIFY(!pideInstalar(QStringLiteral("instalador")));
    QVERIFY(!pideInstalar(QStringLiteral("instalaciones de red")));
    QVERIFY(!pideInstalar(QStringLiteral("mi instalar")));
    QVERIFY(!pideInstalar(QStringLiteral("presupuesto")));
    QVERIFY(!pideInstalar(QString()));
}

void PruebaHerramientas::sinNadaDetrasSalenTodas() {
    QCOMPARE(buscarHerramientas(QString()).size(), herramientas().size());
    QCOMPARE(buscarHerramientas(QString(), 5).size(), 5);
}

void PruebaHerramientas::seBuscanPorNombreYSinAcentos() {
    const QList<Herramienta> git = buscarHerramientas(QStringLiteral("git"));
    QVERIFY(!git.isEmpty());
    for (const Herramienta& h : git)
        QVERIFY2(h.nombre.contains(QStringLiteral("Git"), Qt::CaseInsensitive)
                     || h.id.contains(QStringLiteral("Git"), Qt::CaseInsensitive),
                 qPrintable(h.nombre));

    // Por el grupo también, y sin que importe el acento.
    QVERIFY(!buscarHerramientas(QStringLiteral("bases de datos")).isEmpty());
    QCOMPARE(buscarHerramientas(QString::fromUtf8("éditores")).size(),
             buscarHerramientas(QStringLiteral("editores")).size());

    QVERIFY(buscarHerramientas(QStringLiteral("no existe tal cosa")).isEmpty());
}

// Una herramienta a la que le falte algo, o repetida, es una entrada rota en
// la lista: o no se lee, o instala lo que no es.
void PruebaHerramientas::cadaUnaEstaCompletaYNoSeRepite() {
    QSet<QString> ids;
    for (const Herramienta& h : herramientas()) {
        QVERIFY2(!h.id.isEmpty(), qPrintable(h.nombre));
        QVERIFY2(!h.nombre.isEmpty(), qPrintable(h.id));
        QVERIFY2(!h.que.isEmpty(), qPrintable(h.id));
        QVERIFY2(!h.grupo.isEmpty(), qPrintable(h.id));
        // El identificador lleva siempre un punto: "Editor.Nombre".
        QVERIFY2(h.id.contains(QLatin1Char('.')), qPrintable(h.id));
        QVERIFY2(!ids.contains(h.id), qPrintable(h.id));
        ids.insert(h.id);
    }
    QVERIFY(herramientas().size() >= 30);
}

void PruebaHerramientas::estanLasQueUnDesarrolladorEspera() {
    QSet<QString> ids;
    for (const Herramienta& h : herramientas()) ids.insert(h.id);

    for (const QString& imprescindible :
         {QStringLiteral("Git.Git"), QStringLiteral("Microsoft.VisualStudioCode"),
          QStringLiteral("Docker.DockerDesktop"), QStringLiteral("OpenJS.NodeJS.LTS"),
          QStringLiteral("Python.Python.3.13"),
          QStringLiteral("Microsoft.WindowsTerminal")})
        QVERIFY2(ids.contains(imprescindible), qPrintable(imprescindible));
}

LEMON_PRUEBA(PruebaHerramientas);

#include "tst_herramientas.moc"
