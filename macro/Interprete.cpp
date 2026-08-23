#include "Interprete.h"

#include <QElapsedTimer>
#include <QRegularExpression>

#include "lua.hpp"

namespace lemon {
namespace {

// Cada cuántas instrucciones se mira si hay que parar.
//
// Mil es barato -no se nota en una macro que trabaja- y suficientemente fino:
// un bucle vacío da millones por segundo, así que Escape se atiende en el acto.
constexpr int kCadaCuantas = 1000;

// Lo que se abre. `os`, `io` y `package` no están, y esa es la mitad del asunto.
//
// De `base` se abre todo y después se quita lo que sobra: es más seguro que
// elegir a mano, porque una versión nueva de Lua que traiga un nombre más lo
// trae **dentro** de base y aquí se ve. La prueba compara el conjunto entero, y
// un nombre que aparezca sin que nadie lo decida la hace fallar.
const luaL_Reg kQueSeAbre[] = {
    {LUA_GNAME, luaopen_base},
    {LUA_TABLIBNAME, luaopen_table},
    {LUA_STRLIBNAME, luaopen_string},
    {LUA_MATHLIBNAME, luaopen_math},
    {nullptr, nullptr},
};

// Lo que se tira de `base` en cuanto está abierta.
//
//   load, loadstring   compilan cadenas en tiempo de ejecución. Es la vía obvia
//                      para traerse algo que no debería estar, y además es lo
//                      único que puede cargar **bytecode**, que es por donde se
//                      escapa de un intérprete de Lua cuando se escapa.
//   dofile, loadfile   leen del disco. Una macro no toca el disco: se lo pide a
//                      Lemon (`MACROS.md` §2, regla 2).
//   require            trae bibliotecas de fuera. `MACROS.md` §10: no hay.
//   print              escribe en una consola que aquí no existe. Lo que una
//                      macro dice sale por `lemon.say`, que llega en 2.2.
//   collectgarbage     deja parar y arrancar el recolector del proceso. No hace
//                      falta y sirve para colgarlo.
//   _G                 la propia tabla de globales, por su nombre. No abre
//                      ninguna puerta nueva, pero deja escribir en ella desde
//                      dentro y no hay razón para permitirlo.
//   warn               escribe por la salida de errores del proceso. Lo que una
//                      macro dice tiene que salir por NDJSON, que es el único
//                      canal que Lemon lee; un segundo camino por detrás es
//                      exactamente lo que no queremos. **Este no estaba en la
//                      lista y lo cazó la prueba**: Lua 5.4 lo trae en `base` y
//                      a nadie se le había ocurrido buscarlo, que es justo el
//                      motivo de comparar el conjunto entero y no ir nombre a
//                      nombre.
const char* const kQueSeTira[] = {
    "load", "loadstring", "dofile", "loadfile", "require", "print",
    "collectgarbage", "warn", "_G",
};

// Y esto de `string`, que es la pareja de `load`: vuelca una función a bytecode.
// Sin `load` no hay con qué volver a cargarlo, pero no pinta nada aquí.
const char* const kQueSeTiraDeString[] = {"dump"};

qint64 ahoraMs() {
    static QElapsedTimer reloj = [] {
        QElapsedTimer t;
        t.start();
        return t;
    }();
    return reloj.elapsed();
}

Interprete* elDueno(lua_State* L) {
    return *static_cast<Interprete**>(lua_getextraspace(L));
}

}  // namespace

// El gancho: cada mil instrucciones mira si alguien pidió parar o si se acabó
// el tiempo. Es lo que hace que un bucle infinito se pueda cortar.
void seMiraSiHayQueParar(lua_State* L, void*) {
    Interprete* yo = elDueno(L);
    if (!yo) return;

    if (yo->m_parar.load(std::memory_order_relaxed)) {
        luaL_error(L, "la macro se corto");
        return;
    }
    if (yo->m_topeSegundos > 0
        && ahoraMs() - yo->m_cuandoEmpezo > qint64(yo->m_topeSegundos) * 1000) {
        yo->m_seAgoto.store(true, std::memory_order_relaxed);
        luaL_error(L, "la macro llevaba demasiado tiempo corriendo");
    }
}

namespace {
void ganchoDeLua(lua_State* L, lua_Debug*) { seMiraSiHayQueParar(L, nullptr); }
}  // namespace

Interprete::Interprete() {
    m_L = luaL_newstate();
    if (!m_L) return;
    *static_cast<Interprete**>(lua_getextraspace(m_L)) = this;
    encerrar();
}

Interprete::~Interprete() {
    if (m_L) lua_close(m_L);
}

void Interprete::encerrar() {
    for (const luaL_Reg* l = kQueSeAbre; l->func; ++l) {
        luaL_requiref(m_L, l->name, l->func, 1);
        lua_pop(m_L, 1);
    }

    for (const char* que : kQueSeTira) {
        lua_pushnil(m_L);
        lua_setglobal(m_L, que);
    }

    lua_getglobal(m_L, LUA_STRLIBNAME);
    if (lua_istable(m_L, -1)) {
        for (const char* que : kQueSeTiraDeString) {
            lua_pushnil(m_L);
            lua_setfield(m_L, -2, que);
        }
    }
    lua_pop(m_L, 1);
}

QStringList Interprete::globales() const {
    QStringList fuera;
    if (!m_L) return fuera;

    lua_rawgeti(m_L, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS);
    lua_pushnil(m_L);
    while (lua_next(m_L, -2) != 0) {
        if (lua_type(m_L, -2) == LUA_TSTRING)
            fuera.append(QString::fromUtf8(lua_tostring(m_L, -2)));
        lua_pop(m_L, 1);
    }
    lua_pop(m_L, 1);
    fuera.sort();
    return fuera;
}

void Interprete::pedirQuePare() { m_parar.store(true, std::memory_order_relaxed); }

void Interprete::establecerTope(int segundos) { m_topeSegundos = segundos; }

void Interprete::meterUnGlobalDeMasParaElCanario(const QString& nombre) {
    if (!m_L) return;
    lua_pushboolean(m_L, 1);
    lua_setglobal(m_L, nombre.toUtf8().constData());
}

Interprete::Resultado Interprete::correr(const QString& fuente) {
    Resultado r;
    if (!m_L) {
        r.porque = QStringLiteral("no se pudo montar el interprete");
        return r;
    }

    m_parar.store(false, std::memory_order_relaxed);
    m_seAgoto.store(false, std::memory_order_relaxed);
    m_cuandoEmpezo = ahoraMs();

    const QByteArray codigo = fuente.toUtf8();

    // Primero como expresión, y si no compila, como programa.
    //
    // Es lo que hace la consola de Lua, y aquí importa: la macro que acepta esta
    // subfase es «una que solo suma números», y nadie escribe `return 2+2` para
    // eso. Escribe `2+2`.
    const QByteArray comoExpresion = "return " + codigo;
    bool compilo =
        luaL_loadbuffer(m_L, comoExpresion.constData(),
                        size_t(comoExpresion.size()), "=macro") == LUA_OK;
    if (!compilo) {
        lua_pop(m_L, 1);
        compilo = luaL_loadbuffer(m_L, codigo.constData(), size_t(codigo.size()),
                                  "=macro") == LUA_OK;
    }
    if (!compilo) {
        r.porque = QString::fromUtf8(lua_tostring(m_L, -1));
        lua_pop(m_L, 1);
        static const QRegularExpression deLinea(QStringLiteral("^macro:(\\d+): "));
        const QRegularExpressionMatch m = deLinea.match(r.porque);
        if (m.hasMatch()) {
            r.linea = m.captured(1).toInt();
            r.porque = r.porque.mid(m.capturedLength());
        }
        r.ms = ahoraMs() - m_cuandoEmpezo;
        return r;
    }

    // Cada macro corre en su propio entorno.
    //
    // Sin esto, `x = 1` escribe en la tabla de globales compartida y se lo
    // encuentra la macro siguiente. Hoy cada macro tiene su proceso y no habría
    // pasado nunca, pero eso es una casualidad de cómo está montado, no una
    // garantía: aquí lo es. Lo cazó la prueba.
    //
    // El entorno nuevo es una tabla vacía que **mira** a los globales para leer
    // -así `math.floor` sigue estando- y se los queda para escribir. Al acabar
    // se tira con lo que la macro dejara dentro.
    lua_newtable(m_L);
    lua_newtable(m_L);
    lua_rawgeti(m_L, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS);
    lua_setfield(m_L, -2, "__index");
    lua_setmetatable(m_L, -2);
    if (lua_setupvalue(m_L, -2, 1) == nullptr) lua_pop(m_L, 1);

    lua_sethook(m_L, ganchoDeLua, LUA_MASKCOUNT, kCadaCuantas);
    const int salio = lua_pcall(m_L, 0, 1, 0);
    lua_sethook(m_L, nullptr, 0, 0);

    r.ms = ahoraMs() - m_cuandoEmpezo;
    r.cortada = m_parar.load(std::memory_order_relaxed);
    r.seAgotoElTiempo = m_seAgoto.load(std::memory_order_relaxed);

    if (salio != LUA_OK) {
        r.porque = lua_isstring(m_L, -1) ? QString::fromUtf8(lua_tostring(m_L, -1))
                                         : QStringLiteral("algo salio mal");
        lua_pop(m_L, 1);
        static const QRegularExpression deLinea(QStringLiteral("^macro:(\\d+): "));
        const QRegularExpressionMatch m = deLinea.match(r.porque);
        if (m.hasMatch()) {
            r.linea = m.captured(1).toInt();
            r.porque = r.porque.mid(m.capturedLength());
        }
        return r;
    }

    // Lo que devolvió, como texto. `nil` no es un resultado: es una macro que
    // hizo su trabajo y no tenía nada que decir.
    if (!lua_isnil(m_L, -1)) {
        if (lua_isstring(m_L, -1) || lua_isnumber(m_L, -1)) {
            r.valor = QString::fromUtf8(lua_tostring(m_L, -1));
        } else if (lua_isboolean(m_L, -1)) {
            r.valor = lua_toboolean(m_L, -1) ? QStringLiteral("true")
                                             : QStringLiteral("false");
        } else {
            r.valor = QString::fromUtf8(luaL_typename(m_L, -1));
        }
    }
    lua_pop(m_L, 1);
    r.bien = true;
    return r;
}

}  // namespace lemon
