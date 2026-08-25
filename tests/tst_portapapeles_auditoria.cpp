// La auditoría del portapapeles: lo que impide, lo que apunta, y **lo que
// nunca**.
//
// La pregunta de siempre: *¿esta prueba fallaría si la función no funcionara?*
//
// Aquí hay dos cosas que comprobar y una de ellas no se ve:
//
//   1. Que **impide**. El énfasis es ese: la auditoría es forense y llega tarde;
//      Lemon está en el camino y puede evitar que algo entre a la cola.
//   2. Que **el registro nunca lleva lo copiado**. Ni una muestra, ni los
//      primeros caracteres. Se comprueba copiando un texto único y buscándolo
//      en todo el directorio de datos.
//
// Y una que se olvida y es la que más importa: **lo marcado como reservado no
// genera ni línea de auditoría**. Quien marca algo como reservado está diciendo
// «esto no existe para nadie»; apuntar que existió sería contestarle que sí.
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QTimer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QApplication>
#include <QClipboard>
#include <QGuiApplication>
#include <QtTest>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#include "lemon/Portapapeles.h"
#include "VigilanteDelPortapapeles.h"
#include "lemon/Credenciales.h"
#include "lemon/PeticionesGuardadas.h"
#include "lemon/PatronesReservados.h"
#include "lemon/RegistroDeAcciones.h"
#include "prueba.h"

using namespace lemon;

namespace {

PatronesReservados conLosDeSerie() {
    PatronesReservados p;
    p.establecerPatrones(PatronesReservados::losDeSerie());
    p.establecerEncendido(true);
    return p;
}

}  // namespace

class PruebaAuditoriaPortapapeles : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        m_antes = qgetenv("LEMON_DATA_DIR");
        QVERIFY(m_dir.isValid());
        qputenv("LEMON_DATA_DIR", m_dir.path().toLocal8Bit());
    }

    void cleanupTestCase() {
        RegistroDeAcciones::elDelProceso().establecerEncendido(false);
        // **Y el portapapeles se deja como estaba.**
        //
        // Es del equipo, no de esta prueba: dejar algo puesto se lo encuentra la
        // clase siguiente y falla por una razon que no tiene nada que ver. Lo
        // cazo `PruebaPortapapeles`, que contaba una copia de mas.
        if (QClipboard* c = QApplication::clipboard()) c->clear();
        qputenv("LEMON_DATA_DIR", m_antes);
    }

    void init() { QDir(RegistroDeAcciones::carpeta()).removeRecursively(); }

    // ── los patrones ────────────────────────────────────────────────────────

    // De fábrica no hay nada encendido. Quien lo encienda sabe lo que enciende.
    void apagadoNoReconoceNada() {
        PatronesReservados p;
        p.establecerPatrones(PatronesReservados::losDeSerie());
        QVERIFY(p.queReconoce(QStringLiteral("4539578763621486")).isEmpty());
    }

    // **Luhn decide.** Un número de dieciséis cifras que no cumple el dígito de
    // control **no es una tarjeta**, y marcarlo enseñaría a la gente a no hacer
    // caso de los avisos en una semana.
    void unNumeroQueNoCumpleLuhnNoEsUnaTarjeta() {
        const PatronesReservados p = conLosDeSerie();

        // Este cumple Luhn: es de los que usa cualquier pasarela para probar.
        QCOMPARE(p.queReconoce(QStringLiteral("4539578763621486")),
                 QStringLiteral("credit-card"));
        // Y con espacios en medio, que es como se pega de verdad.
        QCOMPARE(p.queReconoce(QStringLiteral("4539 5787 6362 1486")),
                 QStringLiteral("credit-card"));

        // Este no lo cumple: una cifra cambiada.
        QVERIFY2(p.queReconoce(QStringLiteral("4539578763621487")).isEmpty(),
                 "marco como tarjeta un numero que no cumple Luhn");
        // Ni un identificador largo cualquiera.
        QVERIFY(p.queReconoce(QStringLiteral("1234567890123456")).isEmpty());
    }

    void losDeSerieReconocenLoQueDicen() {
        const PatronesReservados p = conLosDeSerie();
        QCOMPARE(p.queReconoce(QStringLiteral("ES9121000418450200051332")),
                 QStringLiteral("iban"));
        QCOMPARE(p.queReconoce(QStringLiteral("AKIAIOSFODNN7EXAMPLE")),
                 QStringLiteral("aws-key"));
        QCOMPARE(p.queReconoce(QStringLiteral("-----BEGIN RSA PRIVATE KEY-----")),
                 QStringLiteral("private-key"));

        // Y un texto corriente no es nada.
        QVERIFY(p.queReconoce(QStringLiteral("el informe de mayo, revisado")).isEmpty());
    }

    // Los del país los pone la empresa, por expresión regular.
    void losDeLaPoliticaSeLeenYLosRotosSeDejanFuera() {
        const QList<PatronReservado> cuales = PatronesReservados::losDeLaPolitica(
            QStringLiteral("dni=\\b\\d{8}[A-Z]\\b;roto=[a-z;otro=\\bXYZ\\d+\\b"));

        // El de en medio está mal escrito y **no se acepta en silencio**: se
        // queda fuera y los demás siguen valiendo. Aceptarlo roto sería un
        // patrón que nunca casa y una empresa creyendo que está protegida.
        QCOMPARE(cuales.size(), 2);

        PatronesReservados p;
        p.establecerPatrones(cuales);
        p.establecerEncendido(true);
        QCOMPARE(p.queReconoce(QStringLiteral("mi dni es 12345678Z")),
                 QStringLiteral("dni"));
    }

    // ── el registro ─────────────────────────────────────────────────────────

    // **El canario de la fase.** Lo copiado no acaba en el registro.
    void elRegistroNuncaLlevaLoCopiado() {
        RegistroDeAcciones& r = RegistroDeAcciones::elDelProceso();
        r.establecerEncendido(true);

        static const QString kUnica =
            QStringLiteral("melocoton-subterraneo-4419-copiado");

        RegistroDeAcciones::DelPortapapeles suyo;
        suyo.clase = QStringLiteral("text");
        suyo.tamano = kUnica.toUtf8().size();
        suyo.resumen = RegistroDeAcciones::resumenDe(kUnica.toUtf8());
        QVERIFY(r.apuntarDelPortapapeles(suyo));

        QStringList donde;
        QDirIterator it(m_dir.path(), QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString ruta = it.next();
            QFile f(ruta);
            if (!f.open(QIODevice::ReadOnly)) continue;
            if (QString::fromUtf8(f.readAll()).contains(kUnica))
                donde.append(ruta);
        }
        QVERIFY2(donde.isEmpty(),
                 qPrintable(QStringLiteral("lo copiado acabo en: %1")
                                .arg(donde.join(QStringLiteral(", ")))));

        // Y el canario del canario: **la línea sí está**, con su resumen. Sin
        // esto, un registro que no escribiera nada dejaría verde lo de arriba.
        bool hayLinea = false;
        for (const QString& archivo : r.archivos()) {
            QFile f(archivo);
            if (!f.open(QIODevice::ReadOnly)) continue;
            if (QString::fromUtf8(f.readAll()).contains(suyo.resumen))
                hayLinea = true;
        }
        QVERIFY2(hayLinea, "no se escribio ni la linea: la busqueda no prueba nada");
    }

    // El resumen es el mismo para lo mismo, y distinto para otra cosa. Es lo
    // único que se puede hacer con él, y es justo lo que hace falta.
    void elResumenSirveParaCompararYNoParaVolverAtras() {
        const QString a = RegistroDeAcciones::resumenDe("una cosa");
        const QString b = RegistroDeAcciones::resumenDe("una cosa");
        const QString c = RegistroDeAcciones::resumenDe("otra cosa");
        QCOMPARE(a, b);
        QVERIFY(a != c);
        QCOMPARE(a.size(), 12);
    }

    // El seudónimo: el mismo usuario da siempre lo mismo, y no es su nombre.
    void elSeudonimoEsEstableYNoEsElNombre() {
        RegistroDeAcciones r;
        r.establecerEncendido(true);
        r.establecerUsuarioSeudonimo(true);
        QVERIFY(r.apuntar(RegistroDeAcciones::Que::Comando, QStringLiteral("uno")));
        QVERIFY(r.apuntar(RegistroDeAcciones::Que::Comando, QStringLiteral("dos")));

        const QString usuario = qEnvironmentVariable("USERNAME");
        QStringList quienes;
        for (const QString& archivo : r.archivos()) {
            QFile f(archivo);
            if (!f.open(QIODevice::ReadOnly)) continue;
            for (const QString& l : QString::fromUtf8(f.readAll())
                                        .split(QLatin1Char('\n'), Qt::SkipEmptyParts))
                quienes.append(QJsonDocument::fromJson(l.toUtf8())
                                   .object()
                                   .value(QStringLiteral("user"))
                                   .toString());
        }
        QCOMPARE(quienes.size(), 2);
        QCOMPARE(quienes.at(0), quienes.at(1));
        QVERIFY2(!usuario.isEmpty() && quienes.at(0) != usuario,
                 qPrintable(quienes.at(0)));
    }

    // Una solicitud de supresión se puede atender, que es lo que hace falta
    // para poder responder por el registro en Europa.
    void loDeUnUsuarioSePuedeSacarYBorrar() {
        RegistroDeAcciones r;
        r.establecerEncendido(true);
        QVERIFY(r.apuntar(RegistroDeAcciones::Que::Comando, QStringLiteral("mio")));

        const QString usuario = qEnvironmentVariable("USERNAME");
        QVERIFY(r.exportarLoDe(usuario).contains(QStringLiteral("mio")));
        QVERIFY(r.exportarLoDe(QStringLiteral("otro")).isEmpty());

        QCOMPARE(r.quitarLoDe(usuario), 1);
        QVERIFY(r.exportarLoDe(usuario).isEmpty());
    }

    // **Lo marcado como reservado no genera ni línea de auditoría.**
    //
    // Es lo que más se olvida y lo que más importa. Quien marca algo como
    // reservado está diciendo «esto no existe para nadie»; apuntar que existió
    // sería contestarle que sí. La regla 7 no admite matices.
    //
    // Se pone en el portapapeles de verdad, con el formato de verdad que usa
    // Windows —el mismo que ponen los gestores de contraseñas—, y se comprueba
    // que **no queda ni rastro**: ni en la cola ni en el registro.
    // **El cruce con la fase F.** Copiar un trozo de la respuesta de una API es
    // normal, y una respuesta es de los sitios donde mas probable es que haya un
    // token dentro. Si lo copiado **es** el valor de una credencial del Almacen,
    // no entra: ni se encola, ni se apunta.
    void unaCredencialResueltaNoEntraEnAbsoluto() {
        RegistroDeAcciones& r = RegistroDeAcciones::elDelProceso();
        r.establecerEncendido(true);

        Credenciales::guardar(QStringLiteral("api-de-prueba"),
                              QStringLiteral("token-secretisimo-77214-abcdef"));
        Peticion_API p;
        p.nombre = QStringLiteral("la-mia");
        p.verbo = QStringLiteral("GET");
        p.direccion = QStringLiteral("https://ejemplo.com");
        p.jwt = QStringLiteral("api-de-prueba");
        QVERIFY(PeticionesGuardadas::poner(p));

        Portapapeles cola;
        VigilanteDelPortapapeles vigilante(cola);
        vigilante.establecerAuditar(true);
        vigilante.arrancar();

        // **El canario, primero.** Una copia corriente por el mismo camino tiene
        // que llegar a la cola: sin esto, un vigilante que no se enterara de
        // nada dejaria verde todo lo de abajo.
        QApplication::clipboard()->setText(QStringLiteral("algo corriente 4471"));
        QElapsedTimer esperando;
        esperando.start();
        while (cola.cuantos() == 0 && esperando.elapsed() < 3000)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        QVERIFY2(cola.cuantos() == 1,
                 "el vigilante no vio ni una copia corriente: la prueba no "
                 "prueba nada");

        // Y ahora el token, dentro de un texto como el que alguien copiaria.
        QApplication::clipboard()->setText(
            QStringLiteral("Authorization: Bearer token-secretisimo-77214-abcdef"));
        esperando.restart();
        while (esperando.elapsed() < 800)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);

        // No entro en la cola.
        QCOMPARE(cola.cuantos(), 1);

        // Ni en el registro: **ni una linea**. Apuntar que existio seria
        // contestarle que si a quien dijo que eso no existe para nadie.
        QString todo;
        for (const QString& archivo : r.archivos()) {
            QFile f(archivo);
            if (f.open(QIODevice::ReadOnly)) todo += QString::fromUtf8(f.readAll());
        }
        QVERIFY2(!todo.contains(QStringLiteral("token-secretisimo")),
                 qPrintable(todo));
        // Y tampoco su resumen, que es lo que se apunta de lo que si entra.
        const QString resumen = RegistroDeAcciones::resumenDe(
            QStringLiteral("Authorization: Bearer token-secretisimo-77214-abcdef")
                .toUtf8());
        QVERIFY2(!todo.contains(resumen), qPrintable(todo));

        Credenciales::borrar(QStringLiteral("api-de-prueba"));
    }

    void loReservadoNoGeneraNiLinea() {
#ifndef Q_OS_WIN
        QSKIP("el formato reservado es de Windows");
#else
            RegistroDeAcciones& r = RegistroDeAcciones::elDelProceso();
        r.establecerEncendido(true);

        Portapapeles cola;
        VigilanteDelPortapapeles vigilante(cola);
        vigilante.establecerAuditar(true);
        vigilante.arrancar();

        // **El canario, primero.** Una copia corriente por el mismo camino
        // tiene que llegar a la cola: sin esto, un vigilante que no se enterara
        // de nada dejaria verde todo lo de abajo.
        QApplication::clipboard()->setText(QStringLiteral("algo corriente 5512"));
        QElapsedTimer esperando;
        esperando.start();
        while (cola.cuantos() == 0 && esperando.elapsed() < 3000)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        QVERIFY2(cola.cuantos() == 1,
                 "el vigilante no vio ni una copia corriente: la prueba no "
                 "prueba nada");

        static const QString kUnica =
            QStringLiteral("contrasena-reservada-8823-no-apuntar");

        // El formato que dice «no me apuntes en ningun historial», puesto como
        // lo pone un gestor de contrasenas de verdad.
        const UINT formato =
            RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
        QVERIFY(formato != 0);

        QVERIFY(OpenClipboard(nullptr));
        EmptyClipboard();

        const QByteArray utf16 = QByteArray(
            reinterpret_cast<const char*>(kUnica.utf16()),
            int((kUnica.size() + 1) * sizeof(ushort)));
        HGLOBAL texto = GlobalAlloc(GMEM_MOVEABLE, size_t(utf16.size()));
        QVERIFY(texto != nullptr);
        memcpy(GlobalLock(texto), utf16.constData(), size_t(utf16.size()));
        GlobalUnlock(texto);
        SetClipboardData(CF_UNICODETEXT, texto);

        HGLOBAL marca = GlobalAlloc(GMEM_MOVEABLE, 1);
        QVERIFY(marca != nullptr);
        *static_cast<char*>(GlobalLock(marca)) = 0;
        GlobalUnlock(marca);
        SetClipboardData(formato, marca);
        CloseClipboard();

        // Se le da tiempo al vigilante, que va por el aviso de Windows.
        QElapsedTimer reloj;
        reloj.start();
        while (reloj.elapsed() < 1500)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);

        // Ni en la cola: sigue estando solo lo corriente.
        QCOMPARE(cola.cuantos(), 1);

        // Ni en el registro: **ni una línea**, ni siquiera con su resumen.
        const QString resumen = RegistroDeAcciones::resumenDe(kUnica.toUtf8());
        for (const QString& archivo : r.archivos()) {
            QFile f(archivo);
            if (!f.open(QIODevice::ReadOnly)) continue;
            const QString dentro = QString::fromUtf8(f.readAll());
            QVERIFY2(!dentro.contains(kUnica), "el texto reservado acabo apuntado");
            QVERIFY2(!dentro.contains(resumen),
                     "se apunto que existio algo reservado");
        }
#endif
    }

    // ── el coste ────────────────────────────────────────────────────────────
    //
    // Diez megas, que es lo que pide el encargo. Se evalúa **antes de encolar**,
    // así que lo que cueste se paga en cada copia: si costara segundos, copiar
    // algo grande dejaría el equipo colgado.
    // **Lo que cuesta la politica de un cliente.**
    //
    // Los de serie son seis. Una empresa anade los suyos, y con quince patrones
    // propios el numero se multiplica sin que nadie lo haya mirado. Es lo que
    // hay que poder ensenarle a quien pregunte cuanto le cuesta su DLP.
    // **La ventana no se para mientras se mira lo copiado.**
    //
    // Esta es la prueba de la fase R.1, y no mide velocidad: mide que el hilo de
    // la ventana **sigue vivo**. Mirar los patrones cuesta en proporcion a lo
    // copiado y a cuantos patrones tenga puesta la empresa —un milisegundo por
    // patron y mega, medido—, y eso corria dentro de la ventana en cada copia.
    //
    // Se cuenta cuantas veces late un reloj de 5 ms mientras se copia algo caro.
    // Si el escaneo estuviera en este hilo, el reloj no latiria ni una vez.
    void laVentanaNoSeParaMientrasMira() {
#ifndef Q_OS_WIN
        QSKIP("el portapapeles del sistema es de Windows");
#else
        Portapapeles cola;
        VigilanteDelPortapapeles vigilante(cola);

        // Treinta patrones de politica, que es lo que pone una empresa con DLP.
        QStringList declarados;
        for (int n = 0; n < 30; ++n)
            declarados.append(QStringLiteral("dni%1=[A-Z]{2}[0-9]{6,9}[A-Z]").arg(n));
        QList<PatronReservado> lista = PatronesReservados::losDeSerie();
        lista += PatronesReservados::losDeLaPolitica(declarados.join(QLatin1Char(';')));

        PatronesReservados suyos;
        suyos.establecerPatrones(lista);
        suyos.establecerEncendido(true);
        vigilante.establecerPatrones(suyos);
        vigilante.arrancar();

        // Cuatro megas de prosa: con treinta y seis patrones, eso son mas de
        // cien milisegundos de escaneo.
        QString gordo;
        gordo.reserve(4 * 1024 * 1024);
        while (gordo.size() < 4 * 1024 * 1024)
            gordo += QStringLiteral("el informe de mayo, revisado y aprobado. ");

        int latidos = 0;
        QTimer corazon;
        corazon.setInterval(5);
        connect(&corazon, &QTimer::timeout, this, [&latidos] { ++latidos; });
        corazon.start();

        QApplication::clipboard()->setText(gordo);
        QVERIFY2(vigilante.esperarAQueAcabe(15000),
                 "el vigilante no acabo de mirar");
        corazon.stop();

        // **El canario esta dentro**: si no hubiera entrado en la cola, esto no
        // habria medido el escaneo sino la nada.
        QCOMPARE(cola.cuantos(), 1);

        // Y lo que decide la fase: el reloj latio mientras tanto. Con el escaneo
        // en este hilo, `setText` no habria vuelto hasta acabar y no habria ni un
        // latido.
        QVERIFY2(latidos > 3,
                 qPrintable(QStringLiteral("la ventana solo latio %1 veces: se "
                                           "quedo parada mirando")
                                .arg(latidos)));
        qInfo("  la ventana latio %d veces mientras miraba 4 MB", latidos);
#endif
    }

    void loQueCuestanTreintaPatrones() {
        QString prosa;
        prosa.reserve(1024 * 1024);
        while (prosa.size() < 1024 * 1024)
            prosa += QStringLiteral("el informe de mayo, revisado y aprobado. ");

        for (int cuantos : {0, 1, 5, 15, 30}) {
            QStringList declarados;
            for (int n = 0; n < cuantos; ++n)
                declarados.append(QStringLiteral("dni%1=[A-Z]{2}[0-9]{6,9}[A-Z]")
                                      .arg(n));

            PatronesReservados suyos;
            QList<PatronReservado> lista = PatronesReservados::losDeSerie();
            lista += PatronesReservados::losDeLaPolitica(
                declarados.join(QLatin1Char(';')));
            suyos.establecerPatrones(lista);
            suyos.establecerEncendido(true);

            QElapsedTimer reloj;
            reloj.start();
            const QString nada = suyos.queReconoce(prosa);
            const qint64 ms = reloj.elapsed();

            qInfo("  1 MB con %d de politica (%lld en total): %lld ms", cuantos,
                  qint64(lista.size()), ms);
            QVERIFY(nada.isEmpty());
        }
    }

    void loQueCuestaMirarDiezMegas() {
        const PatronesReservados p = conLosDeSerie();

        QString grande;
        grande.reserve(10 * 1024 * 1024);
        while (grande.size() < 10 * 1024 * 1024)
            grande += QStringLiteral("el informe de mayo, revisado y aprobado. ");

        QElapsedTimer reloj;
        reloj.start();
        const QString nada = p.queReconoce(grande);
        const qint64 ms = reloj.elapsed();

        qInfo("  mirar 10 MB cuesta %lld ms", ms);
        QVERIFY(nada.isEmpty());
        QVERIFY2(ms < 2000, qPrintable(QStringLiteral("%1 ms").arg(ms)));
    }

private:
    QTemporaryDir m_dir;
    QByteArray m_antes;
};

LEMON_PRUEBA(PruebaAuditoriaPortapapeles);

#include "tst_portapapeles_auditoria.moc"
