// El molde de cada página, y lo que va suelto al lado.
//
// **Nada de fuera.** Ni CDN, ni fuentes de Google, ni analíticas: la wiki se
// abre sin internet y se puede meter en el paquete del producto. Todo lo que
// hace falta se escribe aquí y se copia a la carpeta.
#pragma once

#include <QList>
#include <QString>

namespace lemon {

struct Pagina;

class Plantilla {
public:
    // Una página entera, con su navegación y su buscador.
    static QString pagina(const Pagina& cual, const QList<Pagina>& todas);

    // La portada: manda a la primera página del idioma del navegador.
    static QString portada();

    static QString estilo();
    static QString guion();
};

}  // namespace lemon
