// Una petición se define **por partes**, no escribiéndola entera.
//
// ── por qué ─────────────────────────────────────────────────────────────────
//
// Hasta ahora una petición se creaba escribiendo el bloque completo en un cuadro
// de texto: la línea del verbo, luego las cabeceras, luego una línea en blanco,
// luego el cuerpo. Eso es un archivo con otro nombre: obliga a saberse un
// formato antes de poder mandar nada, y una cabecera mal escrita es una línea
// más entre otras diez.
//
// Aquí cada cosa tiene su sitio —dirección, verbo, parámetros, cabeceras,
// autenticación, galletas y cuerpo— y **se ve lo que hay**.
//
// ── y lo que no se guarda aquí ──────────────────────────────────────────────
//
// **Ni una contraseña, ni un token, ni un JWT.** Lo que se escribe es el
// *nombre* de la credencial; el valor vive en el Almacén de Windows y se
// resuelve en el proceso que sale, que es el único que llega a verlo. Una
// casilla que aceptara el valor lo dejaría escrito en la configuración, que es
// exactamente lo que las reglas 6 y 7 impiden.
//
// ── los parámetros y la dirección son la misma cosa ─────────────────────────
//
// Lo que va detrás de `?` en la dirección son los parámetros. Se enseñan en
// filas para poder tocarlos de uno en uno, y al guardar se vuelven a montar en
// la dirección: no son dos sitios donde escribir lo mismo, es el mismo dato
// visto de dos formas.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// A request is defined **in parts**, not by typing the whole thing.
//
// Until now a request was created by typing the complete block into a text box:
// the verb line, then headers, then a blank line, then the body. That is a file
// by another name: it makes you learn a format before you can send anything, and
// a misspelt header is one line among ten.
//
// Here each thing has its place —address, verb, parameters, headers,
// authentication, cookies and body— and you can see what is there.
//
// **No password, token or JWT is stored here.** What you type is the *name* of
// the credential; the value lives in the Windows Credential Store and is
// resolved in the process that goes out, which is the only one that sees it.
//
// What follows `?` in the address *is* the parameters: they are shown as rows so
// they can be edited one at a time, and put back together on save. Not two
// places to write the same thing — the same thing seen two ways.
#pragma once

#include <QWidget>

#include "lemon/Peticiones.h"
#include "lemon/Theme.h"

class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QStackedLayout;

namespace lemon {

class ParesEditables;
class Segmentado;

class EditorDePeticion : public QWidget {
    Q_OBJECT

public:
    explicit EditorDePeticion(QWidget* padre = nullptr);

    void aplicarTema(const Tema& t);

    // Abre una petición para editarla. Una vacía es una nueva.
    void establecer(const Peticion_API& cual);
    // Lo que hay escrito ahora mismo, montado.
    Peticion_API loQueHay() const;

    QSize sizeHint() const override;

signals:
    // Probar **no guarda**: es lo que deja escribir una petición sin dejar a
    // medias una que no funciona entre las que sí.
    void probarPedido(const Peticion_API& cual);
    void guardarPedido(const Peticion_API& cual);
    void cancelado();

private:
    void construir();
    void ponerLaPagina(const QString& cual);

    Tema m_tema;
    QString m_idOriginal;   // el nombre con el que se abrió, para renombrar

    QLineEdit* m_nombre = nullptr;
    Segmentado* m_verbo = nullptr;
    QLineEdit* m_direccion = nullptr;
    Segmentado* m_secciones = nullptr;
    QStackedLayout* m_paginas = nullptr;

    ParesEditables* m_parametros = nullptr;
    ParesEditables* m_cabeceras = nullptr;
    ParesEditables* m_galletas = nullptr;
    QPlainTextEdit* m_cuerpo = nullptr;

    Segmentado* m_tipoDeAuth = nullptr;
    QLineEdit* m_credencial = nullptr;

    QPushButton* m_probar = nullptr;
    QPushButton* m_guardar = nullptr;
    QPushButton* m_cancelar = nullptr;
};

}  // namespace lemon
