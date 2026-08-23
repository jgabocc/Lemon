// El editor de macros: donde alguien escribe código dentro de Lemon.
//
// Esto no se recorta. Es lo que se le enseña a una empresa, y un editor que
// pinta el texto de colores y nada más es un cuadro de texto con colores.
//
// Lo que trae, y por qué cada cosa:
//
// - **El resaltado** lo pone `ResaltadorLua`, con reglas leídas de la gramática
//   TextMate de Lua. La tabla `lemon` y sus verbos salen distinguidos del resto:
//   eso enseña la superficie disponible sin leer documentación.
// - **El autocompletado es solo de `lemon`**, y filtrado por lo que la macro
//   declaró arriba. Si solo pide leer, los verbos de mover salen apagados con la
//   razón al lado. Deja de ser una comodidad y pasa a ser la explicación del
//   modelo de permisos. IntelliSense de Lua entero es un servidor de lenguaje
//   aparte y no hace falta aquí.
// - **Los errores se marcan donde están.** Lua da línea; se subraya esa línea y
//   se dice qué pasa, en vez de escupir un texto al final. La revisión la hace
//   `lemon-macro --revisar`, en su proceso: Lua no entra en la ventana
//   (`MACROS.md` §3), ni siquiera para subrayar antes.
// - **Los números de línea** y el `end` o el paréntesis que cierra, resaltado.
// - **La línea de permisos se entiende mientras se escribe**: al declarar uno,
//   se ve reconocido. Un permiso mal escrito no puede descubrirse al guardar.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The macro editor: where somebody writes code inside Lemon.
//
// This is not cut back. It is what a company is shown, and an editor that paints
// the text in colours and nothing else is a text box with colours.
//
// - **The highlighting** comes from `ResaltadorLua`, with rules read from Lua's
//   TextMate grammar. The `lemon` table and its verbs come out told apart from
//   the rest: that teaches the available surface without reading documentation.
// - **Completion is only for `lemon`**, filtered by what the macro declared at
//   the top. Ask only to read and the moving verbs come out dimmed with the
//   reason beside them. It stops being a convenience and becomes the explanation
//   of the permission model.
// - **Errors are marked where they are.** Lua gives a line; that line is
//   underlined. The check is done by `lemon-macro --revisar`, in its process:
//   Lua does not come into the window (`MACROS.md` §3), not even to underline
//   earlier.
// - **Line numbers**, and the closing `end` or bracket, highlighted.
// - **The permission line is understood as it is typed.**
#pragma once

#include <QPlainTextEdit>
#include <QSet>

#include "Permisos.h"
#include "lemon/Theme.h"

class QCompleter;
class QProcess;
class QStringListModel;
class QTimer;

namespace lemon {

class ResaltadorLua;

// La barra de números, a la izquierda. Un `QWidget` tonto: lo pinta el editor,
// que es quien sabe qué bloques se ven.
class MargenDeLineas : public QWidget {
    Q_OBJECT

public:
    explicit MargenDeLineas(class EditorDeMacro* editor);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    EditorDeMacro* m_editor;
};

class EditorDeMacro : public QPlainTextEdit {
    Q_OBJECT

public:
    explicit EditorDeMacro(QWidget* padre = nullptr);
    ~EditorDeMacro() override;

    void aplicarTema(const Tema& tema);

    // Lo que la macro declaró arriba, releído en cada cambio. Lo usa el
    // autocompletado para apagar lo que no puede pedir.
    const LoQuePide& loQuePide() const { return m_pide; }

    // Marca un error en una línea. Con línea 0 se quita la marca.
    void marcarError(int linea, const QString& porque);

    int anchoDelMargen() const;
    void pintarMargen(QPaintEvent* e);

    // Qué se ofrece al completar: los verbos de `lemon` -filtrados por lo que
    // la macro declaró- o la lista fija de Lua base.
    //
    // Es público porque es **lo que hay que poder comprobar**: que un verbo que
    // la macro no puede pedir sale marcado. Esa marca es la que convierte el
    // autocompletado en la explicación del modelo de permisos, y sin prueba se
    // cae sin que nadie se entere.
    QStringList loQueSeOfrece(bool trasLemonPunto) const;

signals:
    // Cambió lo que la macro declara. La pantalla de arriba lo enseña en llano.
    void permisosCambiaron(const LoQuePide& pide);
    // La revisión de sintaxis dijo algo. Con línea 0, compila.
    void revisionHecha(int linea, const QString& porque);

protected:
    void keyPressEvent(QKeyEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void focusInEvent(QFocusEvent* e) override;

private slots:
    void alCambiarElTexto();
    void alMoverElCursor();
    void revisarAhora();
    void meterLoElegido(const QString& que);

private:
    void repintarLoDeSiempre();
    QString palabraDelante() const;
    void abrirLaLista();


    ResaltadorLua* m_resaltador = nullptr;
    MargenDeLineas* m_margen = nullptr;
    QCompleter* m_lista = nullptr;
    QStringListModel* m_modelo = nullptr;

    QTimer* m_relojDeRevision = nullptr;
    QProcess* m_revisor = nullptr;

    LoQuePide m_pide;
    Tema m_tema;
    int m_lineaMala = 0;
    QString m_porqueMalo;
};

}  // namespace lemon
