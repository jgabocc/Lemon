// Las pantallas del instalador, en los dos idiomas.
//
// ── por qué hace falta ──────────────────────────────────────────────────────
//
// El catálogo de Lemon no deja escribir un texto en un solo idioma: si falta
// uno, no compila. El instalador no tiene esa red. Su texto vive en propiedades
// de MSI —el valor por defecto en inglés, y la primera pantalla las reescribe
// en español— y añadir una cadena nueva son dos sitios que hay que tocar.
//
// Olvidarse del segundo no rompe nada: el instalador se construye igual, se
// abre igual, y quien elige español ve esa frase suelta en inglés en medio de
// todo lo demás. Es exactamente el fallo que ya tuvimos con «Nueva carpeta con
// Lemon», que estaba escrita a mano y nadie la cazó.
//
// Así que se cuenta: cada propiedad de texto tiene que tener su inglés de
// fábrica y su español puesto desde la pantalla del idioma. Ni una suelta.
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QtTest>

#include "prueba.h"

namespace {

QString elArchivo(const QString& cual) {
    return QDir(QString::fromUtf8(LEMON_FUENTES)).filePath(cual);
}

QString leer(const QString& cual) {
    QFile f(elArchivo(cual));
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QString::fromUtf8(f.readAll());
}

}  // namespace

class PruebaInstalador : public QObject {
    Q_OBJECT

private slots:
    void cadaTextoEstaEnLosDosIdiomas();
    void elInglesEsLoDeFabrica();
    void seEntraPorLaPantallaDelIdioma();
};

// **Cada texto, en los dos idiomas.**
void PruebaInstalador::cadaTextoEstaEnLosDosIdiomas() {
    const QString wxs = leer(QStringLiteral("installer/Interfaz.wxs"));
    QVERIFY2(!wxs.isEmpty(), "no se pudo leer installer/Interfaz.wxs");

    // Las propiedades de texto: las que empiezan por `L_` y las dos de la
    // pantalla final, que son de WiX pero las rellenamos nosotros.
    static const QRegularExpression declarada(
        QStringLiteral("<Property Id=\"(L_[A-Z_]+|WIXUI_EXITDIALOGOPTIONAL[A-Z]*)\""));
    QStringList todas;
    auto porDeclarar = declarada.globalMatch(wxs);
    while (porDeclarar.hasNext()) todas << porDeclarar.next().captured(1);
    QVERIFY2(todas.size() >= 10,
             qPrintable(QStringLiteral("solo %1 textos: algo no se está leyendo")
                            .arg(todas.size())));

    // Y lo que la pantalla del idioma reescribe, con su condición.
    static const QRegularExpression puesta(
        QStringLiteral("<Publish Property=\"([A-Z_]+)\" Value=\"(?:[^\"]*)\" "
                       "Condition=\"LEMON_IDIOMA = &quot;([a-z]{2})&quot;\""));
    QHash<QString, QSet<QString>> idiomasDe;
    auto porPuesta = puesta.globalMatch(wxs);
    while (porPuesta.hasNext()) {
        const auto m = porPuesta.next();
        idiomasDe[m.captured(1)].insert(m.captured(2));
    }

    QStringList sueltas;
    for (const QString& cual : todas) {
        const QSet<QString> tiene = idiomasDe.value(cual);
        if (!tiene.contains(QStringLiteral("es")) || !tiene.contains(QStringLiteral("en")))
            sueltas << QStringLiteral("%1 (%2)")
                           .arg(cual, QStringList(tiene.values()).join(QLatin1Char('+')));
    }
    QVERIFY2(sueltas.isEmpty(),
             qPrintable(QStringLiteral("textos sin los dos idiomas: %1")
                            .arg(sueltas.join(QStringLiteral(" · ")))));
}

// **Y el inglés es lo de fábrica**, no una de las dos opciones.
//
// Importa más de lo que parece: un paquete instalado en silencio —sin
// pantallas, que es como lo despliega una empresa— nunca pasa por la elección,
// así que se queda con lo declarado. Y lo declarado tiene que ser el inglés.
void PruebaInstalador::elInglesEsLoDeFabrica() {
    const QString wxs = leer(QStringLiteral("installer/Interfaz.wxs"));
    QVERIFY(!wxs.isEmpty());

    QVERIFY2(wxs.contains(QStringLiteral("<Property Id=\"LEMON_IDIOMA\" Value=\"en\" />")),
             "el idioma de fábrica no es el inglés");
    QVERIFY2(wxs.contains(QStringLiteral("<Property Id=\"L_SIGUIENTE\" Value=\"&amp;Next\" />")),
             "los botones de fábrica no están en inglés");

    // Y la construcción también: si el instalador se compilara en español, las
    // pantallas que vienen de WiX —el árbol de carpetas, el progreso— saldrían
    // en español debajo de las nuestras en inglés.
    const QString build = leer(QStringLiteral("build.ps1"));
    QVERIFY(!build.isEmpty());
    QVERIFY2(build.contains(QStringLiteral("[string]$Culture = 'en-US'")),
             "el instalador no se construye en inglés de fábrica");
}

// Lo primero que se ve es la elección del idioma, no la bienvenida.
void PruebaInstalador::seEntraPorLaPantallaDelIdioma() {
    const QString wxs = leer(QStringLiteral("installer/Interfaz.wxs"));
    QVERIFY(!wxs.isEmpty());
    QVERIFY2(wxs.contains(QStringLiteral("<Show Dialog=\"IdiomaDlg\"")),
             "no se entra por la pantalla del idioma");

    // Y desde ella se va a la bienvenida, que es la siguiente.
    QVERIFY(wxs.contains(QStringLiteral("<Publish Event=\"NewDialog\" Value=\"BienvenidaDlg\"")));

    // El juego de pantallas de WiX ya no se usa: si volviera, volvería con él
    // el texto fijado al compilar.
    const QString lemon = leer(QStringLiteral("installer/Lemon.wxs"));
    QVERIFY(!lemon.isEmpty());
    QVERIFY2(!lemon.contains(QStringLiteral("WixUI_InstallDir")),
             "volvió el juego de pantallas de WiX, que no se puede traducir");
    QVERIFY(lemon.contains(QStringLiteral("<UIRef Id=\"LemonUI\" />")));
}

LEMON_PRUEBA(PruebaInstalador);

#include "tst_instalador.moc"
