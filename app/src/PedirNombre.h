// Pedir el nombre de la carpeta nueva, y nada más.
//
// ── por qué existe ──────────────────────────────────────────────────────────
//
// «Nueva carpeta con Lemon» creaba la carpeta y se iba: la dejaba llamada
// «Nueva carpeta» y al Explorador enseñándola con el nombre seleccionado, para
// que quien la pidió terminara de escribirlo allí. Es un paso de más y no se
// entiende: se pide una carpeta a Lemon y Lemon te devuelve al Explorador a
// medio hacer.
//
// ── por qué no es la ventana de Lemon ───────────────────────────────────────
//
// Porque para esto no hace falta ni el índice, ni la bandeja, ni el atajo: se
// pide un nombre, se crea la carpeta y se sale. Arrancar Lemon entero para eso
// serían segundos de espera **y** un escaneo empezando por detrás, justo en el
// momento en que alguien solo quería una carpeta.
//
// Así que es una ventana suya, chica, con la paleta y las medidas de Lemon —la
// rodaja, el mismo cristal, la misma tipografía— y con las teclas de siempre:
// Enter crea, Escape se va sin hacer nada.
//
// Lo que se puede escribir **no** lo decide esto: lo dice
// `Acciones::porQueNoValeEseNombre`, que vive aparte y se comprueba sin abrir
// ninguna ventana.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Asks for the new folder's name, and nothing else.
//
// "New folder with Lemon" used to create the folder and leave, named "New
// folder", with Explorer showing it with the name selected so that whoever
// asked would finish typing it there. That is one step too many and it does not
// read: you ask Lemon for a folder and Lemon hands you back to Explorer
// half-way through.
//
// It is its own small window and not Lemon's, because this needs no index, no
// tray and no shortcut: a name is asked for, the folder is made, and it is
// over. Starting the whole of Lemon for that would be seconds of waiting *and*
// a disk scan starting behind it, right when somebody only wanted a folder.
#pragma once

#include <QWidget>

#include "lemon/Theme.h"

class QLineEdit;

namespace lemon {

class PedirNombre : public QWidget {
    Q_OBJECT

public:
    // `dentroDe` es la carpeta donde se hizo clic derecho.
    explicit PedirNombre(const QString& dentroDe, QWidget* padre = nullptr);

    void aplicarTema(const Tema& tema);

    // Lo que hay escrito ahora mismo, tal cual.
    QString nombre() const;

    // Se coloca donde esté el cursor y se pone delante con el nombre elegido.
    void abrir();

signals:
    // Se creó, con su ruta. Detrás de esto no queda nada que hacer.
    void creada(const QString& ruta);
    // Se fue sin crear nada.
    void cancelada();

protected:
    void paintEvent(QPaintEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;

private:
    // Mira lo escrito y crea. Si no vale, lo dice y se queda.
    void intentarCrear();
    // El aviso de debajo del campo, o vacío si no hay nada que decir.
    void decir(const QString& queja);

    QString m_dentroDe;
    Tema m_tema = Tema::oscuro();
    QLineEdit* m_campo = nullptr;
    QString m_queja;
};

}  // namespace lemon
