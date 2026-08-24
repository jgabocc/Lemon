#include "Interprete.h"

#include <QElapsedTimer>
#include <QJsonArray>
#include <QRegularExpression>

#include "Verbos.h"
// Sin `lua.hpp` a proposito: envuelve las cabeceras en `extern "C"`, y aqui Lua
// esta compilado **como C++** para que un error suyo viaje como excepcion y no
// como `longjmp` por encima de nuestros destructores. Ver
// `third_party/lua/CMakeLists.txt`.
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"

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

// ── de Lua a JSON y al reves ────────────────────────────────────
//
// Lo que un verbo devuelve tiene que ser **una tabla de Lua usable**, no una
// cadena que la macro tenga que analizar. `lemon.search` devuelve una lista de
// tablas con `path`, `name`, `extension`, `size`; el ejemplo de §1 lo da por
// hecho y escribe `cosa.extension` sin mas.

void deJsonALua(lua_State* L, const QJsonValue& v);

void deJsonALua(lua_State* L, const QJsonValue& v) {
    switch (v.type()) {
        case QJsonValue::Bool:
            lua_pushboolean(L, v.toBool() ? 1 : 0);
            return;
        case QJsonValue::Double: {
            const double d = v.toDouble();
            // Un entero se devuelve como entero: `#lista` y `cosa.size` no
            // deberian salir con un `.0` colgando.
            if (d == qint64(d)) lua_pushinteger(L, lua_Integer(qint64(d)));
            else lua_pushnumber(L, d);
            return;
        }
        case QJsonValue::String: {
            const QByteArray u = v.toString().toUtf8();
            lua_pushlstring(L, u.constData(), size_t(u.size()));
            return;
        }
        case QJsonValue::Array: {
            const QJsonArray a = v.toArray();
            lua_createtable(L, a.size(), 0);
            int n = 1;
            for (const QJsonValue& x : a) {
                deJsonALua(L, x);
                lua_rawseti(L, -2, n++);   // Lua cuenta desde 1
            }
            return;
        }
        case QJsonValue::Object: {
            const QJsonObject o = v.toObject();
            lua_createtable(L, 0, o.size());
            for (auto it = o.begin(); it != o.end(); ++it) {
                const QByteArray k = it.key().toUtf8();
                deJsonALua(L, it.value());
                lua_setfield(L, -2, k.constData());
            }
            return;
        }
        default:
            lua_pushnil(L);
            return;
    }
}

QJsonValue deLuaAJson(lua_State* L, int donde, int hondura = 0) {
    // Una tabla que se apunta a si misma daria vueltas para siempre. Diez
    // niveles son mas de los que ningun argumento razonable necesita.
    if (hondura > 10) return QJsonValue();

    switch (lua_type(L, donde)) {
        case LUA_TNIL:
            return QJsonValue();
        case LUA_TBOOLEAN:
            return QJsonValue(lua_toboolean(L, donde) != 0);
        case LUA_TNUMBER:
            if (lua_isinteger(L, donde))
                return QJsonValue(double(lua_tointeger(L, donde)));
            return QJsonValue(lua_tonumber(L, donde));
        case LUA_TSTRING: {
            size_t largo = 0;
            const char* t = lua_tolstring(L, donde, &largo);
            return QJsonValue(QString::fromUtf8(t, int(largo)));
        }
        case LUA_TTABLE: {
            const int abs = lua_absindex(L, donde);
            // Si tiene parte de lista, se manda como lista; si no, como objeto.
            const lua_Integer cuantos = luaL_len(L, abs);
            if (cuantos > 0) {
                QJsonArray a;
                for (lua_Integer n = 1; n <= cuantos; ++n) {
                    lua_rawgeti(L, abs, n);
                    a.append(deLuaAJson(L, -1, hondura + 1));
                    lua_pop(L, 1);
                }
                return a;
            }
            QJsonObject o;
            lua_pushnil(L);
            while (lua_next(L, abs) != 0) {
                if (lua_type(L, -2) == LUA_TSTRING)
                    o.insert(QString::fromUtf8(lua_tostring(L, -2)),
                             deLuaAJson(L, -1, hondura + 1));
                lua_pop(L, 1);
            }
            return o;
        }
        default:
            // Funciones, hilos y punteros no viajan. Un verbo que reciba uno se
            // encuentra un nulo y Lemon dira que le falta un argumento.
            return QJsonValue();
    }
}

// La cerradura que hay detras de cada verbo.
//
// Todas son la misma: empaqueta lo que le pasaron, se lo da al cartero, y
// devuelve lo que conteste. Ninguna **hace** nada, y esa es la regla que
// gobierna toda la subfase: el interprete pide, Lemon hace.
//
// **Aqui dentro hay objetos de C++ vivos cuando se llama a `luaL_error`**, y eso
// solo es seguro porque Lua se compila **como C++**: el error sale como
// excepcion y los destructores corren. Compilado como C saldria con `longjmp`
// por encima de estos marcos, que es comportamiento indefinido -y se veia como
// una caida del proceso una de cada tres veces-. La razon entera esta en
// `third_party/lua/CMakeLists.txt`; si alguien vuelve a compilar Lua como C,
// esto deja de ser correcto.
int llamarAlVerbo(lua_State* L) {
    Interprete* yo = elDueno(L);
    const char* nombre = lua_tostring(L, lua_upvalueindex(1));
    if (!yo || !nombre) return luaL_error(L, "este verbo no lleva a ninguna parte");

    const DefinicionVerbo* d = buscarVerbo(QString::fromLatin1(nombre));
    if (!d) return luaL_error(L, "«%s» no es un verbo", nombre);

    const int cuantos = lua_gettop(L);
    if (cuantos < d->minimo)
        return luaL_error(L, "a «%s» le faltan argumentos", d->nombre);
    if (cuantos > d->maximo)
        return luaL_error(L, "a «%s» le sobran argumentos", d->nombre);

    QJsonObject argumentos;
    for (int n = 1; n <= cuantos; ++n)
        argumentos.insert(QString::number(n), deLuaAJson(L, n));

    QJsonValue valor;
    QString porque;
    const bool bien = yo->pedirAlOtroLado(QString::fromLatin1(d->nombre),
                                          argumentos, &valor, &porque);
    if (!bien) {
        const QByteArray u = porque.toUtf8();
        return luaL_error(L, "%s", u.constData());
    }

    deJsonALua(L, valor);
    return 1;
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

void Interprete::establecerCartero(Cartero c) {
    m_cartero = std::move(c);
    montarLaTablaLemon();
}

bool Interprete::pedirAlOtroLado(const QString& verbo,
                                 const QJsonObject& argumentos, QJsonValue* valor,
                                 QString* porque) {
    if (!m_cartero) {
        if (porque) *porque = QStringLiteral("no hay nadie al otro lado");
        return false;
    }
    return m_cartero(verbo, argumentos, valor, porque);
}

// La tabla `lemon`: lo unico que la macro puede tocar.
//
// Sale del catalogo, no de una lista escrita aqui: un verbo nuevo en
// `Verbos.cpp` aparece solo, con su alias en espanol, y la prueba que compara el
// conjunto entero se entera sin que nadie la toque.
void Interprete::montarLaTablaLemon() {
    if (!m_L) return;

    lua_createtable(m_L, 0, int(catalogoDeVerbos().size()) * 2);
    for (const DefinicionVerbo& d : catalogoDeVerbos()) {
        // El nombre canonico va en la cerradura: es lo que viaja por la
        // tuberia, escriba la macro el ingles o el alias.
        lua_pushstring(m_L, d.nombre);
        lua_pushcclosure(m_L, llamarAlVerbo, 1);
        lua_setfield(m_L, -2, d.nombre);

        lua_pushstring(m_L, d.nombre);
        lua_pushcclosure(m_L, llamarAlVerbo, 1);
        lua_setfield(m_L, -2, d.alias);
    }

    // ── y las familias, con punto ───────────────────────────────
    //
    // `lemon.db.query` ademas de `lemon.db_query`. Es como esta escrito en
    // `MACROS.md` y como lo escribe cualquiera que venga de otro lenguaje;
    // tener las dos formas cuesta una tabla y evita que la documentacion y el
    // codigo digan cosas distintas, que es lo que pasaba.
    //
    // **La lista es explicita a proposito.** Partir por el primer guion bajo
    // convertiria `add_favorite` en `lemon.add.favorite`, que no significa
    // nada.
    static const char* const kFamilias[] = {"api", "db"};
    for (const char* familia : kFamilias) {
        const QByteArray prefijo = QByteArray(familia) + '_';
        lua_newtable(m_L);
        bool hayAlguno = false;
        for (const DefinicionVerbo& d : catalogoDeVerbos()) {
            const QByteArray nombre(d.nombre);
            if (!nombre.startsWith(prefijo)) continue;
            hayAlguno = true;
            lua_pushstring(m_L, d.nombre);
            lua_pushcclosure(m_L, llamarAlVerbo, 1);
            lua_setfield(m_L, -2, nombre.mid(prefijo.size()).constData());
        }
        if (hayAlguno) {
            lua_setfield(m_L, -2, familia);
        } else {
            lua_pop(m_L, 1);
        }
    }

    lua_setglobal(m_L, "lemon");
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

Interprete::Resultado Interprete::revisar(const QString& fuente) {
    Resultado r;
    if (!m_L) {
        r.porque = QStringLiteral("no se pudo montar el interprete");
        return r;
    }

    const QByteArray codigo = fuente.toUtf8();

    // Las dos formas, igual que `correr`: si no vale como programa, se prueba
    // como expresion. Si no, `2+2` saldria marcado como error de sintaxis en un
    // editor donde `2+2` es una macro valida.
    bool compilo = luaL_loadbuffer(m_L, codigo.constData(), size_t(codigo.size()),
                                   "=macro") == LUA_OK;
    QString primerFallo;
    if (!compilo) {
        primerFallo = QString::fromUtf8(lua_tostring(m_L, -1));
        lua_pop(m_L, 1);
        const QByteArray comoExpresion = "return " + codigo;
        compilo = luaL_loadbuffer(m_L, comoExpresion.constData(),
                                  size_t(comoExpresion.size()), "=macro") == LUA_OK;
    }

    // Y se tira lo compilado. Aqui no se llama a `lua_pcall`.
    lua_pop(m_L, 1);

    r.bien = compilo;
    if (compilo) return r;

    // Se cuenta el fallo **como programa**, que es donde estan las lineas de
    // verdad: el de la expresion siempre dice «linea 1».
    r.porque = primerFallo;
    static const QRegularExpression deLinea(QStringLiteral("^macro:(\\d+): "));
    const QRegularExpressionMatch m = deLinea.match(r.porque);
    if (m.hasMatch()) {
        r.linea = m.captured(1).toInt();
        r.porque = r.porque.mid(m.capturedLength());
    }
    return r;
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
