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
    {Permiso::Navegador, "browser"},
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

        // ── el caso y el paso — sin permiso ──────────────────────────────
        //
        // Estos no tocan nada de fuera: llevan la cuenta de lo que la macro
        // dice de si misma. Pedir permiso para declarar un caso de prueba
        // seria pedir permiso para escribir un comentario.
        //
        // `step_start` y `step_end` **no se escriben a mano**: los pone el
        // intérprete alrededor de la función que envuelve `step`, que es de
        // donde salen el tiempo, la captura y que un paso que falla no tumbe
        // el resto (`Docs/LemonPie.md` §4).
        {"case", "caso", Permiso::Ninguno, 1, 1},
        {"step_start", "paso_empieza", Permiso::Ninguno, 1, 2},
        {"step_end", "paso_acaba", Permiso::Ninguno, 0, 1},
        {"expected", "esperado", Permiso::Ninguno, 1, 1},
        {"actual", "real", Permiso::Ninguno, 1, 1},
        {"selectors", "selectores", Permiso::Ninguno, 1, 1},

        // ── las aserciones — sin permiso ─────────────────────────────────
        //
        // Comparar no toca nada. Lo que dejan escrito al fallar es lo que hace
        // que un reporte se pueda leer sin reproducir a mano.
        {"assert_equal", "afirmar_igual", Permiso::Ninguno, 2, 3},
        {"assert_true", "afirmar_cierto", Permiso::Ninguno, 1, 2},
        {"assert_contains", "afirmar_contiene", Permiso::Ninguno, 2, 3},
        {"assert_match", "afirmar_casa", Permiso::Ninguno, 2, 3},
        {"assert_rows", "afirmar_filas", Permiso::Ninguno, 2, 3},
        {"assert_visible", "afirmar_se_ve", Permiso::Navegador, 1, 2},
        {"assert_options", "afirmar_opciones", Permiso::Navegador, 2, 3},
        {"assert_selected", "afirmar_elegido", Permiso::Navegador, 2, 3},

        // ── la evidencia ─────────────────────────────────────────────────
        //
        // Cada una lleva **el permiso de lo que hace**, no el de adjuntar.
        // `evidence.query` consulta una base y por eso pide `db`; `evidence.shot`
        // mira la pantalla del navegador y por eso pide `browser`. Darles a
        // todas el mismo permiso convertiria adjuntar una nota en una puerta a
        // la base de datos.
        {"evidence_note", "evidencia_nota", Permiso::Ninguno, 1, 1},
        {"evidence_table", "evidencia_tabla", Permiso::Ninguno, 1, 2},
        {"evidence_json", "evidencia_json", Permiso::Ninguno, 1, 2},
        {"evidence_file", "evidencia_archivo", Permiso::Leer, 1, 2},
        {"evidence_query", "evidencia_consulta", Permiso::Base, 2, 3},
        {"evidence_shot", "evidencia_captura", Permiso::Navegador, 0, 1},

        // ── el navegador — permiso: browser ──────────────────────────────
        //
        // Los verbos de `Docs/LemonPie.md` §8. Todos con el mismo permiso, y
        // ese permiso lleva ademas su lista de sitios: tenerlo no basta para
        // llegar a ningun lado.

        // Navegar
        {"web_go", "web_ir", Permiso::Navegador, 1, 1},
        {"web_back", "web_atras", Permiso::Navegador, 0, 0},
        {"web_forward", "web_adelante", Permiso::Navegador, 0, 0},
        {"web_reload", "web_recargar", Permiso::Navegador, 0, 0},
        {"web_url", "web_direccion", Permiso::Navegador, 0, 0},
        {"web_title", "web_titulo", Permiso::Navegador, 0, 0},

        // Esperar. **A una condicion, nunca durmiendo**: una suite con esperas
        // fijas falla en la maquina de otro.
        {"web_wait", "web_esperar", Permiso::Navegador, 1, 2},
        {"web_wait_gone", "web_esperar_que_se_vaya", Permiso::Navegador, 1, 2},
        {"web_wait_url", "web_esperar_direccion", Permiso::Navegador, 1, 2},
        {"web_wait_idle", "web_esperar_quieta", Permiso::Navegador, 0, 1},

        // Actuar
        {"web_click", "web_clic", Permiso::Navegador, 1, 2},
        {"web_double_click", "web_clic_doble", Permiso::Navegador, 1, 2},
        {"web_right_click", "web_clic_derecho", Permiso::Navegador, 1, 2},
        {"web_hover", "web_encima", Permiso::Navegador, 1, 2},
        {"web_type", "web_escribir", Permiso::Navegador, 2, 3},
        {"web_clear", "web_limpiar", Permiso::Navegador, 1, 2},
        {"web_key", "web_tecla", Permiso::Navegador, 1, 1},
        {"web_check", "web_marcar", Permiso::Navegador, 1, 3},

        // Desplegables. Las tres formas de elegir no son intercambiables y por
        // eso son tres verbos y no uno con una opcion.
        {"web_select", "web_elegir", Permiso::Navegador, 2, 3},
        {"web_select_text", "web_elegir_texto", Permiso::Navegador, 2, 3},
        {"web_select_index", "web_elegir_posicion", Permiso::Navegador, 2, 3},
        {"web_select_many", "web_elegir_varios", Permiso::Navegador, 2, 3},
        {"web_deselect", "web_desElegir", Permiso::Navegador, 2, 3},
        {"web_options", "web_opciones", Permiso::Navegador, 1, 2},
        {"web_selected", "web_elegido", Permiso::Navegador, 1, 2},

        // Desplazar
        {"web_scroll_to", "web_desplazar_a", Permiso::Navegador, 1, 2},
        {"web_scroll_by", "web_desplazar", Permiso::Navegador, 2, 2},
        {"web_scroll_end", "web_desplazar_al_final", Permiso::Navegador, 0, 0},

        // Leer
        {"web_text", "web_texto", Permiso::Navegador, 1, 2},
        {"web_value", "web_valor", Permiso::Navegador, 1, 2},
        {"web_attr", "web_atributo", Permiso::Navegador, 2, 3},
        {"web_count", "web_cuantos", Permiso::Navegador, 1, 2},
        {"web_exists", "web_existe", Permiso::Navegador, 1, 2},
        {"web_visible", "web_se_ve", Permiso::Navegador, 1, 2},
        {"web_all_text", "web_todos_los_textos", Permiso::Navegador, 1, 2},

        // La salida de emergencia, como `run` en las macros. No lleva permiso
        // aparte —ya se esta dentro del navegador— pero lo que hace **queda en
        // el reporte**, para que se vea que se hizo fuera del vocabulario.
        {"web_eval", "web_evaluar", Permiso::Navegador, 1, 1},

        // Estado del navegador. Inyectar una cookie de sesion es lo que permite
        // saltarse el login en los otros veinte casos.
        {"web_cookie_set", "web_cookie_poner", Permiso::Navegador, 2, 3},
        {"web_cookie_get", "web_cookie_leer", Permiso::Navegador, 1, 1},
        {"web_cookie_clear", "web_cookie_borrar", Permiso::Navegador, 0, 0},
        {"web_storage_set", "web_guardar", Permiso::Navegador, 2, 2},
        {"web_storage_get", "web_leer_guardado", Permiso::Navegador, 1, 1},
        {"web_storage_clear", "web_borrar_guardado", Permiso::Navegador, 0, 0},
        {"web_header", "web_cabecera", Permiso::Navegador, 2, 2},
        {"web_viewport", "web_ventana", Permiso::Navegador, 2, 2},

        // Marcos y dialogos
        {"web_frame", "web_marco", Permiso::Navegador, 1, 1},
        {"web_frame_main", "web_marco_principal", Permiso::Navegador, 0, 0},
        {"web_dialog", "web_dialogo", Permiso::Navegador, 1, 2},

        // Capturar
        {"web_shot", "web_captura", Permiso::Navegador, 0, 1},
        {"web_shot_full", "web_captura_entera", Permiso::Navegador, 0, 1},
        {"web_shot_element", "web_captura_de", Permiso::Navegador, 1, 2},
        {"web_pdf", "web_pdf_de_la_pagina", Permiso::Navegador, 0, 1},

        {"add_favorite", "anadir_favorito", Permiso::Favoritos, 1, 2},
        {"remove_favorite", "quitar_favorito", Permiso::Favoritos, 1, 1},
    };
    return c;
}

const QList<QByteArray>& familiasDeVerbos() {
    static const QList<QByteArray> f = {"api", "db", "web", "evidence"};
    return f;
}

const DefinicionVerbo* buscarVerbo(const QString& nombre) {
    for (const DefinicionVerbo& d : catalogoDeVerbos()) {
        if (nombre == QLatin1String(d.nombre) || nombre == QLatin1String(d.alias))
            return &d;
    }
    return nullptr;
}

}  // namespace lemon
