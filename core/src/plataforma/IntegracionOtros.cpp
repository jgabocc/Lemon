// Fuera de Windows no hay nada que integrar. Existe para que el núcleo compile
// en cualquier sitio y las pruebas que no tocan el registro puedan correr.
#include "lemon/plataforma/IntegracionWindows.h"

#include <QDesktopServices>
#include <QUrl>

#ifndef Q_OS_WIN

namespace lemon::integracion {

void queNoSalgaConsola(QProcess*) {}

bool arrancaConWindows() { return false; }

bool establecerArranqueConWindows(bool, const QString&) { return false; }

bool hayEntradaEnElMenu() { return false; }

bool establecerEntradaEnElMenu(bool, const QString&) { return false; }

QList<Navegador> navegadoresInstalados() { return {Navegador{}}; }

bool abrirEnNavegador(const QString& url, const QString&) {
    return QDesktopServices::openUrl(QUrl(url));
}

}  // namespace lemon::integracion

#endif  // !Q_OS_WIN
