// Lo que Lemon toca de Windows: arrancar con el sistema, la entrada del menú
// del clic derecho, y saber qué navegadores hay instalados.
//
// Todo esto vive en el registro **del usuario** (HKEY_CURRENT_USER). Lemon no
// escribe nunca en la parte del equipo, no cambia asociaciones de archivos ni
// toca nada que afecte a otras cuentas. Y no escribe nada por su cuenta: cada
// una de estas cosas se enciende desde la configuración, y apagarla lo deja
// exactamente como estaba.
#pragma once

#include <QString>
#include <QStringList>

namespace lemon {

struct Navegador {
    QString nombre;    // "Firefox", tal como lo llama Windows
    QString comando;   // la línea que lo abre
    QString ejecutable;
};

namespace integracion {

// ── arrancar con Windows ────────────────────────────────────────────────────
//
// Una entrada en Run, del usuario. Es lo mismo que hace la lista de
// aplicaciones de inicio de Windows, y se puede quitar desde ahí.
bool arrancaConWindows();
bool establecerArranqueConWindows(bool encendido, const QString& ejecutable = QString());

// ── "Nueva carpeta con Lemon" ───────────────────────────────────────────────
//
// La entrada del menú del clic derecho sobre el fondo de una carpeta. Se pone
// y se quita en caliente: el Explorador la lee cada vez que abre el menú, así
// que aparece y desaparece sin reiniciar nada.
bool hayEntradaEnElMenu();
bool establecerEntradaEnElMenu(bool encendida, const QString& ejecutable = QString());

// ── navegadores ─────────────────────────────────────────────────────────────
//
// Los que Windows tiene registrados como capaces de abrir páginas. El primero
// de la lista es siempre "el que ya use Windows", con el nombre vacío.
QList<Navegador> navegadoresInstalados();

// Abre una dirección: con el navegador elegido si se dio uno y sigue estando,
// y con el del sistema si no.
bool abrirEnNavegador(const QString& url, const QString& navegador);

}  // namespace integracion
}  // namespace lemon
