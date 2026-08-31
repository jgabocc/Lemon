#include "lemon/Buscador.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QHash>
#include <QSet>

#include <algorithm>
#include <cstring>
#include <limits>

#include "lemon/Calculadora.h"
#include "lemon/Indice.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {

// El separador entre nombres dentro de cada bloque. Un salto de linea no puede
// aparecer en un nombre de Windows, asi que ninguna coincidencia se cuela de
// una fila a la siguiente.
constexpr char kSeparador = '\n';

// Cuantos candidatos se llevan a la base para acabar de puntuarlos. Se cogen
// bastantes mas de los que caben en pantalla, para que los desempates por uso
// puedan reordenarlos, pero no tantos como para que la consulta se note.
constexpr int kCandidatosAAfinar = 200;

// ── puntuacion ──────────────────────────────────────────────────────────────
// Coincidencia exacta > por el principio > por palabra > en cualquier parte.
constexpr int kPuntoExacta = 1000;
constexpr int kPuntoPrincipio = 800;
constexpr int kPuntoPalabra = 600;
constexpr int kPuntoNombre = 400;
constexpr int kPuntoRuta = 200;
constexpr int kPuntoContenido = 150;

// Desempates: por uso reciente y por frecuencia de apertura.
constexpr int kPuntoFavorito = 80;
constexpr int kPuntoPorApertura = 8;
constexpr int kAperturasQueCuentan = 20;

int puntosPorClase(Coincidencia c) {
    switch (c) {
        case Coincidencia::Exacta:         return kPuntoExacta;
        case Coincidencia::PorElPrincipio: return kPuntoPrincipio;
        case Coincidencia::PorPalabra:     return kPuntoPalabra;
        case Coincidencia::EnElNombre:     return kPuntoNombre;
        case Coincidencia::EnLaRuta:       return kPuntoRuta;
        case Coincidencia::EnElContenido:  return kPuntoContenido;
        case Coincidencia::Ninguna:        return 0;
    }
    return 0;
}

int puntosPorRecencia(const QDateTime& cuando) {
    if (!cuando.isValid()) return 0;
    const qint64 minutos = cuando.secsTo(QDateTime::currentDateTimeUtc()) / 60;
    if (minutos < 0) return 0;
    if (minutos < 60) return 120;          // la ultima hora
    if (minutos < 60 * 24) return 90;      // hoy
    if (minutos < 60 * 24 * 7) return 60;  // esta semana
    if (minutos < 60 * 24 * 30) return 30;
    return 0;
}

// A igualdad de todo lo demas, el nombre mas corto es el que se buscaba.
int puntosPorBrevedad(int largoNombre) { return qMax(0, 60 - largoNombre) / 2; }

// Y entre dos con el mismo nombre, gana el que esta menos enterrado.
//
// Buscando "kernel32.dll" hay ocho copias en cualquier Windows: la de
// System32, que es la que quiere el usuario, y siete escondidas en carpetas de
// respaldo con nombres larguisimos. Sin esto salian primero las de respaldo,
// porque todo lo demas empataba. Vale poco a proposito: desempata, no manda.
int puntosPorRutaCorta(int largoRuta) { return qMax(0, 120 - largoRuta) / 12; }

// ── lo que no puede entrar, sin llegar a construirlo ───────────────
//
// Buscar una sola letra casa con tres de cada cuatro archivos —607 370 de
// 785 665 con la `e`— y de todos ellos se ensenan cuarenta. Construir seiscientos
// mil candidatos para tirar todos menos doscientos era el gasto.
//
// Lo mas caro de un candidato es medir su ruta. Pero **lo que puede llegar a
// valer se sabe antes**: la clase la manda de largo —1000, 800, 600— y lo demas
// no pasa de cuarenta. Si ni con el mejor resto imaginable alcanza al peor de
// los guardados, no entra, y no hace falta medirle nada.
//
// Cuenta igual —el pie dice cuantas hay—, pero no se construye. Lo que sale en
// pantalla es exactamente lo mismo: esto no elige distinto, solo se ahorra
// preguntar por lo que ya no cabe.
constexpr int kTechoDelMerito = 30 + 10;  // brevedad y ruta corta, sus topes

int techoDeLaClase(int desdeEnNombre, int nAguja, int largoNombre) {
    if (desdeEnNombre != 0) return kPuntoPalabra;  // palabra o dentro del nombre
    return nAguja == largoNombre ? kPuntoExacta : kPuntoPrincipio;
}

size_t topeDeCandidatos(const Consulta& c) {
    return static_cast<size_t>(qMax(kCandidatosAAfinar, c.limite * 4));
}

bool esSeparadorDePalabra(char c) {
    return c == ' ' || c == '-' || c == '_' || c == '.' || c == '\\' || c == '/'
           || c == '(' || c == '[' || c == '{' || c == ',' || c == '+' || c == '&'
           || c == '@' || c == '#';
}

bool esSeparadorDePalabra(QChar c) {
    return c.isSpace() || esSeparadorDePalabra(c.toLatin1());
}

// ── palabras donde no hay espacios ───────────────────────────────────
//
// El orden de los resultados tiene cuatro niveles: exacta, por el principio,
// por palabra, y en cualquier parte. El tercero se apoya en que las palabras
// vienen separadas por algo —un espacio, un guión, un punto—.
//
// **En chino, japonés y coreano eso no existe.** Se escribe seguido, y no hay
// forma de saber dónde acaba una palabra sin un diccionario. Segmentar de
// verdad significa traerse una biblioteca entera —ICU, MeCab— y varios megas
// de datos, para mejorar un nivel de desempate de cuatro.
//
// **La decisión es no segmentar**, y está tomada a propósito, no por descuido:
// en esas escrituras el nivel «por palabra» no aplica, y una coincidencia en
// mitad del nombre cuenta como «en cualquier parte». Los otros tres niveles
// funcionan igual que en cualquier idioma.
//
// Lo que sí se hace, porque es gratis: **el cambio de escritura cuenta como
// frontera**. En «設定setup», buscar «setup» es empezar una palabra, aunque
// delante no haya ningún separador. Con eso se cubre el caso que de verdad
// aparece, que es un nombre mezclado.
bool esDeEscrituraSinEspacios(char32_t c) {
    // Los bloques donde se escribe seguido: kana y kanji japoneses, han chino,
    // hangul coreano, y los signos de puntuación que van con ellos.
    return (c >= 0x2E80 && c <= 0x9FFF)     // radicales, kana, han
           || (c >= 0xA960 && c <= 0xA97F)  // hangul jamo extendido
           || (c >= 0xAC00 && c <= 0xD7FF)  // hangul
           || (c >= 0xF900 && c <= 0xFAFF)  // han de compatibilidad
           || (c >= 0x20000 && c <= 0x3FFFF);  // han de los planos altos
}

// Dónde acaba la primera letra de un bloque de UTF-8.
qsizetype primerCorte(const QByteArray& datos) {
    if (datos.isEmpty()) return 0;
    const auto b0 = static_cast<unsigned char>(datos.at(0));
    qsizetype cuantos = 1;
    if (b0 >= 0xF0) cuantos = 4;
    else if (b0 >= 0xE0) cuantos = 3;
    else if (b0 >= 0xC0) cuantos = 2;
    return qMin(cuantos, datos.size());
}

// El carácter que hay justo antes de `pos`, en un bloque de UTF-8.
//
// Se anda hacia atrás hasta la cabecera de la letra, que son tres bytes como
// mucho. Solo se llama cuando ya hubo coincidencia, no en cada byte mirado.
char32_t letraDeAntes(const char* base, qsizetype pos, qsizetype inicio) {
    if (pos <= inicio) return 0;

    qsizetype i = pos - 1;
    while (i > inicio && (static_cast<unsigned char>(base[i]) & 0xC0) == 0x80) --i;

    const auto b0 = static_cast<unsigned char>(base[i]);
    const qsizetype cuantos = pos - i;
    if (b0 < 0x80) return b0;
    if (cuantos == 2) return ((b0 & 0x1Fu) << 6) | (static_cast<unsigned char>(base[i + 1]) & 0x3Fu);
    if (cuantos == 3)
        return ((b0 & 0x0Fu) << 12) | ((static_cast<unsigned char>(base[i + 1]) & 0x3Fu) << 6)
               | (static_cast<unsigned char>(base[i + 2]) & 0x3Fu);
    if (cuantos == 4)
        return ((b0 & 0x07u) << 18) | ((static_cast<unsigned char>(base[i + 1]) & 0x3Fu) << 12)
               | ((static_cast<unsigned char>(base[i + 2]) & 0x3Fu) << 6)
               | (static_cast<unsigned char>(base[i + 3]) & 0x3Fu);
    return b0;
}

// ¿Lo que hay en `pos` empieza palabra?
// La misma pregunta sobre un QString, para las aplicaciones, que son pocas y no
// pasan por el bloque de bytes.
bool empiezaPalabra(const QString& donde, int pos, const QString& aguja) {
    if (pos <= 0) return true;
    if (esSeparadorDePalabra(donde.at(pos - 1))) return true;
    if (aguja.isEmpty()) return false;
    return esDeEscrituraSinEspacios(donde.at(pos - 1).unicode())
           != esDeEscrituraSinEspacios(aguja.at(0).unicode());
}

bool empiezaPalabra(const char* base, qsizetype pos, qsizetype inicio,
                    char32_t primeraDeLaAguja) {
    if (pos <= inicio) return true;
    if (esSeparadorDePalabra(base[pos - 1])) return true;

    // Cambio de escritura: de china a latina o al revés.
    const char32_t antes = letraDeAntes(base, pos, inicio);
    return esDeEscrituraSinEspacios(antes)
           != esDeEscrituraSinEspacios(primeraDeLaAguja);
}

// Cuantos caracteres hay en un trozo de UTF-8, para poder decirle a la interfaz
// donde resaltar en caracteres y no en bytes.
int caracteresEn(const char* datos, int bytes) {
    int n = 0;
    for (int i = 0; i < bytes; ++i)
        if ((datos[i] & 0xC0) != 0x80) ++n;
    return n;
}

// ── comparacion con comodines ───────────────────────────────────────────────

// Compara un patron contra un texto, los dos plegados y en UTF-8. Es la misma
// semantica que GLOB: `*` vale por cualquier cosa —incluida ninguna— y `?` por
// un caracter, uno de verdad y no un byte, para que tambien valga con acentos.
bool encajaGlob(const char* p, int np, const char* t, int nt) {
    int ip = 0, it = 0;
    int estrella = -1, marca = 0;

    auto siguienteCaracter = [&](int desde) {
        int i = desde + 1;
        while (i < nt && (t[i] & 0xC0) == 0x80) ++i;
        return i;
    };

    while (it < nt) {
        if (ip < np && p[ip] == '?') {
            ++ip;
            it = siguienteCaracter(it);
        } else if (ip < np && p[ip] == t[it]) {
            ++ip;
            ++it;
        } else if (ip < np && p[ip] == '*') {
            estrella = ip++;
            marca = it;
        } else if (estrella >= 0) {
            ip = estrella + 1;
            marca = siguienteCaracter(marca);
            it = marca;
            if (marca >= nt && ip < np) {
                // No queda texto por probar: solo vale si lo que falta del
                // patron son asteriscos.
                while (ip < np && p[ip] == '*') ++ip;
                return ip == np;
            }
        } else {
            return false;
        }
    }
    while (ip < np && p[ip] == '*') ++ip;
    return ip == np;
}

// Casi todos los patrones que se escriben son de dos formas: `*.jpg` y
// `toll*`. Reconocerlas ahorra recorrer el patron con retroceso un millon de
// veces, que es de largo lo mas caro de una busqueda con comodines.
class Patron {
public:
    explicit Patron(const QByteArray& plegado) : m_patron(plegado) {
        const int estrellas = m_patron.count('*');
        const int interrogantes = m_patron.count('?');

        if (interrogantes == 0 && estrellas == 1) {
            if (m_patron.startsWith('*')) {
                m_forma = Forma::Sufijo;
                m_fijo = m_patron.mid(1);
            } else if (m_patron.endsWith('*')) {
                m_forma = Forma::Prefijo;
                m_fijo = m_patron.left(m_patron.size() - 1);
            }
        }
        if (m_forma != Forma::General && m_fijo.isEmpty()) m_forma = Forma::Todo;
        if (m_patron == "*") m_forma = Forma::Todo;
    }

    bool encaja(const char* texto, int largo) const {
        switch (m_forma) {
            case Forma::Todo:
                return true;
            case Forma::Sufijo:
                return largo >= m_fijo.size()
                       && std::memcmp(texto + largo - m_fijo.size(), m_fijo.constData(),
                                      static_cast<size_t>(m_fijo.size())) == 0;
            case Forma::Prefijo:
                return largo >= m_fijo.size()
                       && std::memcmp(texto, m_fijo.constData(),
                                      static_cast<size_t>(m_fijo.size())) == 0;
            case Forma::General:
                break;
        }
        return encajaGlob(m_patron.constData(), m_patron.size(), texto, largo);
    }

private:
    enum class Forma { General, Todo, Prefijo, Sufijo };
    QByteArray m_patron;
    QByteArray m_fijo;
    Forma m_forma = Forma::General;
};

// ── busqueda de texto ───────────────────────────────────────────────────────

// Busca la aguja dentro de un bloque, empezando en `desde`, y devuelve el
// desplazamiento o -1.
//
// Se hace a mano y no con QByteArray::indexOf porque aquella construye su
// tabla de saltos en cada llamada, y aqui se llama una vez por coincidencia:
// con cien mil coincidencias, construir la tabla cuesta mas que buscar.
// `memchr` va vectorizado y basta de sobra.
qsizetype buscarBytes(const char* base, qsizetype total, const QByteArray& aguja,
                      qsizetype desde, int ancla) {
    const int n = aguja.size();
    if (n == 0 || desde < 0 || desde + n > total) return -1;

    const char letra = aguja.constData()[ancla];
    const char* p = base + desde + ancla;
    // Ultima posicion en la que el ancla puede caer sin que la aguja se salga.
    const char* limite = base + total - n + ancla + 1;

    while (p < limite) {
        p = static_cast<const char*>(
            std::memchr(p, letra, static_cast<size_t>(limite - p)));
        if (!p) return -1;
        const char* inicio = p - ancla;
        if (std::memcmp(inicio, aguja.constData(), static_cast<size_t>(n)) == 0)
            return inicio - base;
        ++p;
    }
    return -1;
}

// Por que letra conviene empezar: la que menos veces sale en el bloque.
int anclaDe(const QByteArray& aguja, const quint32* frecuencia) {
    int mejor = 0;
    quint32 menos = std::numeric_limits<quint32>::max();
    for (int i = 0; i < aguja.size(); ++i) {
        const quint32 f = frecuencia[static_cast<uchar>(aguja.constData()[i])];
        if (f < menos) {
            menos = f;
            mejor = i;
        }
    }
    return mejor;
}

// ── los cajones ────────────────────────────────────────

// Tres letras y no cuatro, medido: con cuatro el cajon mas lleno baja del
// 21 % al 7 %, pero ocupa lo mismo y, una vez dentro de un cajon de treinta
// mil filas, comprobar el resto de lo escrito no cuesta nada. El cuarto no
// paga lo que ocupa.
constexpr int kLetrasDelCajon = 3;

// Tres bytes en un numero. El cajon es eso: no hay tabla de trozos ni
// diccionario, el trozo **es** la llave.
inline quint32 cajonDe(const char* p) {
    return (static_cast<quint32>(static_cast<uchar>(p[0])) << 16)
           | (static_cast<quint32>(static_cast<uchar>(p[1])) << 8)
           | static_cast<quint32>(static_cast<uchar>(p[2]));
}

// Un numero en siete bits por byte, con el ultimo marcando el final.
inline void apuntarVarint(QByteArray* donde, quint32 v) {
    while (v >= 0x80) {
        donde->append(static_cast<char>((v & 0x7F) | 0x80));
        v >>= 7;
    }
    donde->append(static_cast<char>(v));
}

inline quint32 leerVarint(const char*& p) {
    quint32 v = 0;
    int giro = 0;
    for (;;) {
        const auto b = static_cast<quint8>(*p++);
        v |= static_cast<quint32>(b & 0x7F) << giro;
        if (!(b & 0x80)) break;
        giro += 7;
    }
    return v;
}

}  // namespace

QString nombreDeGrupo(ClaseGrupo g) {
    switch (g) {
        case ClaseGrupo::Aplicaciones: return T(Txt::grupo_aplicaciones);
        case ClaseGrupo::Carpetas:     return T(Txt::grupo_carpetas);
        case ClaseGrupo::Archivos:     return T(Txt::grupo_archivos);
        case ClaseGrupo::Favoritos:    return T(Txt::grupo_favoritos);
        case ClaseGrupo::Recientes:    return T(Txt::grupo_recientes);
        case ClaseGrupo::Patron:       return T(Txt::grupo_patron_solo);
        case ClaseGrupo::Web:          return T(Txt::grupo_web);
        case ClaseGrupo::Cuenta:       return T(Txt::grupo_cuenta);
        case ClaseGrupo::Actividad:    return T(Txt::grupo_ultimo);
        case ClaseGrupo::Herramientas: return T(Txt::grupo_instalar);
        case ClaseGrupo::Portapapeles: return T(Txt::grupo_copiado);
        case ClaseGrupo::Destinos:     return T(Txt::grupo_destinos);
        case ClaseGrupo::Macros:       return T(Txt::grupo_macros);
        case ClaseGrupo::Tablas:       return T(Txt::grupo_tablas);
        case ClaseGrupo::Api:          return T(Txt::grupo_api);
        case ClaseGrupo::Consulta_SQL: return T(Txt::grupo_consulta);
        case ClaseGrupo::Flujos:       return T(Txt::grupo_flujos);
    }
    return {};
}

bool tieneComodines(const QString& texto) {
    return texto.contains(QLatin1Char('*')) || texto.contains(QLatin1Char('?'));
}

QList<Resultado> Resultados::enOrden() const {
    QList<Resultado> todo;
    for (const Grupo& g : grupos) todo.append(g.filas);
    return todo;
}

// ── carga ───────────────────────────────────────────────────────────────────

Buscador::Buscador(Indice& indice) : m_indice(indice) {}
Buscador::~Buscador() = default;

int Buscador::enMemoria() const { return static_cast<int>(m_filas.size()); }

bool Buscador::recargar() {
    m_nombres.clear();
    m_carpetas.clear();
    m_tramosCarpeta.clear();
    m_filas.clear();
    m_porCarpeta.clear();
    m_porId.clear();
    m_usos.clear();
    m_cargado = false;
    m_sucio = false;
    if (!m_indice.estaAbierto()) return false;

    m_usos = m_indice.usos();

    const qint64 cuantos = m_indice.estado().elementos();
    if (cuantos > 0) {
        m_nombres.reserve(static_cast<qsizetype>(qMin<qint64>(cuantos, 8000000) * 28));
        m_filas.reserve(static_cast<size_t>(cuantos));
        m_porId.reserve(static_cast<int>(qMin<qint64>(cuantos, 8000000)));
    }

    // Las filas llegan agrupadas por carpeta, asi que casi siempre la carpeta
    // es la misma que la de la fila anterior. Recordar la ultima evita plegar
    // la ruta setecientas mil veces, que es lo que de verdad cuesta.
    QString ultimaCarpeta;
    quint32 ultimoIndice = 0;
    bool hayUltima = false;

    // El nombre ya viene plegado de la base: plegarlo aqui otra vez seria
    // repetir un trabajo que ya esta hecho.
    const bool ok = m_indice.recorrerParaBuscar([&](const Indice::FilaParaBuscar& f) {
        const QByteArray nombre = f.nombrePlegado.toUtf8();

        if (!hayUltima || f.carpeta != ultimaCarpeta) {
            ultimaCarpeta = f.carpeta;
            ultimoIndice = indiceDeCarpeta(plegar(f.carpeta).toUtf8());
            hayUltima = true;
        }

        Fila fila;
        fila.id = f.id;
        fila.tamano = f.tamano;
        fila.nombreDesde = static_cast<quint32>(m_nombres.size());
        fila.nombreLargo = static_cast<quint32>(nombre.size());
        fila.carpeta = ultimoIndice;
        fila.esCarpeta = f.esCarpeta ? 1 : 0;

        m_nombres.append(nombre);
        m_nombres.append(kSeparador);
        m_porId.insert(f.id, static_cast<quint32>(m_filas.size()));
        m_filas.push_back(fila);
    });

    recontarBytes();
    rehacerLosCajones();
    m_cargado = ok;
    return ok;
}

void Buscador::adoptarLaCopiaDe(Buscador& otro) {
    // Todo lo que arma `recargar`, y nada más. La referencia al índice se
    // queda como está —cada buscador tiene la suya— y lo aprendido sobre
    // permisos tampoco viaja: es caché caliente del que está en uso.
    m_usos = std::move(otro.m_usos);
    m_nombres = std::move(otro.m_nombres);
    m_carpetas = std::move(otro.m_carpetas);
    std::copy(std::begin(otro.m_frecNombres), std::end(otro.m_frecNombres),
              std::begin(m_frecNombres));
    std::copy(std::begin(otro.m_frecCarpetas), std::end(otro.m_frecCarpetas),
              std::begin(m_frecCarpetas));
    m_porCarpeta = std::move(otro.m_porCarpeta);
    m_porId = std::move(otro.m_porId);
    m_tramosCarpeta = std::move(otro.m_tramosCarpeta);
    m_filas = std::move(otro.m_filas);
    m_cajones = std::move(otro.m_cajones);
    m_cajonesCarpeta = std::move(otro.m_cajonesCarpeta);
    m_cargado = otro.m_cargado;

    // Y la copia recién puesta está limpia por definición: lo sucio de antes se
    // quedó en la copia vieja, que ya no está.
    m_sucio = false;
}

// Apuntar un nombre en cada uno de sus cajones.
//
// Un nombre entra **una vez** en cada cajon suyo aunque lleve el trozo dos
// veces: `mmm` lleva `mm` dos veces y saldria repetido al buscar. Como las
// filas se apuntan en orden creciente, basta mirar la ultima del cajon.
void Buscador::apuntarEnCajones(QHash<quint32, Cajon>* donde, quint32 cual,
                                const char* texto, int largo) {
    if (largo < kLetrasDelCajon) return;
    for (int i = 0; i + kLetrasDelCajon <= largo; ++i) {
        Cajon& c = (*donde)[cajonDe(texto + i)];
        if (c.cuantas > 0 && c.ultima == cual) continue;
        apuntarVarint(&c.apuntes, cual - c.ultima);
        c.ultima = cual;
        ++c.cuantas;
    }
}

const Buscador::Cajon* Buscador::cajonMasChico(const QHash<quint32, Cajon>& donde,
                                               const QByteArray& aguja,
                                               bool* nada) {
    *nada = false;
    const int nAguja = aguja.size();
    if (nAguja < kLetrasDelCajon || donde.isEmpty()) return nullptr;

    // De todos los cajones que lo escrito obliga a mirar, el mas chico: los
    // demas solo pueden quitar, nunca anadir. Es la idea que ya habia —empezar
    // por la letra menos corriente— pero con trozos de tres, que descartan de
    // verdad: la `g` de `garita` esta en medio disco, `rit` no.
    const Cajon* elegido = nullptr;
    for (int i = 0; i + kLetrasDelCajon <= nAguja; ++i) {
        const auto it = donde.constFind(cajonDe(aguja.constData() + i));
        // Si un trozo no lo lleva nadie, no hay nada que casar: se acaba sin
        // tocar una sola linea. Escribir mal es el caso rapido.
        if (it == donde.constEnd()) {
            *nada = true;
            return nullptr;
        }
        if (!elegido || it->cuantas < elegido->cuantas) elegido = &*it;
    }
    return elegido;
}

// El cajon mas chico de un patron con comodines.
//
// Entre comodin y comodin hay trozos literales, y un nombre que encaje tiene que
// llevarlos **todos**. Asi que cualquiera de ellos sirve para descartar, y sirve
// el mas selectivo de todos: `*.exe` lleva `.exe` y ese cajon son los
// ejecutables del disco, no el disco.
//
// `?` corta el trozo igual que `*` —vale por una letra cualquiera—, pero lo de
// los lados sigue teniendo que estar.
const Buscador::Cajon* Buscador::cajonDeUnPatron(const QByteArray& plegado,
                                                 bool* nada) const {
    *nada = false;
    const Cajon* elegido = nullptr;

    int desde = 0;
    const int n = plegado.size();
    for (int i = 0; i <= n; ++i) {
        const bool corta = i == n || plegado[i] == '*' || plegado[i] == '?';
        if (!corta) continue;
        const int largo = i - desde;
        if (largo >= kLetrasDelCajon) {
            bool nadaAqui = false;
            const Cajon* c = cajonMasChico(m_cajones, plegado.mid(desde, largo),
                                           &nadaAqui);
            // Un trozo que no lleva ningun nombre: no encaja nada, y se sabe
            // sin mirar una sola fila.
            if (nadaAqui) {
                *nada = true;
                return nullptr;
            }
            if (c && (!elegido || c->cuantas < elegido->cuantas)) elegido = c;
        }
        desde = i + 1;
    }
    return elegido;
}

void Buscador::rehacerLosCajones() {
    m_cajones.clear();
    const char* base = m_nombres.constData();
    for (size_t i = 0; i < m_filas.size(); ++i) {
        const Fila& f = m_filas[i];
        apuntarEnCajones(&m_cajones, static_cast<quint32>(i),
                         base + f.nombreDesde, static_cast<int>(f.nombreLargo));
    }

    m_cajonesCarpeta.clear();
    const char* deCarpetas = m_carpetas.constData();
    for (size_t i = 0; i < m_tramosCarpeta.size(); ++i) {
        const Tramo& t = m_tramosCarpeta[i];
        apuntarEnCajones(&m_cajonesCarpeta, static_cast<quint32>(i),
                         deCarpetas + t.desde, static_cast<int>(t.largo));
    }
}

// El recuento de bytes de cada bloque, para saber por que letra conviene
// empezar a buscar cada consulta.
void Buscador::recontarBytes() {
    std::memset(m_frecNombres, 0, sizeof(m_frecNombres));
    for (char b : m_nombres) ++m_frecNombres[static_cast<uchar>(b)];
    std::memset(m_frecCarpetas, 0, sizeof(m_frecCarpetas));
    for (char b : m_carpetas) ++m_frecCarpetas[static_cast<uchar>(b)];
}

quint32 Buscador::indiceDeCarpeta(const QByteArray& plegada) {
    const auto encontrada = m_porCarpeta.constFind(plegada);
    if (encontrada != m_porCarpeta.constEnd()) return *encontrada;

    Tramo t;
    t.desde = static_cast<quint32>(m_carpetas.size());
    t.largo = static_cast<quint32>(plegada.size());
    m_carpetas.append(plegada);
    m_carpetas.append(kSeparador);

    for (char b : plegada) ++m_frecCarpetas[static_cast<uchar>(b)];

    const auto indice = static_cast<quint32>(m_tramosCarpeta.size());
    apuntarEnCajones(&m_cajonesCarpeta, indice, m_carpetas.constData() + t.desde,
                     static_cast<int>(t.largo));
    m_tramosCarpeta.push_back(t);
    m_porCarpeta.insert(plegada, indice);
    return indice;
}

// ── al dia sin volver a cargarlo todo ───────────────────────────────────────

void Buscador::anadirEntrada(const Entrada& e) {
    if (!m_cargado || e.id == 0) return;
    // Si ya estaba, se quita primero: asi no se cuenta dos veces.
    quitarEntrada(e.id);

    const QByteArray nombre = plegar(e.nombre).toUtf8();

    Fila f;
    f.id = e.id;
    f.tamano = e.tamano;
    f.nombreDesde = static_cast<quint32>(m_nombres.size());
    f.nombreLargo = static_cast<quint32>(nombre.size());
    f.carpeta = indiceDeCarpeta(plegar(e.carpetaContenedora()).toUtf8());
    f.esCarpeta = e.esCarpeta() ? 1 : 0;

    m_nombres.append(nombre);
    m_nombres.append(kSeparador);
    m_porId.insert(e.id, static_cast<quint32>(m_filas.size()));
    apuntarEnCajones(&m_cajones, static_cast<quint32>(m_filas.size()),
                     nombre.constData(), static_cast<int>(nombre.size()));
    m_filas.push_back(f);

    for (char b : nombre) ++m_frecNombres[static_cast<uchar>(b)];
}

void Buscador::quitarEntrada(qint64 id) {
    const auto donde = m_porId.constFind(id);
    if (donde == m_porId.constEnd()) return;
    if (*donde < m_filas.size()) m_filas[*donde].viva = 0;
    m_porId.remove(id);
}

// ── recogida de candidatos: todo en memoria, sin tocar la base ──────────────

int Buscador::largoDeLaRuta(const Fila& f) const {
    return static_cast<int>(m_tramosCarpeta[f.carpeta].largo) + 1
           + static_cast<int>(f.nombreLargo);
}

Buscador::Cosecha::Cosecha(size_t tope) : m_tope(qMax<size_t>(tope, 1)) {
    m_mejores.reserve(m_tope + 1);
}

void Buscador::Cosecha::anadir(const Candidato& c, bool esCarpeta) {
    if (esCarpeta) ++m_carpetas; else ++m_archivos;

    // Monticulo de minimos por puntuacion preliminar: en la cima esta siempre
    // el peor de los guardados, que es con el unico que hay que comparar.
    const auto peorPrimero = [](const Candidato& a, const Candidato& b) {
        return a.preliminar > b.preliminar;
    };

    if (m_mejores.size() < m_tope) {
        m_mejores.push_back(c);
        std::push_heap(m_mejores.begin(), m_mejores.end(), peorPrimero);
        return;
    }
    if (c.preliminar <= m_mejores.front().preliminar) return;

    std::pop_heap(m_mejores.begin(), m_mejores.end(), peorPrimero);
    m_mejores.back() = c;
    std::push_heap(m_mejores.begin(), m_mejores.end(), peorPrimero);
}

Buscador::Candidato Buscador::candidatoDe(size_t fila, qsizetype pos, int nAguja,
                                          char32_t primeraDeLaAguja) const {
    const char* base = m_nombres.constData();
    const Fila& f = m_filas[fila];
    const auto inicio = static_cast<qsizetype>(f.nombreDesde);
    const int largoNombre = static_cast<int>(f.nombreLargo);

    Candidato c;
    c.fila = static_cast<quint32>(fila);
    c.largoEnNombre = nAguja;
    c.desdeEnNombre = static_cast<qint32>(pos - inicio);

    if (c.desdeEnNombre == 0 && nAguja == largoNombre)
        c.como = Coincidencia::Exacta;
    else if (c.desdeEnNombre == 0)
        c.como = Coincidencia::PorElPrincipio;
    else if (empiezaPalabra(base, pos, inicio, primeraDeLaAguja))
        c.como = Coincidencia::PorPalabra;
    else
        c.como = Coincidencia::EnElNombre;

    c.preliminar = puntosPorClase(c.como) + puntosPorBrevedad(largoNombre)
                   + puntosPorRutaCorta(largoDeLaRuta(f));
    return c;
}

// ── buscar yendo al cajon, sin recorrer el bloque ──────────────────
//
// Devuelve `false` cuando no se puede —menos de tres letras— y entonces se
// recorre el bloque entero, como siempre. Devuelve `true` cuando lo ha
// atendido, **incluso si no encontro nada**: que un trozo de lo escrito no
// exista en ningun nombre es una respuesta, y de las mas rapidas.
bool Buscador::porLosCajones(const QByteArray& aguja, Cosecha* cosecha,
                             std::vector<bool>* yaVistas) const {
    const int nAguja = aguja.size();
    bool nada = false;
    const Cajon* elegido = cajonMasChico(m_cajones, aguja, &nada);
    if (nada) return true;
    if (!elegido) return false;

    const char* base = m_nombres.constData();
    const int ancla = anclaDe(aguja, m_frecNombres);
    const char32_t primeraDeLaAguja = letraDeAntes(aguja.constData(),
                                                  primerCorte(aguja), 0);

    const char* p = elegido->apuntes.constData();
    const char* finApuntes = p + elegido->apuntes.size();
    quint32 fila = 0;
    while (p < finApuntes) {
        fila += leerVarint(p);
        if (fila >= m_filas.size()) break;
        const Fila& f = m_filas[fila];
        // Lo que se borro deja su apunte hasta la siguiente carga entera, igual
        // que deja su nombre en el bloque.
        if (!f.viva) continue;

        // El cajon dice que este nombre lleva **el trozo**; falta ver si lleva
        // lo escrito entero, y donde. Se mira solo dentro de este nombre.
        const auto inicio = static_cast<qsizetype>(f.nombreDesde);
        const qsizetype rel = buscarBytes(base + inicio,
                                          static_cast<qsizetype>(f.nombreLargo),
                                          aguja, 0, ancla);
        if (rel < 0) continue;

        if (yaVistas) (*yaVistas)[fila] = true;
        if (cosecha->lleno()
            && techoDeLaClase(static_cast<int>(rel), nAguja,
                              static_cast<int>(f.nombreLargo))
                       + puntosPorBrevedad(static_cast<int>(f.nombreLargo))
                       + kTechoDelMerito
                   <= cosecha->peor()) {
            cosecha->soloContar(f.esCarpeta != 0);
            continue;
        }

        cosecha->anadir(candidatoDe(fila, inicio + rel, nAguja, primeraDeLaAguja),
                        f.esCarpeta != 0);
    }
    return true;
}

void Buscador::reunirPorNombre(const QByteArray& aguja, Cosecha* cosecha,
                               std::vector<bool>* yaVistas) const {
    if (aguja.isEmpty() || m_filas.empty()) return;

    // Tres letras o mas van derechas al cajon y no recorren nada.
    if (porLosCajones(aguja, cosecha, yaVistas)) return;

    const char* base = m_nombres.constData();
    const qsizetype total = m_nombres.size();
    const int nAguja = aguja.size();
    const size_t nFilas = m_filas.size();

    const int ancla = anclaDe(aguja, m_frecNombres);
    // Para saber si una coincidencia empieza palabra hace falta saber de qué
    // escritura es lo que se busca. Se calcula una vez, no en cada acierto.
    const char32_t primeraDeLaAguja = letraDeAntes(aguja.constData(),
                                                  primerCorte(aguja), 0);
    qsizetype pos = 0;
    size_t fila = 0;

    for (;;) {
        pos = buscarBytes(base, total, aguja, pos, ancla);
        if (pos < 0) break;

        // Las coincidencias salen en orden creciente, asi que el cursor de fila
        // solo avanza: no hay que buscar la fila en cada acierto.
        while (fila + 1 < nFilas
               && m_filas[fila + 1].nombreDesde <= static_cast<quint32>(pos))
            ++fila;
        const Fila& f = m_filas[fila];
        const auto inicio = static_cast<qsizetype>(f.nombreDesde);
        const auto fin = inicio + static_cast<qsizetype>(f.nombreLargo);

        // Lo que se borro deja su nombre en el bloque, pero ya no cuenta.
        if (!f.viva) {
            pos = fin + 1;
            if (pos >= total) break;
            continue;
        }

        // Si se sale del final de este nombre, no cuenta.
        if (pos + nAguja > fin) {
            pos = fin + 1;
            if (pos >= total) break;
            continue;
        }

        if (yaVistas) (*yaVistas)[fila] = true;
        if (cosecha->lleno()
            && techoDeLaClase(static_cast<int>(pos - inicio), nAguja,
                              static_cast<int>(f.nombreLargo))
                       + puntosPorBrevedad(static_cast<int>(f.nombreLargo))
                       + kTechoDelMerito
                   <= cosecha->peor()) {
            cosecha->soloContar(f.esCarpeta != 0);
        } else {
            cosecha->anadir(candidatoDe(fila, pos, nAguja, primeraDeLaAguja),
                            f.esCarpeta != 0);
        }

        // Una fila cuenta una vez: se salta al principio de la siguiente.
        pos = fin + 1;
        if (pos >= total) break;
    }
}

void Buscador::reunirPorRuta(const QByteArray& aguja, const std::vector<bool>& yaVistas,
                             Cosecha* cosecha) const {
    if (aguja.isEmpty() || m_tramosCarpeta.empty()) return;

    // Primero se mira que carpetas contienen lo buscado. Como estan sin
    // repetir, esto recorre unos pocos megas aunque el disco tenga un millon
    // de archivos.
    std::vector<bool> carpetaCoincide(m_tramosCarpeta.size(), false);
    bool alguna = false;

    const char* base = m_carpetas.constData();
    const qsizetype total = m_carpetas.size();
    const int nAguja = aguja.size();
    const int ancla = anclaDe(aguja, m_frecCarpetas);

    // Tres letras o mas van derechas al cajon, igual que los nombres. Recorrer
    // este bloque entero en cada tecla era, una vez arreglados los nombres, el
    // 73 % de lo que tardaba `garita`.
    bool nada = false;
    if (const Cajon* elegido = cajonMasChico(m_cajonesCarpeta, aguja, &nada)) {
        const char* p = elegido->apuntes.constData();
        const char* finApuntes = p + elegido->apuntes.size();
        quint32 cual = 0;
        while (p < finApuntes) {
            cual += leerVarint(p);
            if (cual >= m_tramosCarpeta.size()) break;
            const Tramo& t = m_tramosCarpeta[cual];
            // El cajon dice que esta carpeta lleva **el trozo**; falta ver si
            // lleva lo escrito entero, y eso se mira solo dentro de ella.
            if (buscarBytes(base + t.desde, static_cast<qsizetype>(t.largo),
                            aguja, 0, ancla)
                >= 0) {
                carpetaCoincide[cual] = true;
                alguna = true;
            }
        }
    } else if (nada) {
        // Un trozo que no lleva ninguna carpeta: no hay nada que mirar.
        return;
    } else {
        // Menos de tres letras: no hay cajon y se recorre el bloque entero.
        qsizetype pos = 0;
        size_t cual = 0;
        for (;;) {
            pos = buscarBytes(base, total, aguja, pos, ancla);
            if (pos < 0) break;

            while (cual + 1 < m_tramosCarpeta.size()
                   && m_tramosCarpeta[cual + 1].desde <= static_cast<quint32>(pos))
                ++cual;
            const Tramo& t = m_tramosCarpeta[cual];
            const auto fin = static_cast<qsizetype>(t.desde) + t.largo;

            if (pos + nAguja <= fin) {
                carpetaCoincide[cual] = true;
                alguna = true;
            }
            pos = fin + 1;
            if (pos >= total) break;
        }
    }
    if (!alguna) return;

    // Y despues, quien esta dentro de alguna de ellas y no habia coincidido ya
    // por el nombre.
    for (size_t i = 0; i < m_filas.size(); ++i) {
        if (i < yaVistas.size() && yaVistas[i]) continue;
        const Fila& f = m_filas[i];
        if (!f.viva) continue;
        if (!carpetaCoincide[f.carpeta]) continue;

        if (cosecha->lleno()
            && kPuntoRuta + puntosPorBrevedad(static_cast<int>(f.nombreLargo))
                       + kTechoDelMerito
                   <= cosecha->peor()) {
            cosecha->soloContar(f.esCarpeta != 0);
            continue;
        }

        Candidato c;
        c.fila = static_cast<quint32>(i);
        c.como = Coincidencia::EnLaRuta;
        c.desdeEnNombre = -1;
        c.preliminar = puntosPorClase(c.como)
                       + puntosPorBrevedad(static_cast<int>(f.nombreLargo))
                       + puntosPorRutaCorta(largoDeLaRuta(f));
        cosecha->anadir(c, f.esCarpeta != 0);
    }
}

void Buscador::reunirPorPatron(const QString& patron, Cosecha* cosecha,
                               qint64* peso) const {
    // La forma "carpeta\patron" limita la busqueda a esa carpeta y a lo que
    // cuelga de ella, que es lo que hace la maqueta: quien escribe
    // "D:\assets\*.jpg" quiere las imagenes de ahi dentro, esten en la carpeta
    // o en una subcarpeta.
    QString carpeta;
    QString soloNombre = patron;
    const int barra = patron.lastIndexOf(QLatin1Char('\\'));
    if (barra >= 0) {
        carpeta = patron.left(barra);
        soloNombre = patron.mid(barra + 1);
    }
    if (soloNombre.isEmpty()) soloNombre = QStringLiteral("*");

    const QByteArray plegado = plegar(soloNombre).toUtf8();
    const Patron comparador(plegado);

    // Si se limita a una carpeta, se decide una vez por carpeta y no una vez
    // por archivo.
    std::vector<bool> carpetaVale;
    if (!carpeta.isEmpty()) {
        QByteArray dir = plegar(carpeta).toUtf8();
        while (dir.endsWith('\\')) dir.chop(1);

        carpetaVale.assign(m_tramosCarpeta.size(), false);
        const char* base = m_carpetas.constData();
        for (size_t i = 0; i < m_tramosCarpeta.size(); ++i) {
            const Tramo& t = m_tramosCarpeta[i];
            if (t.largo < static_cast<quint32>(dir.size())) continue;
            const char* texto = base + t.desde;
            if (std::memcmp(texto, dir.constData(), static_cast<size_t>(dir.size())) != 0)
                continue;
            if (t.largo == static_cast<quint32>(dir.size())
                || texto[dir.size()] == '\\')
                carpetaVale[i] = true;
        }
    }

    const char* nombres = m_nombres.constData();

    // Lo que se hace con una fila, este donde este: da igual que llegue del
    // cajon o del recorrido entero.
    const auto mirarFila = [&](quint32 i) {
        const Fila& f = m_filas[i];
        if (!f.viva) return;
        if (!carpetaVale.empty() && !carpetaVale[f.carpeta]) return;

        const char* nombre = nombres + f.nombreDesde;
        const int largo = static_cast<int>(f.nombreLargo);
        if (!comparador.encaja(nombre, largo)) return;

        // El peso y el recuento hablan de **todas**, asi que se apuntan igual.
        if (cosecha->lleno()
            && puntosPorBrevedad(largo) + kTechoDelMerito <= cosecha->peor()) {
            cosecha->soloContar(f.esCarpeta != 0);
            if (peso && f.tamano > 0) *peso += f.tamano;
            return;
        }

        Candidato c;
        c.fila = i;
        c.como = Coincidencia::EnElNombre;
        c.desdeEnNombre = -1;
        c.preliminar = puntosPorBrevedad(largo) + puntosPorRutaCorta(largoDeLaRuta(f));
        cosecha->anadir(c, f.esCarpeta != 0);

        if (peso && f.tamano > 0) *peso += f.tamano;
    };

    // Por el cajon del trozo literal mas selectivo, si el patron tiene alguno
    // de tres letras. `*.exe` y `*.jpg` lo tienen, y son los que se escriben.
    //
    // El cajon trae **de mas**, nunca de menos, y `encaja` sigue decidiendo:
    // por eso el recuento y el peso, que hablan de **todas** las que hay y no
    // solo de las que caben en pantalla, siguen saliendo exactos.
    bool nada = false;
    if (const Cajon* elegido = cajonDeUnPatron(plegado, &nada)) {
        const char* p = elegido->apuntes.constData();
        const char* finApuntes = p + elegido->apuntes.size();
        quint32 fila = 0;
        while (p < finApuntes) {
            fila += leerVarint(p);
            if (fila >= m_filas.size()) break;
            mirarFila(fila);
        }
        return;
    }
    if (nada) return;

    for (size_t i = 0; i < m_filas.size(); ++i) mirarFila(static_cast<quint32>(i));
}

// ── de candidatos a resultados: aqui si se va a la base ─────────────────────

QList<Resultado> Buscador::materializar(std::vector<Candidato>& candidatos,
                                        const Consulta& c) const {
    QList<Resultado> filas;
    if (candidatos.empty()) return filas;

    // La cosecha ya dejo solo los mejores; aqui solo hay que ponerlos en orden.
    const size_t cuantos = std::min(candidatos.size(), topeDeCandidatos(c));
    std::sort(candidatos.begin(), candidatos.end(),
              [](const Candidato& a, const Candidato& b) {
                  return a.preliminar > b.preliminar;
              });

    QList<qint64> ids;
    ids.reserve(static_cast<qsizetype>(cuantos));
    for (size_t i = 0; i < cuantos; ++i) ids.append(m_filas[candidatos[i].fila].id);
    const QList<Entrada> entradas = m_indice.porIds(ids);

    const char* nombres = m_nombres.constData();
    for (size_t i = 0; i < cuantos && i < static_cast<size_t>(entradas.size()); ++i) {
        const Candidato& cand = candidatos[i];
        const Entrada& e = entradas.at(static_cast<qsizetype>(i));
        if (e.ruta.isEmpty()) continue;

        Resultado r;
        r.entrada = e;
        r.clase = e.esCarpeta() ? ClaseGrupo::Carpetas : ClaseGrupo::Archivos;
        r.como = cand.como;
        if (cand.desdeEnNombre >= 0) {
            const char* nombre = nombres + m_filas[cand.fila].nombreDesde;
            r.resalteDesde = caracteresEn(nombre, cand.desdeEnNombre);
            r.resalteLargo = caracteresEn(nombre + cand.desdeEnNombre,
                                          cand.largoEnNombre);
        }
        filas.append(r);
    }
    return filas;
}

// ── busqueda ────────────────────────────────────────────────────────────────

Resultados Buscador::buscar(const Consulta& c) const {
    QElapsedTimer reloj;
    reloj.start();

    Resultados res;
    const QString texto = c.texto.trimmed();

    // "instalar" enseña las herramientas, y nada más.
    //
    // Va antes que todo y corta: quien escribe eso no busca un archivo suyo
    // que se llame así, busca qué puede ponerse en el equipo. Mezclarlo con
    // el resto solo estorbaría.
    QString queInstalar;
    if (pideInstalar(texto, &queInstalar)) {
        Grupo g;
        g.clase = ClaseGrupo::Herramientas;
        for (const Herramienta& h : buscarHerramientas(queInstalar, c.limite)) {
            Resultado r;
            r.clase = ClaseGrupo::Herramientas;
            r.herramienta = h;
            r.como = plegar(h.nombre) == plegar(queInstalar) ? Coincidencia::Exacta
                                                            : Coincidencia::PorElPrincipio;
            g.filas.append(r);
        }
        if (!g.filas.isEmpty()) res.grupos.append(g);
        res.msTardados = reloj.elapsed();
        return res;
    }

    // Una cuenta va delante de todo. No quita resultados: quien escribe "5*5"
    // ve el 25 arriba, y debajo lo que se llame asi si es que hay algo.
    if (const Cuenta cuenta = calcular(texto)) {
        Grupo g;
        g.clase = ClaseGrupo::Cuenta;
        Resultado r;
        r.clase = ClaseGrupo::Cuenta;
        r.titulo = cuenta.comoSeLee;
        r.subtitulo = texto;
        r.como = Coincidencia::Exacta;
        g.filas.append(r);
        res.grupos.append(g);
        res.hayCuenta = true;
        res.cuenta = cuenta.comoSeLee;
    }

    const QStringList listaFavoritos = m_indice.favoritos();
    const QSet<QString> favoritos(listaFavoritos.constBegin(), listaFavoritos.constEnd());
    res.totalFavoritos = favoritos.size();

    auto acabarDePuntuar = [&](QList<Resultado>* lista) {
        for (Resultado& r : *lista) {
            const QString ruta = r.ruta();
            r.favorito = favoritos.contains(ruta);
            const Uso elUso = m_usos.value(ruta);
            r.puntuacion = puntosPorClase(r.como) + puntosPorBrevedad(r.nombre().size())
                           + puntosPorRutaCorta(ruta.size())
                           + qMin(elUso.veces, kAperturasQueCuentan)
                                 * kPuntoPorApertura
                           + puntosPorRecencia(elUso.ultima > 0
                                                  ? QDateTime::fromMSecsSinceEpoch(
                                                        elUso.ultima)
                                                  : QDateTime())
                           + (r.favorito ? kPuntoFavorito : 0);
        }
    };
    auto ordenar = [&](QList<Resultado>* lista) {
        std::stable_sort(lista->begin(), lista->end(),
                         [&](const Resultado& a, const Resultado& b) {
                             switch (c.orden) {
                                 case Orden::Nombre:
                                     return a.nombre().localeAwareCompare(b.nombre()) < 0;
                                 case Orden::Tamano:
                                     return a.entrada.tamano > b.entrada.tamano;
                                 case Orden::Modificado:
                                     return a.entrada.modificado > b.entrada.modificado;
                                 case Orden::Relevancia:
                                     break;
                             }
                             if (a.puntuacion != b.puntuacion)
                                 return a.puntuacion > b.puntuacion;
                             return a.nombre().localeAwareCompare(b.nombre()) < 0;
                         });
    };
    // Recortar y, si toca, filtrar por permisos **a la vez**.
    //
    // Se comprueba mientras se corta y no antes: asi se pregunta por las filas
    // que se van a ensenar y unas pocas mas, no por el millon que casaron. La
    // pregunta es por la **carpeta contenedora**, y la respuesta se guarda: en
    // doscientas filas hay muchas menos carpetas distintas.
    //
    // El contador de la pestana sigue contando lo que casó, no lo que se ve. Es
    // una mentira pequena y a proposito: la alternativa es comprobar todas las
    // coincidencias, y eso son 61 microsegundos por carpeta contra un tope de
    // treinta milisegundos por tecla.
    auto recortar = [&](QList<Resultado>* lista) {
        if (m_quienPuedeLeer.encendido()) {
            QList<Resultado> puestos;
            puestos.reserve(qMin(lista->size(), c.limite));
            for (const Resultado& r : *lista) {
                if (puestos.size() >= c.limite) break;
                const QString ruta = r.ruta();
                if (ruta.isEmpty()
                    || m_quienPuedeLeer.puedeLeer(
                           QFileInfo(ruta).absolutePath()))
                    puestos.append(r);
            }
            *lista = puestos;
            return;
        }
        if (lista->size() > c.limite)
            lista->erase(lista->begin() + c.limite, lista->end());
    };

    // ── sin texto: favoritos y recientes ────────────────────────────────
    if (texto.isEmpty()) {
        res.sinTexto = true;
        if (!c.favoritosAlAbrir) {
            res.msTardados = reloj.elapsed();
            return res;
        }

        const QList<Aplicacion> apps = m_indice.aplicaciones();
        Grupo favs;
        favs.clase = ClaseGrupo::Favoritos;
        for (const QString& ruta : listaFavoritos) {
            Resultado r;
            r.favorito = true;
            r.entrada = m_indice.porRuta(ruta);
            if (r.entrada.ruta.isEmpty()) {
                // Los favoritos aceptan aplicaciones, archivos y carpetas por
                // igual, asi que lo que no es una entrada puede ser una app.
                for (const Aplicacion& a : apps) {
                    if (a.lanzador != ruta) continue;
                    r.app = a;
                    r.esAplicacion = true;
                    r.clase = ClaseGrupo::Aplicaciones;
                    break;
                }
                if (!r.esAplicacion) continue;
            } else {
                r.clase = r.entrada.esCarpeta() ? ClaseGrupo::Carpetas
                                                : ClaseGrupo::Archivos;
            }
            favs.filas.append(r);
        }
        if (!favs.filas.isEmpty()) {
            recortar(&favs.filas);
            res.grupos.append(favs);
        }

        Grupo recientes;
        recientes.clase = ClaseGrupo::Recientes;
        for (const QString& ruta : m_indice.recientes(c.limite * 2)) {
            if (favoritos.contains(ruta)) continue;
            Resultado r;
            r.entrada = m_indice.porRuta(ruta);
            if (r.entrada.ruta.isEmpty()) continue;
            r.clase = r.entrada.esCarpeta() ? ClaseGrupo::Carpetas : ClaseGrupo::Archivos;
            recientes.filas.append(r);
        }
        if (!recientes.filas.isEmpty()) {
            recortar(&recientes.filas);
            res.grupos.append(recientes);
        }

        // Y lo último que se estuvo haciendo: las cuentas resueltas, lo que se
        // abrió, los comandos. Es lo que hace que abrir Lemon sin escribir no
        // sea una ventana en blanco.
        Grupo hecho;
        hecho.clase = ClaseGrupo::Actividad;
        for (const Actividad& a : m_indice.ultimaActividad(c.limite)) {
            Resultado r;
            r.clase = ClaseGrupo::Actividad;
            r.claseActividad = a.clase;
            r.titulo = a.texto;
            r.subtitulo = a.detalle;
            hecho.filas.append(r);
        }
        if (!hecho.filas.isEmpty()) {
            recortar(&hecho.filas);
            res.grupos.append(hecho);
        }

        // ── y se cuenta lo que hay ────────────────────────────
        //
        // Esta rama añadía los grupos y no tocaba los totales, así que el pie
        // decía «0 resultados» con los favoritos delante y las pestañas sin
        // número. Lo cazó una captura de la ayuda: en la imagen se veía un
        // favorito y debajo un cero.
        for (const Grupo& g : res.grupos)
            for (const Resultado& r : g.filas) {
                if (r.esAplicacion)
                    ++res.totalAplicaciones;
                else if (r.entrada.esCarpeta())
                    ++res.totalCarpetas;
                else
                    ++res.totalArchivos;
            }

        res.msTardados = reloj.elapsed();
        return res;
    }

    // ── modo patron ─────────────────────────────────────────────────────
    if (c.comodines && tieneComodines(texto)) {
        res.modoPatron = true;
        res.patron = texto;

        Cosecha cosecha(topeDeCandidatos(c));
        qint64 peso = 0;
        reunirPorPatron(texto, &cosecha, &peso);

        Grupo grupo;
        grupo.clase = ClaseGrupo::Patron;
        // La cabecera dice cuantas hay y cuanto pesan **todas**, no solo las
        // que caben en pantalla.
        grupo.coincidencias = cosecha.total();
        grupo.peso = peso;

        QList<Resultado> filas = materializar(cosecha.mejores(), c);
        // El tipo se respeta tambien aqui: si se pidio solo carpetas, van solo
        // carpetas.
        filas.removeIf([&](const Resultado& r) {
            return r.entrada.esCarpeta() ? !c.carpetas : !c.archivos;
        });
        acabarDePuntuar(&filas);
        if (c.soloFavoritos)
            filas.removeIf([](const Resultado& r) { return !r.favorito; });
        ordenar(&filas);

        res.totalCarpetas = cosecha.carpetas();
        res.totalArchivos = cosecha.archivos();

        recortar(&filas);
        grupo.filas = filas;
        res.grupos.append(grupo);

        // En modo patron no se mezclan aplicaciones ni la sugerencia web.
        res.msTardados = reloj.elapsed();
        return res;
    }

    // ── busqueda normal ─────────────────────────────────────────────────
    const QByteArray aguja = plegar(texto).toUtf8();

    // Lo que ya coincidio por el nombre no vuelve a contar por la ruta.
    std::vector<bool> yaVistas(m_filas.size(), false);

    Cosecha cosecha(topeDeCandidatos(c));
    reunirPorNombre(aguja, &cosecha, &yaVistas);
    reunirPorRuta(aguja, yaVistas, &cosecha);

    QList<Resultado> todo = materializar(cosecha.mejores(), c);

    QList<Resultado> carpetas, archivos;
    for (const Resultado& r : todo) {
        if (r.entrada.esCarpeta()) {
            if (c.carpetas) carpetas.append(r);
        } else if (c.archivos) {
            archivos.append(r);
        }
    }

    // Dentro de los archivos, si esta activado.
    //
    // Con una o dos letras no se busca: en una tabla de texto completo eso
    // recorre medio indice para devolver todo, y lo que se nota es que Lemon
    // se atasca justo al empezar a escribir.
    constexpr int kMinimoParaElContenido = 3;
    if (c.contenido && c.archivos && texto.size() >= kMinimoParaElContenido) {
        QSet<QString> yaEstan;
        for (const Resultado& r : archivos) yaEstan.insert(r.entrada.ruta);

        const QStringList delContenido =
            c.buscarElContenidoAqui ? m_indice.buscarEnContenido(texto, c.limite * 2)
                                    : c.rutasDeContenido;

        for (const QString& ruta : delContenido) {
            if (yaEstan.contains(ruta)) continue;
            Resultado r;
            r.entrada = m_indice.porRuta(ruta);
            if (r.entrada.ruta.isEmpty() || r.entrada.esCarpeta()) continue;
            r.clase = ClaseGrupo::Archivos;
            r.como = Coincidencia::EnElContenido;
            archivos.append(r);
        }
    }

    // Aplicaciones: van aparte, nunca mezcladas con archivos ni carpetas.
    QList<Resultado> apps;
    if (c.aplicaciones) {
        const QString plegado = plegar(texto);
        for (const Aplicacion& a : m_indice.aplicaciones()) {
            const QString nombre = plegar(a.nombre);
            const int donde = nombre.indexOf(plegado);
            if (donde < 0) continue;

            Resultado r;
            r.esAplicacion = true;
            r.app = a;
            r.clase = ClaseGrupo::Aplicaciones;
            r.resalteDesde = donde;
            r.resalteLargo = plegado.size();
            if (nombre == plegado)
                r.como = Coincidencia::Exacta;
            else if (donde == 0)
                r.como = Coincidencia::PorElPrincipio;
            else if (empiezaPalabra(nombre, donde, plegado))
                r.como = Coincidencia::PorPalabra;
            else
                r.como = Coincidencia::EnElNombre;
            apps.append(r);
        }
    }

    // Los alias de los favoritos.
    //
    // Una carpeta puede llamarse "TollSuite.IntegrationTests" y uno tenerla en
    // la cabeza como "tolls". Se mira si lo escrito es —o empieza como— algún
    // alias, y lo que ese alias señala entra arriba del todo.
    {
        const QString plegado = plegar(texto);
        const QList<QPair<QString, QString>> todos = m_indice.alias();
        for (const auto& par : todos) {
            const QString suyo = plegar(par.first);
            if (!suyo.startsWith(plegado)) continue;

            const QString ruta = par.second;
            // Si ya está por su nombre, se le pone el alias y no se repite.
            bool yaEstaba = false;
            for (QList<Resultado>* lista : {&carpetas, &archivos}) {
                for (Resultado& r : *lista)
                    if (r.entrada.ruta == ruta) {
                        r.alias = par.first;
                        r.como = Coincidencia::Exacta;
                        yaEstaba = true;
                    }
            }
            if (yaEstaba) continue;

            Resultado r;
            r.entrada = m_indice.porRuta(ruta);
            r.alias = par.first;
            r.como = suyo == plegado ? Coincidencia::Exacta
                                     : Coincidencia::PorElPrincipio;
            if (r.entrada.ruta.isEmpty()) {
                // Puede ser una aplicación: los favoritos las aceptan.
                for (const Aplicacion& a : m_indice.aplicaciones()) {
                    if (a.lanzador != ruta) continue;
                    r.app = a;
                    r.esAplicacion = true;
                    r.clase = ClaseGrupo::Aplicaciones;
                    break;
                }
                if (!r.esAplicacion) continue;
                apps.append(r);
                continue;
            }
            r.clase = r.entrada.esCarpeta() ? ClaseGrupo::Carpetas : ClaseGrupo::Archivos;
            if (r.entrada.esCarpeta())
                carpetas.append(r);
            else
                archivos.append(r);
        }
    }


    for (QList<Resultado>* lista : {&apps, &carpetas, &archivos}) {
        acabarDePuntuar(lista);
        if (c.soloFavoritos)
            lista->removeIf([](const Resultado& r) { return !r.favorito; });
        ordenar(lista);
    }

    // Los contadores de las pestanas cuentan todo lo que hay, aunque solo se
    // enseñe un puñado.
    res.totalAplicaciones = apps.size();
    res.totalCarpetas = c.carpetas ? cosecha.carpetas() : 0;
    res.totalArchivos = c.archivos ? cosecha.archivos() : 0;

    for (QList<Resultado>* lista : {&apps, &carpetas, &archivos}) recortar(lista);

    // El orden de los grupos es lo unico que cambia con "primero las apps".
    auto anadir = [&](ClaseGrupo clase, const QList<Resultado>& filas) {
        if (filas.isEmpty()) return;
        Grupo g;
        g.clase = clase;
        g.filas = filas;
        res.grupos.append(g);
    };

    if (c.aplicacionesPrimero) {
        anadir(ClaseGrupo::Aplicaciones, apps);
        anadir(ClaseGrupo::Carpetas, carpetas);
        anadir(ClaseGrupo::Archivos, archivos);
    } else {
        anadir(ClaseGrupo::Carpetas, carpetas);
        anadir(ClaseGrupo::Archivos, archivos);
        anadir(ClaseGrupo::Aplicaciones, apps);
    }

    res.sugerenciaWeb = c.sugerirWeb;
    res.msTardados = reloj.elapsed();
    return res;
}

bool Buscador::registrarApertura(const QString& ruta) {
    if (!m_indice.registrarApertura(ruta)) return false;

    // Y en la copia de memoria, para que el siguiente orden ya lo tenga en
    // cuenta sin volver a leer nada.
    Uso& suyo = m_usos[ruta];
    ++suyo.veces;
    suyo.ultima = QDateTime::currentMSecsSinceEpoch();
    return true;
}

}  // namespace lemon
