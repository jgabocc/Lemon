// La pestaña Macros de la configuración: la lista y el editor.
//
// `MACROS.md` §8: «una pestaña nueva, Macros, junto a las cinco que ya hay. La
// lista, qué permisos tiene cada una, un botón para editarla y otro para
// quitarla», y «al crear una, un editor sencillo dentro de Lemon: el texto,
// resaltado, y un botón de probar que la ejecuta sin guardarla».
//
// El editor no está aquí: está en `EditorDeMacro`, que es lo bastante grande
// para vivir solo. Esto es lo que lo rodea —la lista, el nombre, el alias, la
// línea que dice qué permisos se han entendido y el botón de probar—.
//
// **Probar no guarda.** Es lo que hace que se pueda escribir una macro sin dejar
// a medias una que no funciona entre las que sí.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The Macros tab in the settings: the list and the editor.
//
// `MACROS.en.md` §8. The editor itself is not here: it is in `EditorDeMacro`,
// which is big enough to live on its own. This is what surrounds it —the list,
// the name, the alias, the line saying which permissions were understood, and
// the try button—.
//
// **Trying does not save.**
#pragma once

#include <QWidget>

#include "Guardadas.h"
#include "lemon/Theme.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QStackedLayout;
class QVBoxLayout;

namespace lemon {

class BotonAccion;
class Pastilla;
class EditorDeMacro;
class Indice;

class PanelDeMacros : public QWidget {
    Q_OBJECT

public:
    explicit PanelDeMacros(Indice* indice = nullptr, QWidget* padre = nullptr);

    void aplicarTema(const Tema& t);
    void recargar();

    int cuantas() const { return m_macros.size(); }
    bool editando() const;

    QSize sizeHint() const override;

signals:
    // Probar sin guardar: quien tiene el puente de macros la ejecuta.
    void probarPedido(const QString& fuente);
    // Algo cambió en el disco: la ventana vuelve a buscar.
    void cambiaron();

private:
    void construir();
    void abrirEditor(const Macro& cual);
    void cerrarEditor();
    void guardar();
    void quitar(const QString& id);
    void repintarLaLista();
    void repintarElEstado();

    Indice* m_indice = nullptr;
    Tema m_tema;

    QStackedLayout* m_capas = nullptr;

    // La lista
    QWidget* m_hojaLista = nullptr;
    QVBoxLayout* m_filas = nullptr;
    // Los dos que llevan la accion que se espera: van rellenos, y los demas no.
    Pastilla* m_nueva = nullptr;
    QPushButton* m_guardar = nullptr;
    QList<Macro> m_macros;

    // El editor
    QWidget* m_hojaEditor = nullptr;
    QLineEdit* m_nombre = nullptr;
    QLineEdit* m_alias = nullptr;
    EditorDeMacro* m_editor = nullptr;
    QLabel* m_estadoPermisos = nullptr;
    QLabel* m_estadoSintaxis = nullptr;
    QString m_idEditando;   // vacío si es nueva
    int m_lineaMala = 0;
    QString m_porqueMalo;
};

}  // namespace lemon
