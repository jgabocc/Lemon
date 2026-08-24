#include "Verbos.h"

#include <QHash>

namespace lemon {
namespace {

struct Par {
    Permiso p;
    const char* nombre;
};

const Par kPermisos[] = {
    {Permiso::Ninguno, ""},          {Permiso::Leer, "read"},
    {Permiso::Abrir, "open"},        {Permiso::Mover, "move"},
    {Permiso::Papelera, "trash"},    {Permiso::Favoritos, "favorites"},
    {Permiso::Portapapeles, "clipboard"}, {Permiso::Ejecutar, "run"},
    {Permiso::Red, "net"},
    {Permiso::Base, "db"},
};

}  // namespace

QString nombreDePermiso(Permiso p) {
    for (const Par& x : kPermisos)
        if (x.p == p) return QString::fromLatin1(x.nombre);
    return {};
}

bool permisoDesdeNombre(const QString& nombre, Permiso* fuera) {
    for (const Par& x : kPermisos) {
        if (nombre == QLatin1String(x.nombre) && x.p != Permiso::Ninguno) {
            if (fuera) *fuera = x.p;
            return true;
        }
    }
    return false;
}

const QList<DefinicionVerbo>& catalogoDeVerbos() {
    static const QList<DefinicionVerbo> c = {
        // ── buscar y mirar — permiso: read ──────────────────────────────
        {"search", "buscar", Permiso::Leer, 1, 2},
        {"details", "detalles", Permiso::Leer, 1, 1},
        {"exists", "existe", Permiso::Leer, 1, 1},
        {"folder", "carpeta", Permiso::Leer, 1, 1},
        {"favorites", "favoritos", Permiso::Leer, 0, 0},

        // ── actuar — permiso: open ──────────────────────────────────────
        {"open", "abrir", Permiso::Abrir, 1, 1},
        {"open_with", "abrir_con", Permiso::Abrir, 2, 2},
        {"reveal", "mostrar_en_carpeta", Permiso::Abrir, 1, 1},

        // ── el portapapeles ─────────────────────────────────────────────
        //
        // §5 los agrupa bajo «actuar — permiso: open» y §6 declara un permiso
        // `clipboard` que dice, literalmente, «copiar al portapapeles». Manda
        // §6: es la tabla de permisos, y es la que ve el usuario en la pantalla
        // que los concede. Que «esta macro puede copiar al portapapeles» se
        // conceda por separado de «esta macro puede abrir cosas» es además lo
        // que uno esperaria, y por el portapapeles pasan contrasenas.
        {"copy_path", "copiar_ruta", Permiso::Portapapeles, 1, 1},
        {"copy", "copiar", Permiso::Portapapeles, 1, 1},

        // ── mover cosas — permiso: move ─────────────────────────────────
        {"move", "mover", Permiso::Mover, 2, 2},
        {"copy_file", "copiar_archivo", Permiso::Mover, 2, 2},
        {"make_folder", "crear_carpeta", Permiso::Mover, 1, 1},
        {"rename", "renombrar", Permiso::Mover, 2, 2},

        // ── tirar cosas — permiso: trash ────────────────────────────────
        {"trash", "a_la_papelera", Permiso::Papelera, 1, 1},

        // ── hablar con quien la ejecuta — sin permiso ───────────────────
        //
        // Decir algo por el pie de la ventana no alcanza nada de nadie. Pedir
        // permiso para eso seria pedirlo para todo.
        {"say", "decir", Permiso::Ninguno, 1, 1},
        // El mensaje de Lemon: la ventana aparece con su animacion, la barra
        // dice una frase y se va sola. Es lo que ya hace `avisarYDesaparecer`;
        // aqui solo se le abre la puerta.
        //
        // **Con la ventana cerrada no la abre.** La regla 4 y §11.3: nada
        // interrumpe, y una macro que corre sin ventana no la trae de vuelta.
        {"message", "mensaje", Permiso::Ninguno, 1, 2},
        {"progress", "avanzando", Permiso::Ninguno, 2, 3},
        {"ask", "preguntar", Permiso::Ninguno, 1, 2},
        {"pick_file", "elegir_archivo", Permiso::Ninguno, 0, 1},

        // ── favoritos y alias — permiso: favorites ──────────────────────
        // ── la salida a Windows ──────────────────────────────────
        //
        // Con esto una macro alcanza **todo Windows**, y es todo el riesgo
        // junto. Por eso llega el ultimo, por eso tiene permiso propio y por eso
        // ese permiso no se concede nunca en silencio (`MACROS.md` §6).
        {"run", "ejecutar", Permiso::Ejecutar, 1, 1},

        // ── las peticiones a APIs (fase F) ─────────────────────────
        //
        // Encadenar dos llamadas **es una macro**, no un lenguaje de plantillas:
        // ya hay un lenguaje con su proceso y sus permisos declarados, y
        // `{{anterior.datos.id}}` seria inventar otro peor.
        //
        // Los dos piden `net`, **con su lista de dominios**: un permiso de red
        // sin decir a donde es un permiso para ir a cualquier sitio.
        {"api_run", "api_ejecutar", Permiso::Red, 1, 2},
        {"api_request", "api_peticion", Permiso::Red, 1, 1},

        // ── las bases de datos (fase G) ───────────────────────
        //
        // `db` es un permiso declarado **con su lista de conexiones**, igual
        // que `net` lo es con su lista de dominios: un permiso de base de datos
        // sin decir a cual es un permiso para entrar en todas, y en una de
        // ellas estan los clientes.
        //
        // Y las escrituras respetan las mismas reglas que la consola: si la
        // conexion no es escribible, la macro tampoco escribe. Que lo pida una
        // macro no la convierte en otra cosa.
        {"db_query", "db_consulta", Permiso::Base, 1, 3},
        {"db_schema", "db_esquema", Permiso::Base, 1, 2},

        {"add_favorite", "anadir_favorito", Permiso::Favoritos, 1, 2},
        {"remove_favorite", "quitar_favorito", Permiso::Favoritos, 1, 1},
    };
    return c;
}

const DefinicionVerbo* buscarVerbo(const QString& nombre) {
    for (const DefinicionVerbo& d : catalogoDeVerbos()) {
        if (nombre == QLatin1String(d.nombre) || nombre == QLatin1String(d.alias))
            return &d;
    }
    return nullptr;
}

}  // namespace lemon
