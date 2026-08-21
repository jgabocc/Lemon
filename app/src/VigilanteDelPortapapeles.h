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

    // ¿La aplicación que copió esto pidió que no se apunte? Público para poder
    // comprobarlo desde las pruebas.
    static bool esReservado();

private slots:
    void alCambiarElPortapapeles();

private:
    Portapapeles& m_donde;
    QString m_loNuestro;
    bool m_enMarcha = false;
};

}  // namespace lemon
