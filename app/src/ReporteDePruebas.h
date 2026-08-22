// El reporte de una ejecución, en una página que se abre con doble clic.
//
// Es lo que se le enseña a alguien que pregunta si funciona, y esa persona no
// tiene el repositorio delante ni va a compilar nada. Un HTML **sin nada de
// fuera**: ni CDN, ni fuentes descargadas, ni analíticas. Se tiene que abrir
// desde un pendrive y desde una máquina sin internet, y verse igual.
//
// Las capturas van al lado, como archivos, **no incrustadas**. Un HTML de
// doscientos megas no lo abre ningún navegador.
#pragma once

#include <QString>

#include "GuionDePruebas.h"

namespace lemon {

// Una ejecución entera: los casos y cuándo fue.
struct Ejecucion {
    QList<CasoHecho> casos;
    QString cuando;     // ISO, para ordenar y para el nombre de la carpeta
    QString equipo;
    QString version;

    int cuantos() const { return static_cast<int>(casos.size()); }
    int malos() const;
    qint64 ms() const;
};

class ReporteDePruebas {
public:
    // Escribe `index.html` en esa carpeta. Las capturas ya están dentro: las
    // dejó el guion mientras corría.
    static bool escribir(const QString& carpeta, const Ejecucion& ejecucion,
                         QString* porque);

    // Y la página que enseña las últimas, con su tope.
    //
    // Una carpeta que crece sin límite acaba llena de capturas de hace ocho
    // meses. Al pasar del tope se borran las más viejas, con sus PNG.
    static bool escribirHistorico(const QString& raiz, int cuantasSeGuardan,
                                  QString* porque);

    // Cuántas ejecuciones se guardan si nadie dice otra cosa.
    static constexpr int kCuantasPorDefecto = 20;
};

}  // namespace lemon
