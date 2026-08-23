// El intérprete de macros, encerrado.
//
// Lua se eligió por una razón concreta (`MACROS.md` §3): es el único que se
// puede **quitar cosas**. Un intérprete arranca con la tabla de globales vacía
// si uno quiere, y dentro va exactamente lo que se decida. Una macro no puede
// llegar a donde no la dejamos porque **no existe el camino**, no porque lo
// vigilemos.
//
// Aquí no hay ni un verbo todavía: eso es la subfase 2.2. Lo que hay es el
// encierro, la cuenta atrás y la forma de cortar.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The macro interpreter, shut in.
//
// Lua was chosen for one concrete reason (`MACROS.en.md` §3): it is the only one
// you can **take things away from**. An interpreter starts with an empty table
// of globals if you want it to, and exactly what you decide goes inside. A macro
// cannot get to where we did not let it because **the path does not exist**, not
// because we are watching it.
//
// There is not one verb here yet: that is subphase 2.2. What there is, is the
// shutting in, the countdown and the way to cut it.
#pragma once

#include <QString>
#include <QStringList>
#include <atomic>

struct lua_State;

namespace lemon {

class Interprete {
public:
    // Cómo acabó una macro.
    struct Resultado {
        bool bien = false;
        // Lo que devolvió, ya como texto. Una macro que suma números devuelve
        // el número; es lo que se enseña en la ventana.
        QString valor;
        QString porque;   // por qué falló, en la lengua de Lua
        int linea = 0;    // en qué línea de la macro, si se sabe
        qint64 ms = 0;
        bool cortada = false;      // alguien pidió que parase
        bool seAgotoElTiempo = false;
    };

    Interprete();
    ~Interprete();

    Interprete(const Interprete&) = delete;
    Interprete& operator=(const Interprete&) = delete;

    bool vale() const { return m_L != nullptr; }

    // Los nombres que hay en la tabla de globales, ordenados.
    //
    // Se preguntan al intérprete ya montado, no se recitan de una lista: es lo
    // único que dice lo que de verdad quedó dentro. La prueba compara este
    // conjunto entero con el suyo, así que un nombre de más la hace fallar
    // aunque a nadie se le hubiera ocurrido buscarlo.
    QStringList globales() const;

    // Correr una macro. Bloquea hasta que termine, la corten o se le acabe el
    // tiempo.
    Resultado correr(const QString& fuente);

    // Desde otro hilo, mientras corre. Es lo que hace Escape.
    void pedirQuePare();

    // El tope. Treinta minutos de fábrica (`MACROS.md` §11.3): un bucle
    // infinito con la ventana cerrada es un proceso que se queda ahí para
    // siempre.
    void establecerTope(int segundos);
    int tope() const { return m_topeSegundos; }

    // **Solo para el canario de la prueba.**
    //
    // Una prueba de seguridad que nunca se ha visto fallar no es una prueba. Con
    // esto se mete un global de más a mano, se comprueba que la prueba lo caza
    // por su nombre, y se retira.
    void meterUnGlobalDeMasParaElCanario(const QString& nombre);

private:
    friend void seMiraSiHayQueParar(lua_State*, void*);

    void encerrar();

    lua_State* m_L = nullptr;
    std::atomic<bool> m_parar{false};
    std::atomic<bool> m_seAgoto{false};
    qint64 m_cuandoEmpezo = 0;
    int m_topeSegundos = 30 * 60;
};

}  // namespace lemon
