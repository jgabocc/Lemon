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
#include <QTimer>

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

    // ── esperar a que acabe de mirar ─────────────────────────────
    //
    // Mirar los patrones ya no pasa en el hilo de la ventana, así que entre
    // «se copió algo» y «está en la cola» hay un rato. Una prueba que compruebe
    // la cola justo después de copiar comprobaría el estado de antes.
    //
    // Solo para pruebas: en la ventana nadie espera, que es de lo que va esto.
    bool esperarAQueAcabe(int topeMs = 5000);
    bool mirando() const {
        return m_mirando > 0 || (m_espera && m_espera->isActive());
    }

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

    // Lo que se mira **fuera del hilo de la ventana**: los patrones y las
    // credenciales. Devuelve el nombre de lo que reconoció, o vacío.
    struct LoQueSalio {
        QString reconocido;
        bool esUnaCredencial = false;
    };
    LoQueSalio mirarLoQueCuesta(const QString& texto) const;
    // Y lo que se hace con el resultado, ya de vuelta en el hilo de la ventana.
    void conLoQueSalio(const QString& texto, const LoQueSalio& salio);

    // Cuántas miradas hay en marcha, y cuál es la última: si mientras se mira
    // una llega otra copia, la de antes ya no vale. Encolar la vieja pondría en
    // la lista algo que ya no está en el portapapeles.
    int m_mirando = 0;
    quint64 m_cual = 0;

signals:
    // Se bloqueó algo. Lemon lo dice **en el pie**, en lenguaje llano y **sin
    // nombrar el patrón**: decirle a quien copió «esto parece una tarjeta» le
    // confirma lo que hay. Sin avisos del sistema (regla 4).
    void seBloqueo();

private slots:
    void alCambiarElPortapapeles();

private:
    // Lo que se hace de verdad cuando el portapapeles cambió, un rato después.
    void mirarLoCopiado();

    // ── por qué un rato después ─────────────────────────────────────────
    //
    // **El portapapeles de Windows es de uno a la vez.** Quien lo lee lo abre, y
    // mientras lo tiene abierto nadie más puede escribir en él: al que lo
    // intenta le falla y no le dice nada. Eso es lo que rompía el «Copiar ruta»
    // del menú del botón derecho de otros programas mientras Lemon estaba
    // abierto.
    //
    // Y el aviso de que cambió llega **en el peor momento**: cuando quien acaba
    // de copiar todavía puede estar terminando. Abrirlo justo ahí es pelearse
    // con él por algo que se puede mirar medio segundo después igual de bien.
    //
    // Así que se espera un poco y se mira una sola vez. Si en ese rato llegan
    // tres copias más —lo normal al arrastrar con el ratón— la espera se reinicia
    // y se mira solo la última, que es la que está puesta.
    QTimer* m_espera = nullptr;

    Portapapeles& m_donde;
    QString m_loNuestro;
    bool m_enMarcha = false;
    PatronesReservados m_patrones;
    bool m_auditar = false;
};

}  // namespace lemon
