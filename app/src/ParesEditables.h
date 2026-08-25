// Filas de «nombre: valor» que se editan a mano: parámetros, cabeceras, galletas.
//
// ── por qué hace falta ──────────────────────────────────────────────────────
//
// Una petición se definía escribiéndola entera en un cuadro de texto, con su
// sintaxis: la línea del verbo, luego las cabeceras, luego una línea en blanco,
// luego el cuerpo. Eso es un archivo con otro nombre, y obliga a saberse un
// formato antes de poder mandar nada.
//
// Aquí cada cosa tiene su casilla. Y lo que importa: **se ve lo que hay**. En un
// bloque de texto, una cabecera mal escrita es una línea más entre otras diez;
// en filas, está la que está.
//
// ── la fila vacía del final ─────────────────────────────────────────────────
//
// Siempre hay una fila en blanco esperando, y al escribir en ella aparece otra
// debajo. Sin eso haría falta un botón de «añadir» que es un paso de más para lo
// que se hace todo el rato.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Rows of "name: value" edited by hand: parameters, headers, cookies.
//
// A request used to be defined by typing the whole thing into a text box with
// its own syntax — the verb line, then headers, then a blank line, then the
// body. That is a file by another name, and it makes you learn a format before
// you can send anything.
//
// Here each thing has its own box, and **you can see what is there**: in a block
// of text a misspelt header is one line among ten; in rows, it is the row it is.
//
// There is always an empty row waiting at the end, and typing into it grows
// another one below. Without that you need an "add" button, which is one step
// too many for something done all the time.
#pragma once

#include <QList>
#include <QPair>
#include <QWidget>

#include "lemon/Theme.h"

class QLineEdit;
class QVBoxLayout;

namespace lemon {

class ParesEditables : public QWidget {
    Q_OBJECT

public:
    explicit ParesEditables(QWidget* padre = nullptr);

    void aplicarTema(const Tema& t);

    // Lo que hay dentro, en el orden en que se ve. Las filas sin nombre no
    // cuentan: una casilla de valor sin su nombre no es nada que mandar.
    QList<QPair<QString, QString>> pares() const;
    void establecer(const QList<QPair<QString, QString>>& cuales);

    // Para que los casos de prueba puedan señalar una fila concreta.
    void establecerPrefijoDeNombres(const QString& prefijo);

    QSize sizeHint() const override;

signals:
    void cambiaron();

private:
    struct Fila {
        QWidget* caja = nullptr;
        QLineEdit* nombre = nullptr;
        QLineEdit* valor = nullptr;
    };

    void anadirFila(const QString& nombre, const QString& valor);
    void rehacerNombresDeObjeto();
    // Si la última fila ya tiene algo, nace otra debajo.
    void cuidarLaUltima();

    Tema m_tema;
    QVBoxLayout* m_columna = nullptr;
    QList<Fila> m_filas;
    QString m_prefijo;
};

}  // namespace lemon
