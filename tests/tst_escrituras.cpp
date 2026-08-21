// Buscar en lenguas que no son la nuestra.
//
// Ignorar mayúsculas y acentos ya funcionaba para español e inglés. Fuera de
// ahí hay tres cosas que rompen, y ninguna se ve leyendo el código:
//
//   1. **Turco.** Bajar a minúsculas con la regla del país convierte «I» en
//      «ı», no en «i». La misma búsqueda daría un resultado en Estambul y otro
//      en Madrid.
//   2. **Alemán.** «Straße» y «Strasse» son la misma calle y las dos se
//      escriben. El plegado simple de Unicode no las junta.
//   3. **Chino, japonés y coreano.** No hay espacios, así que uno de los cuatro
//      niveles del orden de resultados no puede aplicarse ahí. Está decidido a
//      propósito y se comprueba abajo.
//
// Y de paso, que griego, ruso, japonés y árabe entren y salgan enteros.
#include <QDir>
#include <QFile>
#include <QtTest>

#include "lemon/Buscador.h"
#include "lemon/Entrada.h"
#include "lemon/Indice.h"
#include "lemon/Textos.h"
#include "prueba.h"

using namespace lemon;

namespace {

// Un nombre suelto en el índice, para poder buscarlo.
bool meter(Indice& i, const QString& nombre, quint64 ref) {
    Entrada e;
    e.volumen = QStringLiteral("D:");
    e.ruta = QStringLiteral("D:\\cosas\\") + nombre;
    e.nombre = nombre;
    e.tipo = TipoEntrada::Archivo;
    const int punto = nombre.lastIndexOf(QLatin1Char('.'));
    e.extension = punto > 0 ? nombre.mid(punto + 1).toLower() : QString();
    e.ref = ref;
    e.refPadre = 5;
    e.tamano = 100;
    return i.anadirSuelta(e);
}

}  // namespace

class PruebaEscrituras : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void laIsinPuntoTurcaNoDependeDelPaisDelEquipo();
    void enAlemanEsseYSsSonLoMismo();
    void lasLigadurasCuentanComoSusLetras();
    void laSigmaFinalGriegaCuentaComoSigma();
    void griegoRusoJaponesYArabeEntranYSalenEnteros();
    void enChinoJaponesYCoreanoNoHayNivelPorPalabra();
    void elCambioDeEscrituraSiEmpiezaPalabra();
    void loDeDerechaAIzquierdaNoSePartePorLaMitad();
    void laAlineacionNoEstaFijadaALaIzquierda();

private:
    Indice m_indice;
    Buscador* m_buscador = nullptr;
    Resultados buscar(const QString& texto);
};

void PruebaEscrituras::init() {
    QVERIFY(m_indice.abrir(QStringLiteral(":memory:")));
    m_buscador = new Buscador(m_indice);
}

void PruebaEscrituras::cleanup() {
    delete m_buscador;
    m_buscador = nullptr;
    m_indice.cerrar();
}

Resultados PruebaEscrituras::buscar(const QString& texto) {
    m_buscador->recargar();
    Consulta c;
    c.texto = texto;
    return m_buscador->buscar(c);
}

// El caso que da nombre al problema: en turco, «I» minúscula es «ı», no «i».
//
// Si se usara la regla del país, en un equipo turco «Istanbul» y «istanbul»
// dejarían de ser lo mismo, y en el de al lado seguirían siéndolo. Aquí se pide
// lo contrario: que salga igual en todas partes.
void PruebaEscrituras::laIsinPuntoTurcaNoDependeDelPaisDelEquipo() {
    QCOMPARE(plegar(QStringLiteral("Istanbul")), plegar(QStringLiteral("istanbul")));
    QCOMPARE(plegar(QStringLiteral("ISTANBUL")), plegar(QStringLiteral("istanbul")));

    // La I con punto y la i sin punto se pliegan las dos a «i», por lo mismo
    // que la ñ se pliega a n: se busca deprisa y con el teclado que haya.
    QCOMPARE(plegar(QString::fromUtf8("İstanbul")), QStringLiteral("istanbul"));
    QCOMPARE(plegar(QString::fromUtf8("Işık")), QStringLiteral("isik"));

    quint64 ref = 100;
    QVERIFY(meter(m_indice, QString::fromUtf8("Işık raporu.txt"), ref++));
    QVERIFY(meter(m_indice, QString::fromUtf8("İstanbul planı.txt"), ref++));

    QVERIFY(buscar(QStringLiteral("isik")).total() > 0);
    QVERIFY(buscar(QStringLiteral("istanbul")).total() > 0);
    QVERIFY(buscar(QStringLiteral("ISTANBUL")).total() > 0);
}

// «Straße» y «Strasse» son la misma calle. El plegado simple de Unicode deja la
// ß como ß, así que hay que abrirla a mano.
void PruebaEscrituras::enAlemanEsseYSsSonLoMismo() {
    QCOMPARE(plegar(QString::fromUtf8("Straße")), QStringLiteral("strasse"));
    QCOMPARE(plegar(QString::fromUtf8("STRASSE")), QStringLiteral("strasse"));
    // La ß mayúscula, que existe desde 2017 y sale en carteles.
    QCOMPARE(plegar(QString::fromUtf8("STRAẞE")), QStringLiteral("strasse"));

    quint64 ref = 200;
    QVERIFY(meter(m_indice, QString::fromUtf8("Hauptstraße 4.pdf"), ref++));

    QVERIFY2(buscar(QStringLiteral("hauptstrasse")).total() > 0,
             "escrito con ss no encontro el archivo con ss-tset");
    QVERIFY(buscar(QString::fromUtf8("hauptstraße")).total() > 0);
}

// Algunos programas guardan «ﬁ» como una sola letra al escribir un nombre.
// Nadie la teclea.
void PruebaEscrituras::lasLigadurasCuentanComoSusLetras() {
    QCOMPARE(plegar(QString::fromUtf8("oﬁcina")), QStringLiteral("oficina"));
    QCOMPARE(plegar(QString::fromUtf8("aﬀer")), QStringLiteral("affer"));

    quint64 ref = 300;
    QVERIFY(meter(m_indice, QString::fromUtf8("oﬁcina central.docx"), ref++));
    QVERIFY(buscar(QStringLiteral("oficina")).total() > 0);
}

// En griego, la sigma del final de palabra se escribe distinta. Es la misma
// letra.
void PruebaEscrituras::laSigmaFinalGriegaCuentaComoSigma() {
    QCOMPARE(plegar(QString::fromUtf8("Οδυσσεύς")),
             plegar(QString::fromUtf8("ΟΔΥΣΣΕΥΣ")));
}

// Que no se pierda nada por el camino: entra, se guarda, se encuentra y sale
// tal cual entró.
void PruebaEscrituras::griegoRusoJaponesYArabeEntranYSalenEnteros() {
    const QStringList nombres = {
        QString::fromUtf8("Πρόγραμμα εργασίας.pdf"),   // griego
        QString::fromUtf8("Отчёт за январь.docx"),      // ruso
        QString::fromUtf8("会議の議事録.txt"),            // japonés
        QString::fromUtf8("تقرير المشروع.pdf"),          // árabe
        QString::fromUtf8("프로젝트 계획.hwp"),           // coreano
    };
    quint64 ref = 400;
    for (const QString& n : nombres) QVERIFY(meter(m_indice, n, ref++));

    const QList<QPair<QString, QString>> pruebas = {
        {QString::fromUtf8("εργασίας"), nombres.at(0)},
        {QString::fromUtf8("ΕΡΓΑΣΊΑΣ"), nombres.at(0)},   // en mayúsculas
        {QString::fromUtf8("отчёт"), nombres.at(1)},
        {QString::fromUtf8("Отчет"), nombres.at(1)},      // sin la diéresis
        {QString::fromUtf8("議事録"), nombres.at(2)},
        {QString::fromUtf8("المشروع"), nombres.at(3)},
        {QString::fromUtf8("계획"), nombres.at(4)},
    };

    for (const auto& p : pruebas) {
        const Resultados r = buscar(p.first);
        bool esta = false;
        for (const Grupo& g : r.grupos)
            for (const Resultado& res : g.filas)
                if (res.entrada.nombre == p.second) esta = true;
        QVERIFY2(esta, qPrintable(QStringLiteral("buscando «%1» no salio «%2»")
                                      .arg(p.first, p.second)));
    }
}

// La decisión que la fase 0 pide tomar a propósito, escrita como prueba.
//
// No se segmenta. En una escritura sin espacios, una coincidencia en mitad del
// nombre cuenta como «en cualquier parte», no como «por palabra». Segmentar de
// verdad costaría traerse un diccionario entero para mejorar un nivel de
// desempate de cuatro.
void PruebaEscrituras::enChinoJaponesYCoreanoNoHayNivelPorPalabra() {
    quint64 ref = 500;
    QVERIFY(meter(m_indice, QString::fromUtf8("会議の議事録.txt"), ref++));

    const Resultados r = buscar(QString::fromUtf8("議事録"));
    QVERIFY(r.total() > 0);

    Coincidencia como = Coincidencia::Ninguna;
    for (const Grupo& g : r.grupos)
        for (const Resultado& res : g.filas) como = res.como;

    // Está en medio del nombre y no hay separador delante: es «en cualquier
    // parte». Los otros tres niveles sí funcionan igual que en cualquier idioma.
    QVERIFY(como == Coincidencia::EnElNombre);

    const Resultados alPrincipio = buscar(QString::fromUtf8("会議"));
    for (const Grupo& g : alPrincipio.grupos)
        for (const Resultado& res : g.filas)
            QVERIFY(res.como == Coincidencia::PorElPrincipio);
}

// Lo que sí se hace, porque no cuesta nada: un nombre mezclado sí tiene
// fronteras, y se ven.
void PruebaEscrituras::elCambioDeEscrituraSiEmpiezaPalabra() {
    quint64 ref = 600;
    QVERIFY(meter(m_indice, QString::fromUtf8("設定setup.exe"), ref++));

    const Resultados r = buscar(QStringLiteral("setup"));
    QVERIFY(r.total() > 0);
    for (const Grupo& g : r.grupos)
        for (const Resultado& res : g.filas)
            QVERIFY2(res.como == Coincidencia::PorPalabra,
                     "el cambio de escritura tendria que contar como frontera");
}

// De derecha a izquierda: no hace falta la ventana en espejo todavía, pero
// cortar un texto contando posiciones parte las letras por la mitad.
void PruebaEscrituras::loDeDerechaAIzquierdaNoSePartePorLaMitad() {
    const QString arabe = QString::fromUtf8("تقرير المشروع السنوي الكامل");
    const QString corto = Formato::recortar(arabe, 10);

    QVERIFY(corto.size() < arabe.size());
    // Ni un trozo de letra suelto ni el signo de sustitución.
    QVERIFY(!corto.contains(QChar(0xFFFD)));
    for (int i = 0; i < corto.size(); ++i)
        QVERIFY(!corto.at(i).isSurrogate() || i + 1 < corto.size());

    // Y el hebreo, que además lleva marcas de vocal aparte.
    const QString hebreo = QString::fromUtf8("דוח שנתי מלא");
    QCOMPARE(Formato::recortar(hebreo, 100), hebreo);
}

// `AlignLeading` vale exactamente lo mismo que `AlignLeft` mientras se escriba
// de izquierda a derecha, y se da la vuelta sola cuando no.
//
// No cuesta nada usarla, y no usarla significa repasar treinta sitios el día
// que la ventana tenga que mirar al otro lado. Aquí se comprueba que nadie
// vuelva a fijarla a mano.
void PruebaEscrituras::laAlineacionNoEstaFijadaALaIzquierda() {
    const QDir carpeta(QDir(QString::fromUtf8(LEMON_FUENTES))
                           .filePath(QStringLiteral("app/src")));
    QStringList sueltas;

    for (const QFileInfo& info :
         carpeta.entryInfoList({QStringLiteral("*.cpp")}, QDir::Files, QDir::Name)) {
        QFile f(info.absoluteFilePath());
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QStringList lineas =
            QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
        for (int n = 0; n < lineas.size(); ++n) {
            const QString l = lineas.at(n);
            if (l.trimmed().startsWith(QLatin1String("//"))) continue;
            if (l.contains(QLatin1String("Qt::AlignLeft"))
                || l.contains(QLatin1String("Qt::AlignRight")))
                sueltas.append(QStringLiteral("  %1:%2").arg(info.fileName()).arg(n + 1));
        }
    }

    if (sueltas.isEmpty()) return;
    QFAIL(qPrintable(
        QStringLiteral("\nAlineación fijada a mano en:\n%1\n"
                       "Se usan Qt::AlignLeading y Qt::AlignTrailing, que valen lo\n"
                       "mismo hoy y se dan la vuelta solas en árabe o hebreo.\n")
            .arg(sueltas.join(QLatin1Char('\n')))));
}

LEMON_PRUEBA(PruebaEscrituras);

#include "tst_escrituras.moc"
