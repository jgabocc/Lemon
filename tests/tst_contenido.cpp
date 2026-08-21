// Buscar dentro de los archivos: que lo que dice un documento entre en el
// índice, que se encuentre por una frase suya, y que lo que no es texto —una
// imagen, un archivo enorme— se quede fuera sin dar guerra.
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "lemon/Buscador.h"
#include "lemon/Indice.h"
#include "lemon/LectorDeContenido.h"
#include "prueba.h"

using namespace lemon;

class PruebaContenido : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void soloEntraLoQueEsTexto();
    void loQueDiceElArchivoSeEncuentra();
    void lasImagenesYLosBinariosSeSaltan();
    void loDemasiadoGrandeNoSeLee();
    void seRespetaLaCodificacion();
    void noSeIndexaDosVecesLoMismo();
    void sePuedeParar();
    void elBuscadorLoEncuentraPorElContenido();
    void loQueCambioSeLeeDeNuevo();
    void loQueSeQuedaEnBlancoDejaDeEncontrarse();
    void loQueCreceDeMasSeOlvida();
    void elApunteSeCobraAunqueElArchivoYaNoEste();
    void loApuntadoVaAntesQueElRepaso();
    void releerUnoNoCuestaComoRepasarlosTodos();

private:
    // Crea un archivo de verdad y lo mete en el índice, como haría el escaneo.
    QString crear(const QString& nombre, const QByteArray& datos);

    QTemporaryDir m_dir;
    QString m_caso;
    int m_cual = 0;
    Indice m_indice;
    quint64 m_siguienteRef = 100;
};

void PruebaContenido::init() {
    QVERIFY(m_dir.isValid());
    // Carpeta y base nuevas por caso: compartirlas arrastraba los archivos del
    // caso anterior y falseaba las cuentas.
    m_caso = m_dir.filePath(QString::number(++m_cual));
    QVERIFY(QDir().mkpath(m_caso));
    QVERIFY(m_indice.abrir(QDir(m_caso).filePath(QStringLiteral("contenido.db"))));
}

void PruebaContenido::cleanup() { m_indice.cerrar(); }

QString PruebaContenido::crear(const QString& nombre, const QByteArray& datos) {
    const QString ruta = QDir::toNativeSeparators(QDir(m_caso).filePath(nombre));
    QFile f(ruta);
    if (!f.open(QIODevice::WriteOnly)) return {};
    f.write(datos);
    f.close();

    const int punto = nombre.lastIndexOf(QLatin1Char('.'));

    Entrada e;
    e.volumen = QStringLiteral("D:");
    e.ruta = ruta;
    e.nombre = nombre;
    e.tipo = TipoEntrada::Archivo;
    e.extension = punto > 0 ? nombre.mid(punto + 1).toLower() : QString();
    e.ref = ++m_siguienteRef;
    e.refPadre = 5;
    e.tamano = datos.size();
    if (!m_indice.anadirSuelta(e)) return {};
    return ruta;
}

void PruebaContenido::soloEntraLoQueEsTexto() {
    LectorDeContenido lector(m_indice);

    QVERIFY(lector.valeLaPena(QStringLiteral("D:\\notas.txt"), 100));
    QVERIFY(lector.valeLaPena(QStringLiteral("D:\\lista.md"), 100));
    QVERIFY(lector.valeLaPena(QStringLiteral("D:\\datos.csv"), 100));
    QVERIFY(lector.valeLaPena(QStringLiteral("D:\\a\\b\\main.cpp"), 100));

    // Un PDF o un documento de Word guardan el texto comprimido: haría falta
    // una biblioteca aparte, así que de esos se busca solo por el nombre.
    QVERIFY(!lector.valeLaPena(QStringLiteral("D:\\informe.pdf"), 100));
    QVERIFY(!lector.valeLaPena(QStringLiteral("D:\\carta.docx"), 100));
    QVERIFY(!lector.valeLaPena(QStringLiteral("D:\\foto.jpg"), 100));
    QVERIFY(!lector.valeLaPena(QStringLiteral("D:\\programa.exe"), 100));
    QVERIFY(!lector.valeLaPena(QStringLiteral("D:\\sin-extension"), 100));

    // Vacío no dice nada.
    QVERIFY(!lector.valeLaPena(QStringLiteral("D:\\notas.txt"), 0));
}

void PruebaContenido::loQueDiceElArchivoSeEncuentra() {
    const QString ruta =
        crear(QStringLiteral("reunion.txt"),
              "Acta de la reunion del martes.\n"
              "Se acordo cambiar el proveedor de embalajes antes de octubre.\n");
    QVERIFY(!ruta.isEmpty());

    LectorDeContenido lector(m_indice);
    const ProgresoContenido estado = lector.trabajar();
    QCOMPARE(estado.leidos, 1);
    QVERIFY(m_indice.tieneContenido(ruta));

    // Se encuentra por una palabra de dentro, que no está en el nombre.
    QCOMPARE(m_indice.buscarEnContenido(QStringLiteral("embalajes"), 10),
             QStringList({ruta}));
    QCOMPARE(m_indice.buscarEnContenido(QStringLiteral("proveedor"), 10),
             QStringList({ruta}));
    QVERIFY(m_indice.buscarEnContenido(QStringLiteral("bicicletas"), 10).isEmpty());
}

void PruebaContenido::lasImagenesYLosBinariosSeSaltan() {
    // Un .png no llega ni a mirarse, por extensión.
    QByteArray png("\x89PNG\r\n\x1a\n", 8);
    png.append(2000, '\x7f');
    QVERIFY(!crear(QStringLiteral("foto.png"), png).isEmpty());

    // Y un .txt que en realidad lleva bytes crudos tampoco entra: se mira lo
    // que hay dentro, no solo cómo se llama.
    QByteArray disfrazado;
    for (int i = 0; i < 2000; ++i) disfrazado.append(static_cast<char>(i % 256));
    const QString mentiroso = crear(QStringLiteral("disfrazado.txt"), disfrazado);
    QVERIFY(!mentiroso.isEmpty());

    LectorDeContenido lector(m_indice);
    const ProgresoContenido estado = lector.trabajar();
    QCOMPARE(estado.leidos, 0);
    QCOMPARE(estado.saltados, 1);  // el .png ni se llegó a considerar

    // No se puede encontrar por su contenido, porque no lo tiene…
    QVERIFY(m_indice.buscarEnContenido(QStringLiteral("disfrazado"), 10).isEmpty());
    // …pero queda anotado, para no volver a abrirlo en cada arranque.
    QVERIFY(m_indice.tieneContenido(mentiroso));
    const ProgresoContenido otra = lector.trabajar();
    QCOMPARE(otra.saltados, 0);
    QVERIFY(otra.terminado());
}

void PruebaContenido::loDemasiadoGrandeNoSeLee() {
    const QString grande =
        crear(QStringLiteral("registro.log"), QByteArray(300 * 1024, 'a'));
    QVERIFY(!grande.isEmpty());

    LectorDeContenido lector(m_indice);
    lector.establecerTamanoMaximo(64 * 1024);

    const ProgresoContenido estado = lector.trabajar();
    QCOMPARE(estado.leidos, 0);
    QVERIFY(!m_indice.tieneContenido(grande));

    // Con el límite de fábrica sí entra, y solo su principio.
    LectorDeContenido otro(m_indice);
    otro.establecerTrozoMaximo(1024);
    QCOMPARE(otro.trabajar().leidos, 1);
    QVERIFY(m_indice.tieneContenido(grande));
}

void PruebaContenido::seRespetaLaCodificacion() {
    // Con marca al principio y en UTF-16, que es lo que deja el Bloc de notas
    // de Windows al guardar como Unicode.
    QByteArray utf16("\xFF\xFE", 2);
    const QString frase = QString::fromUtf8("cumpleaños del pequeño Íñigo");
    const QChar* datos = frase.constData();
    for (int i = 0; i < frase.size(); ++i) {
        utf16.append(static_cast<char>(datos[i].unicode() & 0xFF));
        utf16.append(static_cast<char>(datos[i].unicode() >> 8));
    }
    const QString ruta = crear(QStringLiteral("unicode.txt"), utf16);
    QVERIFY(!ruta.isEmpty());

    // Y otro en UTF-8 con marca, que es lo que dejan casi todos los editores.
    QByteArray utf8("\xEF\xBB\xBF", 3);
    utf8.append(QString::fromUtf8("presupuesto de diseño").toUtf8());
    const QString otro = crear(QStringLiteral("conmarca.txt"), utf8);
    QVERIFY(!otro.isEmpty());

    LectorDeContenido lector(m_indice);
    QCOMPARE(lector.trabajar().leidos, 2);

    QCOMPARE(m_indice.buscarEnContenido(QString::fromUtf8("cumpleaños"), 10),
             QStringList({ruta}));
    QCOMPARE(m_indice.buscarEnContenido(QString::fromUtf8("diseño"), 10),
             QStringList({otro}));
}

void PruebaContenido::noSeIndexaDosVecesLoMismo() {
    const QString ruta = crear(QStringLiteral("nota.txt"), "melocotones en almibar");
    QVERIFY(!ruta.isEmpty());

    LectorDeContenido lector(m_indice);
    QCOMPARE(lector.trabajar().leidos, 1);

    // La segunda vuelta no tiene nada que hacer: ya está dentro.
    const ProgresoContenido otra = lector.trabajar();
    QCOMPARE(otra.leidos, 0);
    QCOMPARE(otra.saltados, 0);
    QVERIFY(otra.terminado());

    // Y sigue apareciendo una sola vez.
    QCOMPARE(m_indice.buscarEnContenido(QStringLiteral("melocotones"), 10).size(), 1);

    // Si el archivo cambia, se relee y manda lo nuevo.
    QFile f(ruta);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write("ahora habla de manzanas");
    f.close();

    QVERIFY(lector.leerUno(ruta));
    QVERIFY(m_indice.buscarEnContenido(QStringLiteral("melocotones"), 10).isEmpty());
    QCOMPARE(m_indice.buscarEnContenido(QStringLiteral("manzanas"), 10),
             QStringList({ruta}));
}

void PruebaContenido::sePuedeParar() {
    for (int i = 0; i < 40; ++i)
        QVERIFY(!crear(QStringLiteral("nota-%1.txt").arg(i),
                       QByteArray("contenido de prueba numero ")
                           + QByteArray::number(i))
                     .isEmpty());

    LectorDeContenido lector(m_indice);
    lector.cancelar();

    const ProgresoContenido estado = lector.trabajar();
    QCOMPARE(estado.leidos, 0);

    // Y al reanudar sigue donde lo dejó, sin perder nada.
    lector.reanudar();
    QCOMPARE(lector.trabajar().leidos, 40);
}

void PruebaContenido::elBuscadorLoEncuentraPorElContenido() {
    // El archivo se llama de una forma y habla de otra cosa: solo se puede
    // encontrar por lo que dice.
    const QString ruta = crear(QStringLiteral("xyz-9931.txt"),
                               "instrucciones para montar la estanteria");
    QVERIFY(!ruta.isEmpty());

    LectorDeContenido lector(m_indice);
    QCOMPARE(lector.trabajar().leidos, 1);

    Buscador buscador(m_indice);
    buscador.recargar();

    Consulta c;
    c.texto = QStringLiteral("estanteria");
    c.contenido = true;
    const Resultados con = buscador.buscar(c);

    bool esta = false;
    for (const Grupo& g : con.grupos)
        for (const Resultado& r : g.filas)
            if (r.entrada.ruta == ruta) {
                esta = true;
                QCOMPARE(r.como, Coincidencia::EnElContenido);
            }
    QVERIFY2(esta, "no se encontro el archivo por lo que dice dentro");

    // Y con la opción apagada no aparece: solo manda el nombre.
    c.contenido = false;
    const Resultados sin = buscador.buscar(c);
    for (const Grupo& g : sin.grupos)
        for (const Resultado& r : g.filas)
            QVERIFY(r.entrada.ruta != ruta);
}

// Lo que de verdad arregla la deuda: un archivo que ya estaba leido y que
// despues se edita deja de encontrarse por lo que decia y pasa a encontrarse
// por lo que dice.
void PruebaContenido::loQueCambioSeLeeDeNuevo() {
    const QString ruta = crear(QStringLiteral("acta.txt"), "reunion sobre el presupuesto");
    QVERIFY(!ruta.isEmpty());

    LectorDeContenido lector(m_indice);
    QCOMPARE(lector.trabajar().leidos, 1);
    QCOMPARE(m_indice.buscarEnContenido(QStringLiteral("presupuesto"), 10).size(), 1);

    // Se edita por fuera, como haria cualquiera con su editor.
    QFile f(ruta);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write("reunion sobre la mudanza");
    f.close();

    // Sin el apunte, el indice se queda con lo de antes para siempre.
    QVERIFY(m_indice.apuntarParaReleer(ruta));
    const ProgresoContenido r = lector.releerLoQueCambio();
    QCOMPARE(r.leidos, 1);

    QVERIFY(m_indice.buscarEnContenido(QStringLiteral("presupuesto"), 10).isEmpty());
    QCOMPARE(m_indice.buscarEnContenido(QStringLiteral("mudanza"), 10).size(), 1);
    // Y una sola vez: releer no puede dejar el archivo dos veces.
    QCOMPARE(m_indice.archivosConContenido(), 1);
    QCOMPARE(m_indice.cuantoFaltaPorReleer(), 0);
}

// Vaciar un archivo tambien es un cambio. Si solo se mete lo nuevo y lo nuevo
// esta en blanco, lo viejo se queda dentro y se sigue encontrando.
void PruebaContenido::loQueSeQuedaEnBlancoDejaDeEncontrarse() {
    const QString ruta = crear(QStringLiteral("nota.txt"), "clave del router");
    LectorDeContenido lector(m_indice);
    QCOMPARE(lector.trabajar().leidos, 1);

    QFile f(ruta);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.close();

    QVERIFY(m_indice.apuntarParaReleer(ruta));
    lector.releerLoQueCambio();
    QVERIFY(m_indice.buscarEnContenido(QStringLiteral("router"), 10).isEmpty());
}

// Un archivo de notas que se convierte en un registro de diez gigas deja de
// valer la pena. Lo que se guardo de el cuando era pequeno ya no describe nada.
void PruebaContenido::loQueCreceDeMasSeOlvida() {
    const QString ruta = crear(QStringLiteral("registro.txt"), "arranque correcto");
    LectorDeContenido lector(m_indice);
    lector.establecerTamanoMaximo(1024);
    QCOMPARE(lector.trabajar().leidos, 1);
    QCOMPARE(m_indice.buscarEnContenido(QStringLiteral("arranque"), 10).size(), 1);

    QFile f(ruta);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(QByteArray(4096, 'x'));
    f.close();

    QVERIFY(m_indice.apuntarParaReleer(ruta));
    lector.releerLoQueCambio();
    QVERIFY(m_indice.buscarEnContenido(QStringLiteral("arranque"), 10).isEmpty());
    QCOMPARE(m_indice.archivosConContenido(), 0);
}

// El apunte se cobra pase lo que pase. Dejarlo puesto porque el archivo ya no
// esta lo haria reintentar en cada vuelta, para siempre.
void PruebaContenido::elApunteSeCobraAunqueElArchivoYaNoEste() {
    const QString ruta = crear(QStringLiteral("borrado.txt"), "algo que decia");
    LectorDeContenido lector(m_indice);
    QCOMPARE(lector.trabajar().leidos, 1);

    QVERIFY(QFile::remove(ruta));
    QVERIFY(m_indice.apuntarParaReleer(ruta));

    const ProgresoContenido r = lector.releerLoQueCambio();
    QCOMPARE(r.leidos, 0);
    QCOMPARE(r.saltados, 1);
    QCOMPARE(m_indice.cuantoFaltaPorReleer(), 0);
    // Y su texto se fue con el.
    QVERIFY(m_indice.buscarEnContenido(QStringLiteral("decia"), 10).isEmpty());
}

// El repaso general puede tardar un cuarto de hora. Lo que el usuario acaba de
// tocar no puede esperar a que termine.
void PruebaContenido::loApuntadoVaAntesQueElRepaso() {
    const QString viejo = crear(QStringLiteral("viejo.txt"), "primera version");
    LectorDeContenido lector(m_indice);
    QCOMPARE(lector.trabajar().leidos, 1);

    QFile f(viejo);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write("segunda version");
    f.close();
    QVERIFY(m_indice.apuntarParaReleer(viejo));

    // Y ademas hay uno nuevo que nadie ha leido todavia.
    crear(QStringLiteral("nuevo.txt"), "recien llegado");

    const ProgresoContenido r = lector.trabajar();
    QCOMPARE(r.leidos, 2);  // el releido y el nuevo
    QCOMPARE(r.pendientes, 0);
    QCOMPARE(m_indice.buscarEnContenido(QStringLiteral("segunda"), 10).size(), 1);
    QCOMPARE(m_indice.buscarEnContenido(QStringLiteral("llegado"), 10).size(), 1);
    QVERIFY(m_indice.buscarEnContenido(QStringLiteral("primera"), 10).isEmpty());
}

// Por que hay una cola y no se repasa todo cada vez.
//
// El repaso general tiene que mirar el indice entero para saber que archivos le
// faltan por leer. Lo que cuesta no depende de cuantos cambiaron, sino de
// cuantos hay: en un equipo de verdad son cientos de miles. Releer lo apuntado
// cuesta lo que cuesten los archivos que cambiaron, y nada mas.
void PruebaContenido::releerUnoNoCuestaComoRepasarlosTodos() {
    constexpr int kEnElIndice = 100000;

    const QString ruta = crear(QStringLiteral("nota.txt"), "apunte de siempre");
    QVERIFY(!ruta.isEmpty());
    LectorDeContenido lector(m_indice);
    lector.establecerTandaYDescanso(500, 0);
    QCOMPARE(lector.trabajar().leidos, 1);

    // Y un indice del tamano de uno de verdad. No hacen falta archivos: lo que
    // el repaso recorre son las filas.
    QVERIFY(m_indice.comenzarTransaccion());
    for (int n = 0; n < kEnElIndice; ++n) {
        const QString suya = QStringLiteral("E:\\archivo-%1.txt").arg(n);
        Entrada e;
        e.volumen = QStringLiteral("E:");
        e.ruta = suya;
        e.nombre = QStringLiteral("archivo-%1.txt").arg(n);
        e.tipo = TipoEntrada::Archivo;
        e.extension = QStringLiteral("txt");
        e.ref = ++m_siguienteRef;
        e.refPadre = 5;
        e.tamano = 100;
        m_indice.anadirSuelta(e);
        // Ya leidos: asi el repaso los mira y los descarta, que es lo que hace
        // en un equipo que lleva un rato encendido.
        m_indice.anadirContenido(suya, QStringLiteral("relleno"));
    }
    QVERIFY(m_indice.confirmarTransaccion());

    // Uno cambia.
    QFile f(ruta);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write("apunte cambiado a mano");
    f.close();

    QVERIFY(m_indice.apuntarParaReleer(ruta));
    QElapsedTimer reloj;
    reloj.start();
    QCOMPARE(lector.releerLoQueCambio().leidos, 1);
    const qint64 msCola = reloj.elapsed();
    QCOMPARE(m_indice.buscarEnContenido(QStringLiteral("mano"), 10).size(), 1);

    // Y lo que costaria enterarse repasandolo todo.
    QVERIFY(m_indice.apuntarParaReleer(ruta));
    reloj.restart();
    lector.trabajar();
    const qint64 msRepaso = reloj.elapsed();

    qInfo("con %d archivos en el indice: releer el apuntado %lld ms, "
          "repasarlo todo %lld ms",
          kEnElIndice, msCola, msRepaso);
    QVERIFY2(msCola < msRepaso, "la cola tendria que ser mas barata que el repaso");
}

LEMON_PRUEBA(PruebaContenido);

#include "tst_contenido.moc"
