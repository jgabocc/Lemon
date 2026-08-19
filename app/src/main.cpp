#include <QApplication>
#include <QMessageBox>

#include "AplicacionLemon.h"
#include "Fuentes.h"

int main(int argc, char** argv) {
    QApplication::setAttribute(Qt::AA_DontCreateNativeWidgetSiblings);

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Lemon"));
    app.setOrganizationName(QStringLiteral("Lemon"));
    app.setApplicationVersion(QStringLiteral(LEMON_VERSION));

    // Cerrar la ventana no cierra Lemon: sigue esperando en la bandeja.
    app.setQuitOnLastWindowClosed(false);

    lemon::Fuentes::registrar();

    lemon::AplicacionLemon lemonApp;
    if (!lemonApp.arrancar()) {
        QMessageBox::critical(
            nullptr, QStringLiteral("Lemon"),
            QObject::tr("Este equipo no muestra iconos junto al reloj, y Lemon "
                        "necesita uno para quedarse esperando."));
        return 1;
    }

    return app.exec();
}
