// Lo que no debería salir de un equipo, reconocido antes de guardarlo.
//
// El énfasis es **impedir, no anotar**. La auditoría es forense y llega tarde;
// Lemon está en el camino y puede evitar que algo entre siquiera a la cola del
// portapapeles.
//
// **Se evalúa en memoria y antes de encolar.** Lo que se bloquea no llega a
// ninguna estructura de Lemon, así que tampoco puede acabar en ningún sitio por
// accidente.
//
// De fábrica **no hay nada encendido**. Quien lo encienda sabe lo que enciende.
//
// ── por qué los patrones se declaran fuera ──────────────────────────────────
//
// Los que vienen de serie son los que **no dependen del país**: una tarjeta de
// crédito con su dígito de control, un IBAN, y las claves de servicios
// conocidos. Los documentos nacionales no: cada país tiene el suyo y no vamos a
// perseguirlos uno a uno metiéndolos en el código. Se declaran en la política,
// por expresión regular, que es donde una empresa puede poner el suyo sin
// esperar a una versión nueva.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// What should not leave a machine, recognised before it is stored.
//
// The emphasis is on **preventing, not recording**. Auditing is forensic and
// arrives late; Lemon is on the path and can stop something entering the
// clipboard queue at all.
//
// **Evaluated in memory and before queueing.** What is blocked never reaches any
// of Lemon's structures, so it cannot end up anywhere by accident.
//
// Nothing is on by default.
#pragma once

#include <QList>
#include <QRegularExpression>
#include <QString>

namespace lemon {

// Un patrón con nombre. El nombre es para el registro; **nunca se le enseña a
// quien copió**: decirle «esto parece una tarjeta» le confirma lo que hay.
struct PatronReservado {
    QString nombre;              // "credit-card", "iban", "aws-key"…
    QRegularExpression expresion;
    bool conLuhn = false;        // además del patrón, el dígito de control
    bool deLaPolitica = false;   // lo puso la empresa, no viene de serie
};

class PatronesReservados {
public:
    // Los de serie: los que no dependen del país.
    static QList<PatronReservado> losDeSerie();

    // Los que declara la política, leídos de su clave. Formato:
    //     nombre=expresión;nombre=expresión
    static QList<PatronReservado> losDeLaPolitica(const QString& declarados);

    void establecerPatrones(const QList<PatronReservado>& cuales) {
        m_patrones = cuales;
    }
    const QList<PatronReservado>& patrones() const { return m_patrones; }

    void establecerEncendido(bool si) { m_encendido = si; }
    bool encendido() const { return m_encendido; }

    // Qué patrón reconoce este texto, o vacío si ninguno.
    //
    // Se para en el primero que casa: saber **cuántos** no cambia lo que se
    // hace, y recorrerlos todos sobre un texto de diez megas cuesta.
    QString queReconoce(const QString& texto) const;

    // El dígito de control de una tarjeta. Un número de dieciséis cifras que no
    // lo cumple **no es una tarjeta**, y marcarlo sería enseñar a la gente a no
    // hacer caso de los avisos.
    static bool cumpleLuhn(const QString& digitos);

private:
    QList<PatronReservado> m_patrones;
    bool m_encendido = false;
};

}  // namespace lemon
