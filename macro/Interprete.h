// El intérprete de macros, encerrado.
//
// Lua se eligió por una razón concreta (`MACROS.md` §3): es el único que se
// puede **quitar cosas**. Un intérprete arranca con la tabla de globales vacía
// si uno quiere, y dentro va exactamente lo que se decida. Una macro no puede
// llegar a donde no la dejamos porque **no existe el camino**, no porque lo
// vigilemos.
//
// Los verbos salen del catálogo (`Verbos.h`) y **ninguno hace nada**: cada uno
// empaqueta lo que le pasaron y se lo da al cartero. El intérprete pide; Lemon
// hace (`MACROS.md` §4).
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
// The verbs come from the catalogue (`Verbos.h`) and **none of them does
// anything**: each one packs up what it was given and hands it to the postman.
// The interpreter asks; Lemon does (`MACROS.en.md` §4).
#pragma once

#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

#include <atomic>
#include <functional>

struct lua_State;

namespace lemon {

class Interprete {
public:
    // Lo que lleva una peticion al otro lado y trae la respuesta.
    //
    // **El interprete pide; Lemon hace** (`MACROS.md` §4). Ningun verbo toca el
    // disco desde aqui: manda la peticion por la tuberia, Lemon la ejecuta y
    // contesta. Que esto sea una funcion que se enchufa desde fuera es lo que
    // permite probar los verbos sin levantar un proceso, y lo que deja claro que
    // el interprete no sabe hacer nada por si mismo.
    //
    // Devuelve false si el verbo fallo; entonces `porque` dice por que, y la
    // macro lo recibe como un error de Lua que puede atrapar con `pcall`.
    using Cartero = std::function<bool(const QString& verbo,
                                       const QJsonObject& argumentos,
                                       QJsonValue* valor, QString* porque)>;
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

    // Solo mirar si compila. **No ejecuta ni una linea.**
    //
    // Es lo que el editor necesita mientras alguien escribe: un error de
    // sintaxis se ve antes de ejecutar, no despues. Compila y tira lo
    // compilado; `luaL_loadbuffer` no corre nada, asi que revisar una macro que
    // borra el disco es tan inofensivo como leerla.
    //
    // ── EN ──────────────────────────────────────────────────────────────────
    // Only check whether it compiles. **It runs not one line.**
    Resultado revisar(const QString& fuente);

    // Desde otro hilo, mientras corre. Es lo que hace Escape.
    void pedirQuePare();

    // Quien lleva las peticiones al otro lado. Sin cartero, la tabla `lemon`
    // no se monta: un interprete sin nadie al otro lado no tiene verbos, que es
    // exactamente lo que era la subfase 2.1.
    void establecerCartero(Cartero c);

    // El tope. Treinta minutos de fábrica (`MACROS.md` §11.3): un bucle
    // infinito con la ventana cerrada es un proceso que se queda ahí para
    // siempre.
    void establecerTope(int segundos);

    // Lo que le dan a la macro **desde fuera**, antes de arrancarla.
    //
    // Sale en Lua como `lemon.input` —y como `lemon.entrada`—, una tabla con lo
    // que le pusieron. La usa un flujo: un paso puede llevar
    // `{{tasa.bs_venta}}` en uno de sus valores, y la macro que lo recibe se
    // encuentra el numero ya puesto.
    //
    // **No es un verbo**: no pide nada, no sale de ningun sitio y no hace falta
    // permiso para leerla. Es un argumento, como los de cualquier programa.
    void establecerEntrada(const QJsonObject& que);
    int tope() const { return m_topeSegundos; }

    // **Solo para el canario de la prueba.**
    //
    // Una prueba de seguridad que nunca se ha visto fallar no es una prueba. Con
    // esto se mete un global de más a mano, se comprueba que la prueba lo caza
    // por su nombre, y se retira.
    void meterUnGlobalDeMasParaElCanario(const QString& nombre);

    // Lo llama cada verbo. Publico porque la cerradura de Lua es una
    // funcion libre: no hay clase por la que colarse.
    bool pedirAlOtroLado(const QString& verbo, const QJsonObject& argumentos,
                         QJsonValue* valor, QString* porque);

private:
    friend void seMiraSiHayQueParar(lua_State*, void*);

    void encerrar();
    void montarLaTablaLemon();
    // Lo de Lemon Pie: `case`, `step`, `expected`, `actual` y las aserciones,
    // que van en el entorno y no dentro de `lemon` porque un archivo de Lemon
    // Pie **es** un caso de prueba y no habla de otra cosa.
    void montarLoDeLemonPie();

    lua_State* m_L = nullptr;
    Cartero m_cartero;
    std::atomic<bool> m_parar{false};
    std::atomic<bool> m_seAgoto{false};
    qint64 m_cuandoEmpezo = 0;
    int m_topeSegundos = 30 * 60;
    QJsonObject m_entrada;
};

}  // namespace lemon
