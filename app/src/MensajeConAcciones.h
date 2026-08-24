// Un mensaje de Lemon que **pide algo**: texto y botones, y espera.
//
// ── por qué no es un aviso con botones ──────────────────────────────────────
//
// Un aviso aparece, dice algo y se va solo. Un aviso que se fuera solo con un
// botón dentro sería un botón que desaparece mientras alguien lo lee. Así que
// esto **no se va solo**: espera, y descartarlo equivale a no hacer nada.
//
// ── y por qué no es un cuadro de Windows ────────────────────────────────────
//
// Porque un cuadro de Windows dentro de Lemon canta a diálogo del sistema, y
// porque **se traga el bucle de eventos**: mientras está delante, la herramienta
// de pruebas no puede dar un paso más, y todo lo que pregunta se queda sin poder
// automatizarse. Esto vive dentro de la ventana, con su paleta y sus medidas, y
// una tecla puesta en el reloj llega igual.
//
// ── el teclado manda ────────────────────────────────────────────────────────
//
// Flechas o Tab entre botones, Enter confirma el elegido, Escape es siempre la
// salida segura. **El elegido de entrada es el que no hace daño**, como en el
// borrado definitivo de la fase 6: quien pulse Enter sin leer no rompe nada.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// A Lemon message that **asks for something**: text and buttons, and it waits.
//
// A notice appears, says something and leaves on its own. A notice that left on
// its own with a button inside would be a button vanishing while somebody reads
// it. So this one does not leave: it waits, and dismissing it means doing
// nothing.
//
// It is not a Windows box because a Windows box **eats the event loop**: while
// it is up, the test harness cannot take another step, and everything that asks
// becomes impossible to automate.
//
// Keyboard first: arrows or Tab between buttons, Enter confirms the selected
// one, Escape is always the safe way out. **The default is the one that does no
// harm.**
#pragma once

#include <QStringList>
#include <QWidget>

#include "lemon/Theme.h"

namespace lemon {

class MensajeConAcciones : public QWidget {
    Q_OBJECT

public:
    explicit MensajeConAcciones(QWidget* padre = nullptr);

    // `segura` es la etiqueta del botón que no hace daño; si no está entre las
    // acciones, se toma la última, que es donde va «Cancelar» por costumbre.
    //
    // `copiable` añade la acción de copiar el texto: una macro que devuelve algo
    // que hace falta después —un identificador, una ruta— tiene que poder
    // ofrecer copiarlo, sin que nadie lo transcriba de una frase que se va sola.
    void establecer(const QString& texto, const QStringList& acciones,
                    const QString& segura, bool copiable);

    void aplicarTema(const Tema& t);

    QString texto() const { return m_texto; }
    QStringList acciones() const { return m_acciones; }
    // Cuál está señalada ahora mismo, para poder comprobarlo desde una prueba.
    QString laElegida() const;

    // Cuántas caben de verdad. Una macro puede pedir ocho con etiquetas
    // larguísimas, y lo que no cabe **no se pinta encima de lo de al lado**: se
    // recorta la etiqueta y, si aun así no caben, las que sobran se dejan fuera
    // y se dice cuántas.
    static constexpr int kCuantasCaben = 4;

    QSize sizeHint() const override;

signals:
    // La que se eligió. Vacío si se descartó, que es lo mismo que no hacer nada.
    void elegida(const QString& cual);
    void descartado();

protected:
    void paintEvent(QPaintEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;

private:
    int alturaDelTexto() const;
    int arribaDelBloque() const;
    QRect areaDe(int n) const;
    int cualEstaEn(const QPoint& punto) const;

    Tema m_tema = Tema::oscuro();
    QString m_texto;
    QStringList m_acciones;
    QString m_segura;
    bool m_copiable = false;
    int m_elegida = 0;
    int m_encima = -1;
};

}  // namespace lemon
