// Un flujo se arma **paso a paso y mirándolo**, no escribiendo un formato.
//
// ── por qué así ─────────────────────────────────────────────────────────────
//
// Un flujo es lo más difícil de escribir a ciegas que hay en Lemon: son varias
// cosas encadenadas, y lo que las encadena —`{{paso.campo}}`— se refiere a
// nombres que hay que tener delante. Escribirlo en un archivo obliga a
// acordarse de cómo se llamaba el paso de arriba, y equivocarse ahí no se ve
// hasta que se corre y ya han pasado tres llamadas.
//
// Aquí cada paso es un bloque con su nombre a la vista, y lo que mete va en
// filas: se escribe mirando lo que hay, que es lo que hace que el nombre que
// pones dentro de las llaves sea el que existe.
//
// ── el orden no se escribe ──────────────────────────────────────────────────
//
// **Los pasos no se numeran ni se arrastran.** El orden sale de quién necesita
// a quién: si `alta` lleva `{{auth.token}}`, `auth` va antes, y da igual dónde
// esté escrito. Es lo que `Flujo` decide, y pedirle además al usuario que lo
// ordene a mano sería pedirle que repita —mal, tarde o temprano— algo que ya
// está dicho.
//
// Lo que sí se enseña es **el plan**: en qué orden va a pasar, calculado de lo
// que hay escrito, antes de guardar nada.
//
// ── y no se guarda uno que no vale ──────────────────────────────────────────
//
// Nombres repetidos, referencias a pasos que no existen y corros se dicen aquí,
// al guardar. Es la regla de `Flujo`: un error que solo aparece a mitad de una
// vuelta ya ha hecho la mitad de las llamadas, y esas no se deshacen.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// A workflow is built **step by step and looking at it**, not by typing a
// format.
//
// A workflow is the hardest thing in Lemon to write blind: several things
// chained, and what chains them —`{{step.field}}`— refers to names you need in
// front of you. Writing it in a file means remembering what the step above was
// called, and getting that wrong does not show up until it runs and three calls
// have already gone out.
//
// **Steps are not numbered and not dragged.** The order comes from who needs
// whom: if `create` carries `{{auth.token}}`, `auth` goes first wherever it is
// written. What is shown instead is the plan: the order things will happen in,
// worked out from what is written, before anything is saved.
//
// And one that does not hold up is not saved: duplicate names, references to
// steps that do not exist and cycles are said here, on save.
#pragma once

#include <QList>
#include <QWidget>

#include "lemon/Flujo.h"
#include "lemon/Theme.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QVBoxLayout;

namespace lemon {

class ParesEditables;
class Segmentado;

class EditorDeFlujo : public QWidget {
    Q_OBJECT

public:
    explicit EditorDeFlujo(QWidget* padre = nullptr);

    void aplicarTema(const Tema& t);

    // Abre un flujo para editarlo. Uno vacío es uno nuevo.
    void establecer(const Flujo& cual);
    Flujo loQueHay() const;

    QSize sizeHint() const override;

signals:
    void guardarPedido(const Flujo& cual);
    void probarPedido(const Flujo& cual);
    void cancelado();

private:
    // Un paso, con sus casillas. Se guardan para poder leerlas después: un
    // `findChildren` por nombre daría el mismo resultado y dependería de que los
    // nombres no cambien nunca.
    struct Bloque {
        QWidget* caja = nullptr;
        QLineEdit* nombre = nullptr;
        Segmentado* clase = nullptr;
        QLineEdit* cual = nullptr;
        QLineEdit* conexion = nullptr;
        ParesEditables* valores = nullptr;
        QPushButton* quitar = nullptr;
    };

    void construir();
    void anadirBloque(const PasoDelFlujo& paso);
    void quitarBloque(int cual);
    void rehacerNombresDeObjeto();
    // El plan, de lo que hay escrito ahora mismo. Se rehace al tocar algo.
    void repasarElPlan();

    Tema m_tema;
    QString m_nombreOriginal;

    QLineEdit* m_nombre = nullptr;
    QVBoxLayout* m_pasos = nullptr;
    QList<Bloque> m_bloques;

    QLabel* m_plan = nullptr;
    QPushButton* m_anadir = nullptr;
    QPushButton* m_probar = nullptr;
    QPushButton* m_guardar = nullptr;
    QPushButton* m_cancelar = nullptr;
};

}  // namespace lemon
