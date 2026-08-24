// Que las fuentes de Lua sigan siendo las que se bajaron.
//
// Anotar la suma del tarball vale para el dia que se baja. Esto vale para todos
// los demas: `third_party/lua/sumas.txt` tiene la SHA-256 de cada archivo, y
// aqui se recalculan y se comparan. Si alguien toca una linea de codigo de
// terceros -o si un archivo se pierde por el camino- se dice con el nombre.
//
// El barrido de `tst_sin_internet.cpp` no mira `third_party`, y esta bien que
// no lo mire: Lua trae `io`, `os` y `require` en su propia fuente. Lo que
// comprueba que no se alcanzan es `PruebaMacro`, preguntandole al interprete
// montado. Esto comprueba lo otro: que la fuente es la que decimos que es.
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QtTest>

#include "prueba.h"

namespace {
QString carpetaDeLua() {
    return QDir(QString::fromUtf8(LEMON_FUENTES))
        .filePath(QStringLiteral("third_party/lua"));
}
}  // namespace

class PruebaLua : public QObject {
    Q_OBJECT

private slots:
    void lasFuentesSonLasQueSeBajaron();
    void noEstanElInterpreteDeConsolaNiElCompilador();
    void laLicenciaEstaAlLadoYNoEnterrada();
    void luaSeCompilaComoCpp();
};

void PruebaLua::lasFuentesSonLasQueSeBajaron() {
    const QDir donde(carpetaDeLua());
    QFile manifiesto(donde.filePath(QStringLiteral("sumas.txt")));
    QVERIFY2(manifiesto.open(QIODevice::ReadOnly | QIODevice::Text),
             "falta third_party/lua/sumas.txt");

    QStringList mal;
    int mirados = 0;
    QStringList anotados;

    while (!manifiesto.atEnd()) {
        const QString linea = QString::fromUtf8(manifiesto.readLine()).trimmed();
        if (linea.isEmpty()) continue;
        const int hueco = linea.indexOf(QLatin1Char(' '));
        QVERIFY2(hueco == 64, qPrintable(linea));
        const QString suma = linea.left(hueco);
        const QString nombre = linea.mid(hueco).trimmed();
        anotados.append(nombre);

        QFile f(donde.filePath(nombre));
        if (!f.open(QIODevice::ReadOnly)) {
            mal.append(QStringLiteral("%1: no esta").arg(nombre));
            continue;
        }
        const QString ahora = QString::fromLatin1(
            QCryptographicHash::hash(f.readAll(), QCryptographicHash::Sha256)
                .toHex());
        if (ahora != suma)
            mal.append(QStringLiteral("%1: cambio").arg(nombre));
        ++mirados;
    }

    QVERIFY2(mirados > 50, "el manifiesto se quedo corto");
    QVERIFY2(mal.isEmpty(), qPrintable(mal.join(QStringLiteral("\n"))));

    // Y al reves: ningun archivo sin anotar. Si no, se podria colar uno nuevo.
    QStringList sinAnotar;
    for (const QString& n : donde.entryList({QStringLiteral("*.c"),
                                             QStringLiteral("*.h"),
                                             QStringLiteral("*.hpp")},
                                            QDir::Files, QDir::Name))
        if (!anotados.contains(n)) sinAnotar.append(n);
    QVERIFY2(sinAnotar.isEmpty(),
             qPrintable(QStringLiteral("sin anotar en sumas.txt: %1")
                            .arg(sinAnotar.join(QStringLiteral(", ")))));
}

// Son el interprete de consola y el compilador: no hacen falta y traen `main`.
void PruebaLua::noEstanElInterpreteDeConsolaNiElCompilador() {
    const QDir donde(carpetaDeLua());
    QVERIFY(!QFile::exists(donde.filePath(QStringLiteral("lua.c"))));
    QVERIFY(!QFile::exists(donde.filePath(QStringLiteral("luac.c"))));
}

// Es donde se busca al preparar el paquete.
// Lua **tiene que** compilarse como C++, y esto lo deja clavado.
//
// Compilado como C, un error suyo sale con `longjmp` por encima de los marcos
// de C++ que tienen los verbos -QString, QByteArray, QJsonObject- y eso es
// comportamiento indefinido: se veia como una caida del proceso entero una de
// cada tres ejecuciones, sin nada que la explicara. Compilado como C++ el mismo
// error viaja como excepcion.
//
// La pregunta de siempre: *¿esta prueba fallaria si la cosa no funcionara?* Si
// alguien quita esa linea del CMake, la prueba se pone roja **antes** de que
// vuelva la caida intermitente, que es lo que hace falta: una caida de una de
// cada tres pasadas se echa a la mala suerte y se sigue.
//
// Y se comprueba tambien que **no se incluye `lua.hpp`**: envuelve las
// cabeceras en `extern "C"`, que con Lua como C++ pide los simbolos de otro
// nombre y ni siquiera enlaza.
void PruebaLua::luaSeCompilaComoCpp() {
    const QDir raiz(QString::fromUtf8(LEMON_FUENTES));

    QFile cmake(raiz.filePath(QStringLiteral("third_party/lua/CMakeLists.txt")));
    QVERIFY(cmake.open(QIODevice::ReadOnly));
    const QString texto = QString::fromUtf8(cmake.readAll());
    QVERIFY2(texto.contains(QStringLiteral("LANGUAGE CXX")),
             "Lua tiene que compilarse como C++: sin eso, un error suyo salta "
             "por encima de los destructores de los verbos");

    QFile interprete(raiz.filePath(QStringLiteral("macro/Interprete.cpp")));
    QVERIFY(interprete.open(QIODevice::ReadOnly));
    const QString fuente = QString::fromUtf8(interprete.readAll());
    QVERIFY2(!fuente.contains(QStringLiteral("#include \"lua.hpp\"")),
             "`lua.hpp` envuelve las cabeceras en extern \"C\"");
}

void PruebaLua::laLicenciaEstaAlLadoYNoEnterrada() {
    QFile f(QDir(carpetaDeLua()).filePath(QStringLiteral("LICENSE")));
    QVERIFY2(f.open(QIODevice::ReadOnly | QIODevice::Text), "falta el LICENSE");
    const QString texto = QString::fromUtf8(f.readAll());
    QVERIFY(texto.contains(QStringLiteral("Permission is hereby granted")));
    QVERIFY(texto.contains(QStringLiteral("Lua.org, PUC-Rio")));

    // Y la procedencia, con la suma del tarball.
    QFile p(QDir(carpetaDeLua()).filePath(QStringLiteral("PROCEDENCIA.md")));
    QVERIFY(p.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString procedencia = QString::fromUtf8(p.readAll());
    QVERIFY(procedencia.contains(QStringLiteral(
        "4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae")));
    QVERIFY(procedencia.contains(QStringLiteral("lua-5.4.8.tar.gz")));
}

LEMON_PRUEBA(PruebaLua);

#include "tst_lua_fuentes.moc"
