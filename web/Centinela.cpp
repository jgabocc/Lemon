#include "Centinela.h"

#include <QDateTime>

namespace lemon {

namespace {

// Cada cuánto mira el reloj. Un segundo: la precisión no importa —lo que se
// vigila son minutos— y mirar más a menudo sería quemar un núcleo para no
// enterarse antes de nada.
constexpr int kCadaCuantoMira = 1000;

}  // namespace

Centinela::Centinela() = default;

Centinela::~Centinela() { parar(); }

void Centinela::empezar(int cuantoAguantaMs, std::function<void()> queHacer) {
    if (cuantoAguantaMs <= 0 || !queHacer) return;
    if (isRunning()) return;

    m_cuantoAguanta = cuantoAguantaMs;
    m_queHacer = std::move(queHacer);
    m_parar.store(false, std::memory_order_relaxed);
    m_tumbado.store(false, std::memory_order_relaxed);
    tocado();
    start();
}

void Centinela::tocado() {
    m_ultimaVez.store(QDateTime::currentMSecsSinceEpoch(), std::memory_order_relaxed);
}

void Centinela::parar() {
    m_parar.store(true, std::memory_order_relaxed);
    // Con margen sobre el intervalo: el hilo puede estar dentro de su espera.
    if (isRunning()) wait(kCadaCuantoMira * 3);
}

void Centinela::run() {
    for (;;) {
        // Se duerme a trocitos y no de una vez, para que `parar()` no tenga que
        // esperar un intervalo entero cada vez que se cierra el navegador. Se
        // cierra muchas veces —una por caso— y ese segundo se notaría.
        for (int esperado = 0; esperado < kCadaCuantoMira; esperado += 100) {
            if (m_parar.load(std::memory_order_relaxed)) return;
            msleep(100);
        }
        if (m_parar.load(std::memory_order_relaxed)) return;

        const qint64 desdeCuando = m_ultimaVez.load(std::memory_order_relaxed);
        if (QDateTime::currentMSecsSinceEpoch() - desdeCuando < m_cuantoAguanta) continue;

        // Se marca **antes** de disparar. Si se marcara después, el hilo
        // principal podría ver el navegador muerto sin saber quién lo mató, y
        // el mensaje volvería a ser «se cerró la conexión», que no dice nada.
        m_tumbado.store(true, std::memory_order_relaxed);
        m_queHacer();
        return;
    }
}

}  // namespace lemon
