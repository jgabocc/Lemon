// Lo que Lemon hace con lo que encuentras.
//
// De momento, lo justo para que Enter sirva de algo: abrir y buscar en la web.
// Ver la carpeta, copiar la ruta, la papelera y el borrado definitivo llegan
// con el panel de detalles.
#pragma once

#include <QString>

namespace lemon {

class Acciones {
public:
    // Abre un archivo o una carpeta con lo que Windows tenga asociado. Si es
    // una carpeta, se abre en el Explorador.
    static bool abrir(const QString& ruta);

    // Lanza una aplicación. `lanzador` puede ser una ruta o el identificador
    // de un paquete instalado.
    static bool abrirAplicacion(const QString& lanzador);

    // Manda lo escrito al navegador predeterminado.
    static bool buscarEnLaWeb(const QString& texto);
};

}  // namespace lemon
