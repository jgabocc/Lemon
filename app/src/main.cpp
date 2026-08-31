#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
// **Los dos unicos cuadros de Windows que quedan en Lemon**, y estan aqui por
// una razon que no tiene vuelta: se levantan **antes de que exista la ventana**.
// Uno cuando `--nueva-carpeta` falla y Lemon se va sin abrir nada; el otro
// cuando arrancar falla y no hay ni bandeja. No hay donde decirlo con la voz de
// Lemon porque Lemon todavia no esta.
//
// `PruebaSinCuadros` exime este archivo **por su nombre**, igual que
// `PruebaSinInternet` exime `http` y `sql`: si aparece un tercero en cualquier
// otro sitio, la prueba lo caza.
#include <QMessageBox>

#include "Acciones.h"
#include "AplicacionLemon.h"
#include "Fuentes.h"
#include "PedirNombre.h"
#include "ServidorOrdenes.h"
#include "VentanaLemon.h"
#include "lemon/Textos.h"
#include "lemon/Theme.h"
#include "lemon/plataforma/TemaSistema.h"

int main(int argc, char** argv) {
    QApplication::setAttribute(Qt::AA_DontCreateNativeWidgetSiblings);

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Lemon"));
    app.setOrganizationName(QStringLiteral("Lemon"));
    app.setApplicationVersion(QStringLiteral(LEMON_VERSION));

    // Dos formas de arrancar que no son "abre la ventana":
    //
    //   --bandeja                  la pone Windows al encender el equipo: Lemon
    //                              se queda esperando junto al reloj.
    //   --nueva-carpeta <carpeta>  la pone la entrada del menú del clic derecho:
    //                              se crea la carpeta y se sale, sin ventana.
    // ── modo de prueba ───────────────────────────────────────
    //
    // Se mira antes que nada, y a mano, porque de esto depende dónde vive todo
    // lo demás: la carpeta de datos, la configuración y el nombre de la
    // tubería. Cuando se lee con el analizador de opciones ya es tarde.
    {
        const QStringList args = QCoreApplication::arguments();
        const int donde = args.indexOf(QStringLiteral("--pruebas"));
        if (donde >= 0 && donde + 1 < args.size()) {
            const QString carpeta = args.at(donde + 1);
            QDir().mkpath(carpeta);
            qputenv("LEMON_DATA_DIR", carpeta.toLocal8Bit());
        }
    }

    QCommandLineParser opciones;
    opciones.setApplicationDescription(
        QStringLiteral("Lemon — encuentra lo que hay en tu equipo."));
    const QCommandLineOption enBandeja(
        QStringLiteral("bandeja"),
        QStringLiteral("Arranca sin abrir la ventana, esperando junto al reloj."));
    const QCommandLineOption nuevaCarpeta(
        QStringLiteral("nueva-carpeta"),
        QStringLiteral("Crea una carpeta nueva dentro de la que se indique."),
        QStringLiteral("carpeta"));
    // Modo de prueba: su propia carpeta de datos, su propia configuracion y su
    // propia tuberia. Una prueba no puede ensuciar el Lemon de quien la corre.
    const QCommandLineOption enPruebas(
        QStringLiteral("pruebas"),
        QStringLiteral("Arranca con esa carpeta de datos, aislado del Lemon real."),
        QStringLiteral("carpeta"));
    opciones.addOption(enBandeja);
    opciones.addOption(nuevaCarpeta);
    opciones.addOption(enPruebas);
    opciones.addHelpOption();
    opciones.addVersionOption();
    opciones.process(app);

    // Crear la carpeta no necesita índice, ni bandeja, ni atajo: se pide el
    // nombre, se crea y se sale. Arrancar Lemon entero para esto serían
    // segundos de espera y un escaneo por detrás, justo cuando alguien solo
    // quería una carpeta.
    //
    // **Y se pide el nombre**, que antes no se pedía: se creaba «Nueva carpeta»
    // y se dejaba al Explorador enseñándola con el nombre seleccionado para que
    // lo terminara allí. Es un paso de más y no se entiende: se le pide una
    // carpeta a Lemon y Lemon te devuelve al Explorador a medio hacer.
    if (opciones.isSet(nuevaCarpeta)) {
        const QString donde = opciones.value(nuevaCarpeta);
        if (donde.isEmpty() || !QDir(donde).exists()) {
            QMessageBox::warning(
                nullptr, QStringLiteral("Lemon"),
                QString(lemon::F(lemon::Txt::carpeta_noSePudo)
                            .con(QStringLiteral("donde"), donde)));
            return 1;
        }

        // Con las fuentes de Lemon y el tema que tenga Windows puesto: es una
        // ventana de Lemon aunque sea chica, y salir en el tema contrario al
        // del escritorio se ve como un error.
        lemon::Fuentes::registrar();
        const auto delSistema = lemon::crearTemaSistema();
        lemon::PedirNombre pedir(donde);
        pedir.aplicarTema(lemon::Tema::resolver(
            lemon::ModoTema::Automatico, delSistema && delSistema->enClaro()));
        int comoAcabo = 1;
        QObject::connect(&pedir, &lemon::PedirNombre::creada,
                         [&comoAcabo] { comoAcabo = 0; qApp->quit(); });
        QObject::connect(&pedir, &lemon::PedirNombre::cancelada, [&comoAcabo] {
            // Irse sin crear nada no es un fallo: es lo que hace Escape.
            comoAcabo = 0;
            qApp->quit();
        });
        pedir.abrir();
        app.exec();
        return comoAcabo;
    }

    // ── un solo Lemon ───────────────────────────────────────────────────
    //
    // Si ya hay uno corriendo, este no se pone a vivir en paralelo: le pide al
    // que manda que se enseñe y se va. Dos Lemon significan dos limones en la
    // bandeja, y solo uno de ellos tiene tomado el atajo: el otro parece roto
    // porque al pulsar su icono no pasa nada de lo que se espera.
    if (lemon::ServidorOrdenes::hayOtroLemon()) {
        if (!opciones.isSet(enBandeja)) {
            lemon::Peticion pedir;
            pedir.nombre = QStringLiteral("show");
            lemon::ServidorOrdenes::mandarAlQueManda(pedir);
        }
        return 0;
    }

    lemon::Fuentes::registrar();

    // Cerrar la ventana no cierra Lemon: sigue esperando en la bandeja.
    app.setQuitOnLastWindowClosed(false);

    lemon::AplicacionLemon lemonApp;
    if (!lemonApp.arrancar()) {
        QMessageBox::critical(
            nullptr, QStringLiteral("Lemon"),
            lemon::T(lemon::Txt::bandeja_sinBandeja));
        return 1;
    }

    if (!opciones.isSet(enBandeja)) lemonApp.ventana()->mostrar();

    return app.exec();
}
