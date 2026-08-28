// Quien tumba el navegador cuando nadie le habla.
//
// ── por qué hace falta, además de cerrar bien ───────────────────────────────
//
// Porque cerrar bien solo funciona si se llega a cerrar. Un navegador olvidado
// **no es basura parada**: sigue cargando páginas, ejecutando temporizadores y
// gastando datos, y no se ve, porque puede no tener ventana.
//
// Esto pasó de verdad: veinte corridas dejaron cuatrocientos noventa y ocho
// procesos vivos gastando datos durante horas. La jaula de Windows arregla el
// caso de que este proceso muera; **no arregla que este proceso siga vivo y se
// olvide del navegador** —una macro colgada en un bucle de Lua, un paso que
// espera algo que no llega, alguien que dejó el ayudante abierto y se fue—.
//
// ── por qué en su propio hilo ───────────────────────────────────────────────
//
// Porque el hilo principal está bloqueado esperando: al enchufe, al proceso de
// la macro, a que aparezca un elemento. Un vigilante que comparta hilo con lo
// que vigila no vigila nada — se entera de que hay que actuar justo cuando ya
// hay alguien actuando.
//
// Este hilo no toca nada del navegador salvo una cosa, y la más bruta: le dice
// al sistema que vacíe la jaula. No hay estado compartido que sincronizar.
//
// ── y por qué dispara `TerminateJobObject` y no `CloseHandle` ───────────────
//
// Porque el asa la cierra el hilo principal al terminar, y cerrarla dos veces
// es un error. `TerminateJobObject` mata lo que hay dentro y **deja el asa
// válida**, así que los dos caminos pueden pasar sin pisarse.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Who takes the browser down when nobody is talking to it.
//
// Closing properly only works if closing is reached. A forgotten browser is not
// idle rubbish: it keeps loading pages, running timers and burning data, and it
// is invisible because it may have no window. That happened — twenty runs left
// four hundred and ninety-eight processes alive for hours.
//
// It runs on its own thread because the main thread is blocked waiting. A
// watchdog sharing a thread with what it watches is not watching.
#pragma once

#include <QThread>

#include <atomic>
#include <functional>

namespace lemon {

class Centinela : public QThread {
public:
    Centinela();
    ~Centinela() override;

    Centinela(const Centinela&) = delete;
    Centinela& operator=(const Centinela&) = delete;

    // Empieza a contar. `queHacer` corre **en el hilo del centinela**, así que
    // no puede tocar nada de Qt que viva en el principal.
    void empezar(int cuantoAguantaMs, std::function<void()> queHacer);

    // «Alguien le habló». Se llama en cada cosa que se le pide al navegador, y
    // es barato a propósito: un entero atómico y nada más.
    void tocado();

    // Para y espera. Después de esto el centinela no dispara.
    void parar();

    // Si llegó a disparar. Es lo que permite que el siguiente verbo diga **por
    // qué** murió el navegador en vez de «se cerró la conexión», que no explica
    // nada a quien lo lee.
    bool loTumbo() const { return m_tumbado.load(std::memory_order_relaxed); }

    int cuantoAguanta() const { return m_cuantoAguanta; }

protected:
    void run() override;

private:
    std::atomic<qint64> m_ultimaVez{0};
    std::atomic<bool> m_parar{false};
    std::atomic<bool> m_tumbado{false};
    int m_cuantoAguanta = 0;
    std::function<void()> m_queHacer;
};

}  // namespace lemon
