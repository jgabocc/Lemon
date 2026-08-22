// El portapapeles de Lemon: lo que has copiado, a mano.
//
// Windows solo recuerda lo último. Aquí se guardan las últimas quince cosas que
// copiaste, se recorren con las flechas y se pega la que quieras sin volver a
// buscarla.
//
// Dos clases de elementos, y la diferencia importa:
//
//   - **Lo normal** se va cayendo. Copiar algo nuevo empuja a los demás y el
//     decimosexto se pierde. Vive mientras Lemon esté abierto y no se escribe
//     en ningún sitio.
//   - **Lo fijado** no se cae ni se pierde: se guarda con el resto de tus cosas
//     y sigue ahí mañana. Es para lo que se pega cien veces al día.
//
// Que lo normal no se guarde en disco es a propósito. Por un portapapeles pasan
// contraseñas, y guardar eso en un archivo es una responsabilidad que nadie ha
// pedido. Lo que se queda es lo que tú marcas a mano.
// ── EN ─────────────────────────────────────────────────────────────────────
// Lemon's clipboard: what you have copied, by hand.
//
// Windows only remembers the last thing. Here the last fifteen things you copied
// are kept, you walk them with the arrows and paste the one you want without
// looking for it again.
//
// Two kinds of item, and the difference matters:
//
//   - **Ordinary ones** fall off the end. Copying something new pushes the rest
//     down and the sixteenth is lost. It lives while Lemon is open and is not
//     written anywhere.
//   - **Pinned ones** neither fall off nor get lost: they are kept with the rest of
//     your things and are still there tomorrow. They are for what you paste a
//     hundred times a day.
//
// Ordinary items not being written to disk is deliberate. Passwords go through a
// clipboard, and keeping that in a file is a responsibility nobody asked for. What
// stays is what you mark by hand.
#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>

namespace lemon {

class Indice;

struct Copiado {
    qint64 id = 0;
    QString texto;
    // Si es una captura, dónde quedó el archivo. La imagen **no** se guarda
    // aquí: se deja en un archivo y se lleva la ruta, que es lo que la lista
    // necesita para enseñarla y lo único que hace falta recordar.
    QString captura;
    bool fijado = false;
    QDateTime cuando;

    bool esCaptura() const { return !captura.isEmpty(); }

    // Lo que se lee en la lista: la primera línea, y sin espacios de sobra.
    QString comoSeLee() const;
    // "3 líneas · 1,2 kB" — para saber qué hay sin tener que abrirlo.
    QString deQueTamano() const;
    bool operator==(const Copiado& otro) const { return id == otro.id; }
};

class Portapapeles : public QObject {
    Q_OBJECT

public:
    // Cuántas cosas sin fijar se recuerdan. Las fijadas no cuentan aquí.
    static constexpr int kCuantasSeRecuerdan = 15;

    explicit Portapapeles(QObject* padre = nullptr);

    // Lo fijado se lee y se guarda aquí. Sin índice, funciona igual pero no
    // sobrevive al cierre.
    void usarElIndice(Indice* indice);

    // Algo nuevo. Devuelve false si no se guardó: vacío, repetido de lo último,
    // o igual que algo que ya estaba (en cuyo caso sube arriba del todo).
    bool anadir(const QString& texto);

    // Una captura recién hecha. Nunca se repite con nada: dos capturas
    // parecidas son dos.
    bool anadirCaptura(const QString& ruta, int ancho, int alto);

    // Lo de arriba primero: primero lo fijado, después lo demás por lo reciente.
    QList<Copiado> todo() const;
    int cuantos() const { return m_cosas.size(); }

    const Copiado* porId(qint64 id) const;

    // Fijar y soltar. Lo fijado se guarda; soltarlo lo devuelve a la cola de lo
    // que se cae, en el sitio que le toque por su fecha.
    bool fijar(qint64 id, bool fijado);

    // Cambiar el texto de uno. Es lo que permite copiar algo, completarlo, y
    // pegar lo completo.
    bool cambiar(qint64 id, const QString& texto);

    bool quitar(qint64 id);
    void vaciar();          // lo fijado también

signals:
    void cambio();
    // Ha entrado algo nuevo, no una repetición ni un cambio de orden. Es lo que
    // hace que Lemon lo diga y se vaya.
    void llegoAlgo(bool esImagen);

private:
    void hacerSitio();
    void guardarLoFijado();
    void leerLoFijado();

    QList<Copiado> m_cosas;
    qint64 m_siguienteId = 1;
    Indice* m_indice = nullptr;
};

}  // namespace lemon
