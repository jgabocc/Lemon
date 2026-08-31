// El motor de búsqueda.
//
// Escribir tiene que devolver lo correcto en menos de 30 ms con un millón de
// entradas, y eso no se consigue preguntándole a la base en cada tecla. El
// buscador vuelca una vez el índice a memoria —las rutas plegadas, una detrás
// de otra en un solo bloque— y busca ahí. La base sigue siendo la fuente de
// verdad: de ella salen los datos completos de los pocos resultados que se
// enseñan.
//
// La coincidencia por nombre usa las mismas reglas que GLOB, que es como
// manda la especificación; `Indice::porPatronDeNombre` hace la misma consulta
// contra SQLite y las pruebas comprueban que las dos respuestas coinciden.
// ── EN ─────────────────────────────────────────────────────────────────────
// The search engine.
//
// Typing has to return the right thing in under 30 ms with a million entries, and
// that is not achieved by asking the database on every keystroke. The engine dumps
// the index into memory once -the folded paths, one after another in a single
// block- and searches there. The database is still the source of truth: the full
// data for the few results actually shown comes from it.
//
// Matching by name follows the same rules as GLOB, which is what the specification
// says; `Indice::porPatronDeNombre` runs the same query against SQLite and the
// tests check that both answers agree.
#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>

#include <vector>

#include "lemon/Entrada.h"
#include "lemon/Destinos.h"
#include "lemon/Herramientas.h"
#include "lemon/plataforma/QuienPuedeLeer.h"
#include "lemon/Portapapeles.h"

namespace lemon {

class Indice;

enum class ClaseGrupo {
    Aplicaciones,
    Carpetas,
    Archivos,
    Favoritos,
    Recientes,
    Patron,     // modo comodín: todo junto, con el total y el peso
    Web,        // la sugerencia de buscar en la web
    Cuenta,     // el resultado de una cuenta escrita en el buscador
    Actividad,    // lo último que se hizo, al abrir sin escribir nada
    Herramientas, // lo que se puede instalar, al escribir "instalar"
    Portapapeles, // lo que has copiado, con Ctrl+Alt+V
    Destinos,     // dónde abrir lo elegido, con Ctrl+Enter
    Macros,       // las macros que has marcado con la estrella
    Tablas,       // tablas de las bases configuradas (fase G)
    Api,          // las peticiones guardadas (fase F)
    Consulta_SQL, // una consulta escrita en la barra con `#`
    Flujos,       // los flujos guardados, con `&`
};

// Cómo casó el texto buscado, que es lo que ordena los resultados.
enum class Coincidencia {
    Exacta = 0,      // el nombre entero
    PorElPrincipio,  // el nombre empieza así
    PorPalabra,      // empieza una palabra dentro del nombre
    EnElNombre,      // en cualquier parte del nombre
    EnLaRuta,        // no en el nombre, sí en la carpeta que lo contiene
    EnElContenido,   // dentro del archivo
    Ninguna,
};

enum class Orden {
    Relevancia,
    Nombre,
    Tamano,
    Modificado,
};

struct Consulta {
    QString texto;

    // Qué se busca. Por omisión, todo.
    bool aplicaciones = true;
    bool carpetas = true;
    bool archivos = true;
    bool soloFavoritos = false;

    bool comodines = true;        // aceptar * y ?
    bool contenido = false;       // buscar también dentro de los archivos

    // Buscar dentro de los archivos puede tardar más de un segundo cuando lo
    // que se escribe casi no aparece en ninguno: la tabla de texto completo se
    // recorre entera antes de poder decir que no hay nada. Eso no puede pasar
    // mientras alguien teclea, así que se busca aparte y el resultado se pasa
    // aquí ya hecho.
    //
    // Con `buscarElContenidoAqui` en false, el buscador no pregunta a la base:
    // usa lo que venga en `rutasDeContenido` y nada más.
    bool buscarElContenidoAqui = true;
    QStringList rutasDeContenido;
    bool aplicacionesPrimero = true;
    bool sugerirWeb = true;
    bool favoritosAlAbrir = true;  // sin texto, enseñar favoritos y recientes

    int limite = 20;
    Orden orden = Orden::Relevancia;
};

// Una macro entre los resultados.
//
// Lo mínimo para pintarla y para saber si hay que avisar antes de ejecutarla.
// Lo demás —la fuente, los permisos— vive en `lemon-verbos`, que `lemon-core`
// no enlaza: aquí solo hace falta lo que se ve.
struct MacroEnLaLista {
    QString id;
    QString nombre;
    QString ruta;      // su archivo, que es lo que se marca como favorito
    // ¿Borra cosas o llega a Windows? Entonces se distingue en la fila y
    // pregunta antes de correr.
    bool avisa = false;
};

struct Resultado {
    ClaseGrupo clase = ClaseGrupo::Archivos;
    Entrada entrada;      // en carpetas y archivos
    Aplicacion app;       // en aplicaciones
    bool esAplicacion = false;

    Coincidencia como = Coincidencia::Ninguna;
    int puntuacion = 0;
    // Dónde resaltar dentro del nombre, en caracteres.
    int resalteDesde = -1;
    int resalteLargo = 0;
    bool favorito = false;
    // Lo que vino de un recurso de red que ahora mismo no contesta.
    //
    // **No se esconde: se marca.** Lo que hay en el servidor sigue ahí, es el
    // servidor el que no está, y borrarlo del índice dejaría a alguien sin sus
    // resultados por un cable suelto. Quien lo marca es Lemon, después de
    // buscar: el buscador no sabe qué hay conectado, ni tiene por qué.
    bool noDisponible = false;

    // El alias con el que se encontró, si fue por un alias. Se enseña para que
    // quede claro por qué sale algo que no se llama como lo escrito.
    QString alias;

    // Cuando esto es una cuenta o algo que se hizo, el texto va aquí: no hay
    // ninguna entrada del disco detrás.
    QString titulo;
    QString subtitulo;
    // Y de qué clase era lo que se hizo, que decide qué pasa al pulsarlo: un
    // comando vuelve a la sesión, una cuenta se copia, un archivo se abre.
    ClaseActividad claseActividad = ClaseActividad::Abierto;

    // Y si es algo que se puede instalar, cuál.
    Herramienta herramienta;

    // Y si es algo que copiaste, cuál. El texto entero viaja aquí: la fila
    // enseña la primera línea, pero al pegar hace falta todo.
    Copiado copiado;

    // Y si es un sitio donde abrir algo, cuál.
    Destino destino;

    // Y si es una macro, cuál.
    MacroEnLaLista macro;

    // Y si es una tabla de una base configurada, de cuál y cómo se llama.
    //
    // **Solo nombres.** Que exista una tabla `clientes` con una columna `cedula`
    // no es un dato de ningún cliente; una sola fila aquí sí lo sería.
    QString conexion;
    QString tabla;

    // Y si es una peticion guardada, cual. **Solo su nombre y su metodo**: ni la
    // direccion entera ni las cabeceras, que es donde viven los tokens.
    QString peticion;
    QString metodo;

    // Y si es un flujo guardado, cual y cuantos pasos tiene. **Solo eso**: lo
    // que hace cada paso vive en la configuracion, y una lista de resultados se
    // ve de lejos.
    QString flujo;
    int cuantosPasos = 0;

    // Y si es una consulta escrita en la barra, cual y contra que conexion.
    // **No se lanza al escribir**: la fila dice lo que va a preguntar y Enter la
    // manda, por el mismo sitio que la consola.
    QString consulta;

    bool esCuenta() const { return clase == ClaseGrupo::Cuenta; }
    bool esActividad() const { return clase == ClaseGrupo::Actividad; }
    bool esHerramienta() const { return clase == ClaseGrupo::Herramientas; }
    bool esCopiado() const { return clase == ClaseGrupo::Portapapeles; }
    bool esDestino() const { return clase == ClaseGrupo::Destinos; }
    bool esMacro() const { return clase == ClaseGrupo::Macros; }
    bool esTabla() const { return clase == ClaseGrupo::Tablas; }
    bool esApi() const { return clase == ClaseGrupo::Api; }
    bool esConsultaSql() const { return clase == ClaseGrupo::Consulta_SQL; }
    bool esFlujo() const { return clase == ClaseGrupo::Flujos; }
    bool esComandoDeAntes() const {
        return esActividad() && claseActividad == ClaseActividad::Comando;
    }

    // Si detrás de esto hay un archivo del disco.
    //
    // ── por qué vive aquí y no en quien lo pregunta ─────────────────────────
    //
    // Lo preguntan dos sitios por razones distintas: la fila, para no pedirle a
    // Windows el icono de una ruta vacía —que devuelve el del papel en blanco y
    // tapa el suyo—; y el panel de detalles, para no enseñar «Tipo: Archivo» con
    // un «Abrir con» debajo encima de una macro.
    //
    // **Estaba escrita en los dos, y la segunda se quedó corta.** Se fueron
    // añadiendo las consultas, las tablas y los flujos a la de la fila, y nadie
    // volvió a la del panel: una macro seguía saliendo como archivo, con peso
    // cero y con el «Abrir con» de lo último que Windows tuviera registrado.
    //
    // Una regla que hay que acordarse de copiar es una regla que un día no se
    // copia.
    bool hayUnArchivoDetras() const {
        if (esCuenta() || esActividad() || esHerramienta() || esMacro() || esApi()
            || esConsultaSql() || esTabla() || esFlujo())
            return false;
        // Una captura pegada sí es un archivo; el resto de lo copiado es texto.
        if (esCopiado()) return copiado.esCaptura();
        // Y un destino de fábrica —«Descargas», «Escritorio»— tampoco: lo que
        // señala es una carpeta conocida, no algo que se abre con nada.
        if (esDestino()) return destino.clase == ClaseDestino::Aplicacion;
        return clase != ClaseGrupo::Web;
    }

    QString nombre() const {
        if (esFlujo()) return flujo;
        if (esConsultaSql()) return consulta;
        if (esApi()) return peticion;
        if (esTabla()) return tabla;
        if (esMacro()) return macro.nombre;
        if (esDestino()) return destino.nombre;
        if (esCopiado()) return copiado.comoSeLee();
        if (esHerramienta()) return herramienta.nombre;
        if (!titulo.isEmpty()) return titulo;
        return esAplicacion ? app.nombre : entrada.nombre;
    }
    QString ruta() const {
        // Una tabla no está en ningún sitio del disco: lo que la señala es de
        // qué conexión es.
        if (esFlujo()) return flujo;
        if (esConsultaSql()) return conexion;
        if (esApi()) return peticion;
        if (esTabla()) return conexion + QLatin1Char('.') + tabla;
        if (esMacro()) return macro.ruta;
        if (esDestino()) return destino.lanzador;
        if (esCopiado()) return QString();   // no está en ningún sitio del disco
        if (esHerramienta()) return herramienta.id;
        if (esCuenta() || esActividad()) return subtitulo;
        return esAplicacion ? app.lanzador : entrada.ruta;
    }
};

struct Grupo {
    ClaseGrupo clase = ClaseGrupo::Archivos;
    QList<Resultado> filas;
    // Solo en modo comodín: cuántas coincidencias hay en total y cuánto pesan.
    qint64 coincidencias = 0;
    qint64 peso = 0;
};

struct Resultados {
    QList<Grupo> grupos;
    bool modoPatron = false;
    QString patron;
    bool sinTexto = false;
    bool sugerenciaWeb = false;
    // Lo escrito era una cuenta, y este es el resultado. Sirve para poder
    // apuntarlo en lo que se ha ido haciendo sin volver a calcularlo.
    bool hayCuenta = false;
    QString cuenta;
    qint64 msTardados = 0;

    // Los contadores de las pestañas.
    int totalAplicaciones = 0;
    int totalCarpetas = 0;
    int totalArchivos = 0;
    int totalFavoritos = 0;

    int total() const { return totalAplicaciones + totalCarpetas + totalArchivos; }
    // Todas las filas seguidas, en el orden en que se enseñan.
    QList<Resultado> enOrden() const;
};

// El texto de una cabecera de grupo, sin jerga. Lo usan la ventana y el CLI.
QString nombreDeGrupo(ClaseGrupo g);

// ¿Lleva comodines?
bool tieneComodines(const QString& texto);

class Buscador {
public:
    explicit Buscador(Indice& indice);
    ~Buscador();

    // Vuelca el índice a memoria. Hay que llamarlo al arrancar y cada vez que
    // el índice cambie de arriba abajo.
    //
    // **Cuesta segundos con un índice grande**: 1,9 s con setecientos mil
    // archivos, medido en `tst_latencia`. No es trabajo que pueda hacerse en el
    // hilo de una ventana, y por eso existe lo de aquí abajo.
    bool recargar();

    // Se queda con la copia que otro buscador acaba de hacer.
    //
    // ── por qué existe ──────────────────────────────────────────────────────
    //
    // Volcar el índice cuesta un par de segundos y se rehace a menudo: al
    // acabar el escaneo, cuando el vigilante ve un cambio grande, al cambiar un
    // ajuste. Hecho en el hilo de la ventana son un par de segundos de ventana
    // muerta cada vez, y recién instalado eso pasa varias veces seguidas: quien
    // acaba de instalar Lemon pulsa el atajo y no aparece nada.
    //
    // Así que el volcado se hace en otro hilo, sobre otro buscador con su
    // propia conexión al índice —igual que el vigilante—, y cuando está listo
    // se coloca de una vez. Mover trece campos es instantáneo, y así el hilo de
    // la ventana no paga nada.
    //
    // Lo que **no** se trae es lo aprendido sobre permisos: eso es una caché
    // caliente del buscador que está en uso y tirarla sería pagar otra vez unas
    // consultas que ya están hechas.
    void adoptarLaCopiaDe(Buscador& otro);
    // Cuántas entradas hay cargadas.
    int enMemoria() const;
    bool cargado() const { return m_cargado; }

    Resultados buscar(const Consulta& consulta) const;

    // Anota que se abrió algo: es lo que hace subir lo reciente y lo usado.
    bool registrarApertura(const QString& ruta);

    // ── al día sin volver a cargarlo todo ───
    // Cuando el diario del volumen cuenta que apareció o desapareció algo, se
    // aplica sobre la copia en memoria en vez de rehacerla entera: rehacerla
    // cuesta casi un segundo y esto es instantáneo.
    void anadirEntrada(const Entrada& e);
    void quitarEntrada(qint64 id);

    // Los cambios que no se pueden aplicar de uno en uno —renombrar una
    // carpeta con todo lo que cuelga— dejan la copia vieja. Se marca, y se
    // rehace cuando no moleste.
    void marcarSucio() { m_sucio = true; }
    bool estaSucio() const { return m_sucio; }

    // ── permisos al consultar ───────────────────────────────────────────
    //
    // Se filtra **al consultar y no al indexar**: el índice sigue siendo uno
    // solo. Y se filtra sobre lo que se va a enseñar, no sobre todo lo que casa:
    // comprobar los permisos de un millón de coincidencias para enseñar
    // doscientas cuesta la promesa de latencia entera.
    //
    // De fábrica está **apagado**. En un equipo de una sola persona no protege
    // de nadie, y lo que no protege de nadie no se paga.
    void establecerFiltrarPorPermisos(bool si) {
        m_quienPuedeLeer.establecerEncendido(si);
    }
    bool filtraPorPermisos() const { return m_quienPuedeLeer.encendido(); }
    // Alguien tocó la seguridad de algo: lo guardado ya no vale.
    void olvidarLosPermisos() { m_quienPuedeLeer.olvidar(); }

private:
    // Mutable porque `buscar` es `const` y esto es una caché: preguntar dos
    // veces por la misma carpeta da lo mismo, y guardar la respuesta no cambia
    // lo que Lemon contesta.
    mutable QuienPuedeLeer m_quienPuedeLeer;

    // Una entrada del volcado en memoria.
    //
    // Ni la ruta ni el nombre se guardan enteros por fila: el nombre vive en
    // un bloque comun y la carpeta que lo contiene, en un diccionario aparte
    // que se comparte entre todos los archivos de esa carpeta. Un millon de
    // entradas con rutas de verdad ocupa asi la tercera parte, y buscar lee la
    // tercera parte de los bytes.
    struct Fila {
        qint64 id = 0;
        qint64 tamano = 0;
        quint32 nombreDesde = 0;  // dentro de m_nombres
        quint32 nombreLargo = 0;
        quint32 carpeta = 0;      // indice dentro de m_carpetas
        quint8 esCarpeta = 0;
        // Lo que se borro deja su hueco hasta la siguiente carga entera: es mas
        // barato saltarselo que mover setecientos mil elementos.
        quint8 viva = 1;
    };

    struct Tramo {
        quint32 desde = 0;
        quint32 largo = 0;
    };

    // Lo que se sabe de una coincidencia sin haber tocado todavia la base.
    struct Candidato {
        quint32 fila = 0;
        Coincidencia como = Coincidencia::Ninguna;
        qint32 desdeEnNombre = -1;  // en bytes
        qint32 largoEnNombre = 0;
        int preliminar = 0;
    };

    // Recoge candidatos quedandose solo con los mejores.
    //
    // Una palabra corriente —"sys" en un disco de Windows— aparece en cientos
    // de miles de rutas. Guardarlas todas para luego tirar todas menos veinte
    // cuesta mas que buscarlas. Aqui se lleva un monticulo del tamano justo:
    // cada coincidencia se compara con la peor guardada y casi siempre se
    // descarta en esa unica comparacion. Los totales de verdad se cuentan
    // aparte, porque las pestanas los enseñan.
    class Cosecha {
    public:
        explicit Cosecha(size_t tope);
        void anadir(const Candidato& c, bool esCarpeta);

        // Contar una coincidencia **sin guardarla**.
        //
        // El pie dice cuantas hay en total, no cuantas caben en pantalla, asi
        // que lo que no puede entrar en los mejores hay que contarlo igual.
        void soloContar(bool esCarpeta) {
            if (esCarpeta) ++m_carpetas; else ++m_archivos;
        }
        bool lleno() const { return m_mejores.size() >= m_tope; }
        // El peor de los guardados, que es con el unico que hay que comparar.
        // Solo vale si esta lleno.
        int peor() const { return m_mejores.front().preliminar; }

        int carpetas() const { return m_carpetas; }
        int archivos() const { return m_archivos; }
        int total() const { return m_carpetas + m_archivos; }
        std::vector<Candidato>& mejores() { return m_mejores; }

    private:
        std::vector<Candidato> m_mejores;
        size_t m_tope;
        int m_carpetas = 0;
        int m_archivos = 0;
    };

    // Lo que mediria la ruta completa de esa fila, sin llegar a armarla.
    int largoDeLaRuta(const Fila& f) const;

    quint32 indiceDeCarpeta(const QByteArray& plegada);
    void recontarBytes();

    // ── los cajones, como los de una farmacia ───────────────────
    //
    // Buscar recorria el bloque de nombres **entero en cada tecla**: catorce
    // megas y medio con setecientos mil archivos, escribieras lo que
    // escribieras. Y cuanto mas disco, mas recorrido —la cifra crecia con el
    // equipo del que la usa, que es la peor forma de crecer—.
    //
    // Un cajon por cada trozo de tres letras, y dentro los numeros de las
    // filas que lo llevan **en cualquier sitio del nombre**, no solo al
    // principio: Lemon busca por dentro, y un cajon por prefijo no encontraria
    // `la-garita.txt` al escribir `gar`. Escribir tres letras o mas deja de
    // recorrer el bloque y va derecho al cajon.
    //
    // Los numeros van **en diferencia y en varint**: dentro de un cajon las
    // filas suben, y la diferencia entre dos seguidas casi siempre cabe en un
    // byte. En crudo serian cuatro bytes cada una y cuarenta y nueve megas.
    //
    // `ultima` es la ultima fila apuntada: sirve de base para la diferencia y,
    // de paso, para no apuntar dos veces el nombre que lleva el mismo trozo
    // repetido —saldria repetido al buscar—.
    struct Cajon {
        QByteArray apuntes;
        quint32 ultima = 0;
        quint32 cuantas = 0;
    };
    // De donde cae la aguja dentro de un nombre a un candidato puntuado.
    // Lo usan los dos caminos —el cajon y el recorrido entero— y por eso vive
    // aqui: dos copias de esto se separarian a la primera.
    Candidato candidatoDe(size_t fila, qsizetype pos, int nAguja,
                          char32_t primeraDeLaAguja) const;

    // Apuntar un texto en sus cajones, y rehacerlos todos de cero.
    //
    // Sirve igual para los nombres y para las carpetas: lo unico que cambia es
    // en que juego de cajones se apunta y que numero se guarda.
    static void apuntarEnCajones(QHash<quint32, Cajon>* donde, quint32 cual,
                                 const char* texto, int largo);
    void rehacerLosCajones();
    // El cajon mas chico de los que lo escrito obliga a mirar. Devuelve nulo si
    // no se puede usar —menos de tres letras—, y pone `nada` cuando alguno de
    // los trozos no lo lleva nadie, que es una respuesta y no un fallo.
    static const Cajon* cajonMasChico(const QHash<quint32, Cajon>& donde,
                                      const QByteArray& aguja, bool* nada);
    // Lo mismo para un patron con comodines: un nombre que encaje tiene que
    // llevar **todos** los trozos literales del patron, asi que sus cajones
    // valen igual. `*.exe` lleva `.exe`, y ese cajon es el de los ejecutables.
    const Cajon* cajonDeUnPatron(const QByteArray& plegado, bool* nada) const;
    // Atender una consulta por los cajones. Devuelve `false` si no se puede
    // —menos de tres letras— y hay que recorrer el bloque entero.
    bool porLosCajones(const QByteArray& aguja, Cosecha* cosecha,
                       std::vector<bool>* yaVistas) const;

    void reunirPorNombre(const QByteArray& aguja, Cosecha* cosecha,
                         std::vector<bool>* yaVistas) const;
    void reunirPorRuta(const QByteArray& aguja, const std::vector<bool>& yaVistas,
                       Cosecha* cosecha) const;
    void reunirPorPatron(const QString& patron, Cosecha* cosecha, qint64* peso) const;

    // Convierte los mejores candidatos en resultados, que es cuando se va a la
    // base a por los datos completos.
    QList<Resultado> materializar(std::vector<Candidato>& candidatos,
                                  const Consulta& c) const;

    Indice& m_indice;
    // Cuánto se usa cada cosa, en memoria junto al resto.
    QHash<QString, Uso> m_usos;
    bool m_cargado = false;

    // Los nombres plegados, uno tras otro, separados por un salto de linea:
    // un caracter que en un nombre de Windows no puede aparecer, asi que
    // ninguna coincidencia se cuela de una fila a la siguiente.
    QByteArray m_nombres;
    // Las carpetas plegadas, sin repetir, en el mismo formato.
    QByteArray m_carpetas;

    // Cuantas veces sale cada byte en cada bloque. Sirve para empezar a buscar
    // por la letra menos corriente de la consulta: buscar "sys" arrancando por
    // la "s" hace parar el recorrido a cada paso, y arrancando por la "y" no.
    quint32 m_frecNombres[256] = {};
    quint32 m_frecCarpetas[256] = {};

    // Para poder meter algo nuevo sin buscar su carpeta a mano.
    QHash<QByteArray, quint32> m_porCarpeta;
    QHash<qint64, quint32> m_porId;
    bool m_sucio = false;
    std::vector<Tramo> m_tramosCarpeta;
    std::vector<Fila> m_filas;

    QHash<quint32, Cajon> m_cajones;
    // Los mismos cajones para el bloque de carpetas. Medido: recorrerlo era el
    // 73 % de lo que tardaba `garita` una vez arreglados los nombres. Ocupa
    // mucho menos porque las carpetas van sin repetir.
    QHash<quint32, Cajon> m_cajonesCarpeta;

};

}  // namespace lemon
