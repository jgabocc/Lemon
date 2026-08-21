// El campo donde se escribe.
//
// No pinta nada suyo: el vidrio de la barra ya lo pinta la ventana, y este
// widget solo pone el texto encima. Las teclas de navegación —flechas, Enter,
// Esc— no se las queda: las manda arriba, porque quien decide qué hacen es la
// ventana, que es la que sabe si hay algo elegido en la lista.
//
// Acepta varias líneas, porque un comando de PowerShell puede tenerlas:
// Shift+Enter añade una y la barra crece con el texto. Buscando se comporta
// como si fuera de una sola línea, que es lo que se espera.
#pragma once

#include <QPlainTextEdit>

#include "lemon/Theme.h"

namespace lemon {

class CampoBusqueda : public QPlainTextEdit {
    Q_OBJECT

public:
    explicit CampoBusqueda(QWidget* padre = nullptr);

    void aplicarTema(const Tema& tema);

    // Compatibles con lo que ya usaba la ventana cuando era de una sola línea.
    QString text() const;
    void setText(const QString& texto);
    void clear();

    // Cuánto alto necesita ahora mismo, contando las líneas que haya.
    int altoQueNecesita() const;
    int lineas() const;

signals:
    void bajarPedido();
    void subirPedido();
    void aceptarPedido();
    // Enter con Control: no es «hazlo», es «hazlo de otra manera». En la
    // búsqueda abre el selector de destinos; dentro de él, fija el elegido.
    void aceptarConControlPedido();
    void cerrarPedido();
    // Ctrl+C sin nada seleccionado aquí: lo que se quiere copiar es la salida
    // de los comandos, no el hueco vacío del campo.
    void copiarLaSalidaPedida();
    void textEdited(const QString& texto);
    // El texto creció o menguó de líneas: la barra tiene que crecer con él.
    void altoCambio();

protected:
    void keyPressEvent(QKeyEvent* e) override;

private:
    Tema m_tema = Tema::oscuro();
    int m_ultimasLineas = 1;
};

}  // namespace lemon
