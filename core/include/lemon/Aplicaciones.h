// Las aplicaciones instaladas, tal como las enseña Windows.
//
// Van aparte de los archivos: una aplicación no es su ejecutable, es lo que el
// usuario ve en el menú Inicio, con su nombre visible y su icono. Ahí caben
// por igual los programas de toda la vida, los accesos directos y los
// paquetes instalados desde la tienda.
#pragma once

#include <QList>
#include <QString>

#include <memory>

#include "lemon/Entrada.h"

namespace lemon {

class DetectorAplicaciones {
public:
    virtual ~DetectorAplicaciones() = default;

    // Devuelve la lista completa, ya ordenada por nombre y sin repetidos.
    virtual QList<Aplicacion> detectar() = 0;
};

// La de verdad en Windows; fuera de Windows, una que no encuentra nada.
std::unique_ptr<DetectorAplicaciones> crearDetectorAplicaciones();

// La de mentira, para las pruebas.
class DetectorAplicacionesFalso : public DetectorAplicaciones {
public:
    void anadir(const Aplicacion& app) { m_apps.append(app); }
    void limpiar() { m_apps.clear(); }
    QList<Aplicacion> detectar() override { return m_apps; }

private:
    QList<Aplicacion> m_apps;
};

}  // namespace lemon
