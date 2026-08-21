// `lemon-indexador`: lee lo que dicen los archivos por dentro.
//
// Es un programa aparte, y lo es por lo mismo que el puente de comandos: abrir
// medio millón de archivos y escribir su texto en el índice es un trabajo
// largo y pesado, y no puede pasar dentro de Lemon. Si lo hiciera, cualquier
// tropiezo suyo —un archivo enorme, un disco lento, la base ocupada— dejaría
// la ventana sin responder mientras alguien está escribiendo.
//
// Aquí no hay ventana ni nada que se cuelgue: abre su propia conexión al
// índice, va guardando en tandas cortas y se va cuando termina. Lemon puede
// cortarlo en cualquier momento, y si este programa muere, Lemon no se entera.
#include <QCoreApplication>
#include <QCommandLineParser>
#include <QElapsedTimer>
#include <QTextStream>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#include "lemon/Indice.h"
#include "lemon/LectorDeContenido.h"

using namespace lemon;

namespace {

// Va contando por la salida estándar, una línea de JSON por vuelta, que es lo
// que Lemon lee para saber por dónde va.
void contar(const ProgresoContenido& estado) {
    QTextStream salida(stdout);
    salida << QStringLiteral(
                  R"({"leidos":%1,"saltados":%2,"pendientes":%3,"ms":%4})")
                  .arg(estado.leidos)
                  .arg(estado.saltados)
                  .arg(estado.pendientes)
                  .arg(estado.msTranscurridos)
           << QLatin1Char('\n');
    salida.flush();
}

}  // namespace

#ifdef Q_OS_WIN
// Este programa trabaja de fondo y no tiene ninguna prisa.
//
// Sin esto, leer el texto de doscientas mil archivos compite de tú a tú con lo
// que el usuario esté haciendo, y lo que se nota es que el equipo va pesado.
// En segundo plano, Windows le da procesador y disco solo cuando sobran.
void ponerseAlFinalDeLaCola() {
    ::SetPriorityClass(::GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
    // Y el disco, que es lo que de verdad estorba.
    ::SetPriorityClass(::GetCurrentProcess(), PROCESS_MODE_BACKGROUND_BEGIN);
}
#endif

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
#ifdef Q_OS_WIN
    ponerseAlFinalDeLaCola();
#endif
    app.setApplicationName(QStringLiteral("lemon-indexador"));
    app.setApplicationVersion(QStringLiteral(LEMON_VERSION));

    QCommandLineParser opciones;
    // En inglés y no en el catálogo: esto no lo ve un usuario. El programa lo
    // lanza Lemon con la consola escondida, y esta ayuda solo la lee quien
    // trabaja en el código.
    opciones.setApplicationDescription(
        QStringLiteral("Reads what files say inside and puts it in Lemon's index."));
    // Los nombres, en inglés y con su alias de siempre: este contrato es entre
    // dos programas de Lemon, pero se escribe a mano al depurar.
    const QCommandLineOption cual(
        {QStringLiteral("index"), QStringLiteral("indice")},
        QStringLiteral("Where the index is."), QStringLiteral("path"));
    const QCommandLineOption tanda(
        {QStringLiteral("batch"), QStringLiteral("tanda")},
        QStringLiteral("How many files per batch (100 by default)."),
        QStringLiteral("n"));
    const QCommandLineOption descanso(
        {QStringLiteral("rest"), QStringLiteral("descanso")},
        QStringLiteral("Milliseconds of breathing room between batches (60 by default)."),
        QStringLiteral("ms"));
    opciones.addOption(cual);
    opciones.addOption(tanda);
    opciones.addOption(descanso);
    opciones.addHelpOption();
    opciones.addVersionOption();
    opciones.process(app);

    const QString ruta = opciones.isSet(cual) ? opciones.value(cual)
                                              : Indice::rutaPredeterminada();

    // Su propia conexión, no la de Lemon. Con el diario de escritura por
    // delante, los dos pueden trabajar a la vez sin esperarse.
    Indice indice;
    if (!indice.abrir(ruta)) {
        QTextStream(stderr) << QStringLiteral("Could not open the index.\n");
        return 1;
    }

    LectorDeContenido lector(indice);
    bool bien = false;
    const int cuantos = opciones.value(tanda).toInt(&bien);
    if (bien) lector.establecerTandaYDescanso(cuantos, 60);
    const int ms = opciones.value(descanso).toInt(&bien);
    if (bien) lector.establecerTandaYDescanso(cuantos > 0 ? cuantos : 100, ms);

    QObject::connect(&lector, &LectorDeContenido::progreso, &app,
                     [](const ProgresoContenido& estado) { contar(estado); });

    const ProgresoContenido final = lector.trabajar();
    contar(final);
    return 0;
}
