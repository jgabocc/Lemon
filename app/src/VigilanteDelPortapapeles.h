// Se entera de lo que copias.
//
// Ctrl+C sigue haciendo lo de siempre; esto solo mira lo que quedó puesto y lo
// añade a la lista de Lemon. Windows avisa cuando el portapapeles cambia, así
// que no hay que preguntar cada poco ni gastar nada en reposo.
//
// **Lo que una aplicación marca como reservado no se guarda.** Los gestores de
// contraseñas ponen una señal en el portapapeles para decir «esto no lo apuntes
// en ningún historial»; Windows la respeta en el suyo y Lemon la respeta en el
// suyo. Sin eso, la primera contraseña que copiaras se quedaría en la lista a
// la vista de cualquiera que abriera el portapapeles de Lemon.
#pragma once

#include <QObject>
#include <QString>

#include "lemon/PatronesReservados.h"

namespace lemon {

class Portapapeles;

class VigilanteDelPortapapeles : public QObject {
    Q_OBJECT

public:
    explicit VigilanteDelPortapapeles(Portapapeles& donde, QObject* padre = nullptr);

    void arrancar();
    void parar();
    bool enMarcha() const { return m_enMarcha; }

    // Lo que Lemon acaba de poner él mismo en el portapapeles para pegarlo.
    //
    // Sin esto, pegar desde la lista volvería a meter lo mismo en la lista y
    // subiría solo hasta arriba cada vez que se usa.
    void loPusimosNosotros(const QString& texto);

    // Los patrones que no deben entrar a la cola. **Se evalúan en memoria y
    // antes de encolar**: lo que se bloquea no llega a ninguna estructura de
    // Lemon, así que tampoco puede acabar en ningún sitio por accidente.
    void establecerPatrones(const PatronesReservados& cuales) {
        m_patrones = cuales;
    }
    // Y si además de no encolarlo se apunta que pasó.
    void establecerAuditar(bool si) { m_auditar = si; }

    // ¿La aplicación que copió esto pidió que no se apunte? Público para poder
    // comprobarlo desde las pruebas.
    static bool esReservado();

    // ¿Lo que se va a guardar es el valor de una credencial que Lemon conoce?
    // Si lo es, **no entra en absoluto**: ni se encola, ni se apunta.
    bool llevaUnaCredencial(const QString& texto) const;

signals:
    // Se bloqueó algo. Lemon lo dice **en el pie**, en lenguaje llano y **sin
    // nombrar el patrón**: decirle a quien copió «esto parece una tarjeta» le
    // confirma lo que hay. Sin avisos del sistema (regla 4).
    void seBloqueo();

private slots:
    void alCambiarElPortapapeles();

private:
    Portapapeles& m_donde;
    QString m_loNuestro;
    bool m_enMarcha = false;
    PatronesReservados m_patrones;
    bool m_auditar = false;
};

}  // namespace lemon
