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

#include "lemon/Respuestas.h"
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

    // ── qué se deja escribir ────────────────────────────────────────────
    //
    // Mientras se pide un número, **una letra no llega a entrar**. No es que se
    // rechace al aceptar: es que no se escribe, como en cualquier casilla que
    // pide una cifra.
    //
    // Comprobarlo solo al final funciona, pero deja a alguien escribir
    // «cincuenta euros» entero para decirle al final que no. Aquí se entera en
    // la primera tecla, que es cuando todavía no ha perdido nada.
    //
    // Y **se deja escribir lo que va a medias**: «-», «1,» o «12,3» no son
    // números todavía y hay que poder teclearlos para llegar a uno. Lo que se
    // rechaza es lo que ya no puede llegar a serlo nunca.
    void establecerQueSeAdmite(ClaseDeRespuesta cual);
    ClaseDeRespuesta queSeAdmite() const { return m_clase; }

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
    // Pegar pasa por el mismo filtro: lo que no se puede teclear tampoco se
    // pega. Si no, la comprobación se salta con Ctrl+V, que es lo primero que
    // hace cualquiera.
    void insertFromMimeData(const QMimeData* de) override;

private:
    // Si el campo se quedara así, ¿podría llegar a ser lo que se pide?
    bool podriaLlegarASerlo(const QString& comoQuedaria) const;

    Tema m_tema = Tema::oscuro();
    int m_ultimasLineas = 1;
    ClaseDeRespuesta m_clase = ClaseDeRespuesta::Texto;
};

}  // namespace lemon
