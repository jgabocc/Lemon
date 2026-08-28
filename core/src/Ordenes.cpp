#include "lemon/Ordenes.h"

#include "lemon/Textos.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>

namespace lemon {

namespace {

// La opción que llevan todas: pedir la salida en JSON.
Opcion enJson() {
    return {QStringLiteral("json"), false,
            T(Txt::ayuda_json), {}};
}

Opcion conValor(const QString& nombre, const QString& queHace,
                const QString& ejemplo) {
    return {nombre, true, queHace, ejemplo};
}

Opcion sinValor(const QString& nombre, const QString& queHace) {
    return {nombre, false, queHace, {}};
}

QList<DefinicionOrden> construirCatalogo() {
    QList<DefinicionOrden> c;

    // ── la ventana ──────────────────────────────────────────────────────
    c.append({QStringLiteral("show"), T(Txt::ayuda_show),
              QStringLiteral("lemon show"), 0, 0, {enJson()}, {}});
    c.append({QStringLiteral("hide"), T(Txt::ayuda_hide),
              QStringLiteral("lemon hide"), 0, 0, {enJson()}, {}});
    c.append({QStringLiteral("toggle"),
              T(Txt::ayuda_toggle),
              QStringLiteral("lemon toggle"), 0, 0, {enJson()}, {}});
    c.append({QStringLiteral("quit"), T(Txt::ayuda_quit),
              QStringLiteral("lemon quit"), 0, 0, {enJson()}, {}});

    // ── buscar ──────────────────────────────────────────────────────────
    c.append({QStringLiteral("search"),
              T(Txt::ayuda_search),
              QStringLiteral("lemon search <query> [options]"), 1, 1,
              {sinValor(QStringLiteral("apps"), T(Txt::ayuda_apps)),
               sinValor(QStringLiteral("files"), T(Txt::ayuda_files)),
               sinValor(QStringLiteral("folders"), T(Txt::ayuda_folders)),
               sinValor(QStringLiteral("favorites"), T(Txt::ayuda_favorites)),
               sinValor(QStringLiteral("content"),
                        T(Txt::ayuda_content)),
               conValor(QStringLiteral("limit"),
                        T(Txt::ayuda_limit),
                        QStringLiteral("n")),
               conValor(QStringLiteral("sort"),
                        T(Txt::ayuda_sort),
                        QStringLiteral("how")),
               enJson()},
              {QStringLiteral("lemon search \"*.jpg\" --limit 50"),
               QStringLiteral("lemon search factura --content --json")}});

    // ── actuar ──────────────────────────────────────────────────────────
    c.append({QStringLiteral("open"),
              T(Txt::ayuda_open),
              QStringLiteral("lemon open <path|#n> [--with <app>]"), 1, 1,
              {conValor(QStringLiteral("with"), T(Txt::ayuda_with),
                        QStringLiteral("app")),
               enJson()},
              {QStringLiteral("lemon open #1"),
               QStringLiteral("lemon open D:\\notes.txt --with Notepad")}});
    c.append({QStringLiteral("reveal"),
              T(Txt::ayuda_reveal),
              QStringLiteral("lemon reveal <path>"), 1, 1, {enJson()}, {}});
    c.append({QStringLiteral("copy-path"), T(Txt::ayuda_copyPath),
              QStringLiteral("lemon copy-path <path>"), 1, 1, {enJson()}, {}});
    c.append({QStringLiteral("trash"), T(Txt::ayuda_trash),
              QStringLiteral("lemon trash <path> [--yes]"), 1, 1,
              {sinValor(QStringLiteral("yes"), T(Txt::ayuda_yes)),
               enJson()},
              {}});
    c.append({QStringLiteral("delete"),
              T(Txt::ayuda_delete),
              QStringLiteral("lemon delete <path> --yes"), 1, 1,
              {sinValor(QStringLiteral("yes"),
                        T(Txt::ayuda_yesObligatoria)),
               enJson()},
              {}});
    c.append({QStringLiteral("assoc"),
              T(Txt::ayuda_assoc),
              QStringLiteral("lemon assoc set <extension> <app> | list | clear <extension>"),
              1, 3, {enJson()},
              {QStringLiteral("lemon assoc set .psd Photopea"),
               QStringLiteral("lemon assoc list")}});

    // ── dónde se abren las cosas ──────────────────────────────
    //
    // Las reglas —qué abre cada tipo de archivo— siguen en `assoc`, que ya
    // existía. Aquí solo se ve la lista y se añade o se quita un programa que
    // Windows no tenga indexado.
    c.append({QStringLiteral("destinations"), T(Txt::ayuda_destinations),
              QStringLiteral("lemon destinations list|add <exe>|remove <name>"), 1, 2,
              {enJson()},
              {QStringLiteral("lemon destinations list --json"),
               QStringLiteral("lemon destinations add \"C:\\Apps\\editor.exe\"")}});

    // ── favoritos ───────────────────────────────────────────────────────
    c.append({QStringLiteral("fav"), T(Txt::ayuda_fav),
              QStringLiteral("lemon fav add|remove|list|move|order|alias|unalias [...]"),
              1, 3, {enJson()},
              {QStringLiteral("lemon fav add D:\\Projects"),
               QStringLiteral("lemon fav move D:\\Projects 0"),
               QStringLiteral("lemon fav order alpha"),
               QStringLiteral("lemon fav alias D:\\Projects\\atsol tolls"),
               QStringLiteral("lemon fav unalias tolls")}});

    // ── el portapapeles ──────────────────────────────────────
    c.append({QStringLiteral("clip"),
              T(Txt::ayuda_clip),
              QStringLiteral("lemon clip list|copy|pin|unpin|remove|clear [#n]"),
              0, 2, {enJson()},
              {QStringLiteral("lemon clip list"),
               QStringLiteral("lemon clip copy #2"),
               QStringLiteral("lemon clip pin #1"),
               QStringLiteral("lemon clip clear")}});

    // ── el índice ───────────────────────────────────────────────────────
    c.append({QStringLiteral("index"), T(Txt::ayuda_index),
              QStringLiteral("lemon index status|rebuild|pause|resume|add|exclude|"
                             "include|paths [...]"),
              1, 2,
              {conValor(QStringLiteral("drive"), T(Txt::ayuda_drive),
                        QStringLiteral("C:")),
               enJson()},
              {QStringLiteral("lemon index status --json"),
               QStringLiteral("lemon index rebuild --drive D:"),
               QStringLiteral("lemon index exclude node_modules")}});

    // ── herramientas ────────────────────────────────────
    //
    // No instala nada por su cuenta: deja la lista puesta en la ventana para
    // que se elija y se confirme ahí. Lo que toca el sistema lo pide siempre
    // una persona mirando.
    c.append({QStringLiteral("install"),
              T(Txt::ayuda_install),
              QStringLiteral("lemon install [what] [--list]"), 0, 1,
              {sinValor(QStringLiteral("list"),
                        T(Txt::ayuda_list)),
               enJson()},
              {QStringLiteral("lemon install --list --json"),
               QStringLiteral("lemon install git")}});

    // ── los flujos ─────────────────────────────────────────
    //
    // Encadenar una consulta, una peticion y una macro. Vive en la consola
    // igual que en la barra porque **es donde mas vale**: un flujo es lo que se
    // deja corriendo por la noche desde el planificador de tareas.
    c.append({QStringLiteral("flow"), T(Txt::ayuda_flow),
              QStringLiteral("lemon flow list | show <name> | run <name>"), 1, 2,
              {sinValor(QStringLiteral("yes"), T(Txt::ayuda_flowYes)), enJson()},
              {QStringLiteral("lemon flow list"),
               QStringLiteral("lemon flow show alta-cliente"),
               QStringLiteral("lemon flow run alta-cliente --yes")}});

    // ── Lemon Pie ──────────────────────────────────────────
    //
    // Un caso de prueba web, con su informe. Vive en la consola **antes que en
    // ninguna otra parte**: lo que se lanza desde el planificador de tareas o
    // desde un agente de integración continua es esto, y ahí no hay escritorio.
    //
    // Por eso no levanta la ventana ni la necesita. La atiende la propia
    // consola, que arranca `lemon-web` y le pasa el archivo.
    //
    // Y el código de salida es la mitad del valor: cero si todos los casos
    // pasaron, uno si alguno falló, **dos si ni siquiera se pudo correr** —que
    // es distinto, y quien lo recibe tiene que poder distinguirlo—.
    c.append({QStringLiteral("pie"), T(Txt::ayuda_pie),
              QStringLiteral("lemon pie run <file>"), 1, 2,
              {conValor(QStringLiteral("report"), T(Txt::ayuda_pieInforme),
                        QStringLiteral("file")),
               conValor(QStringLiteral("project"), T(Txt::ayuda_pieProyecto),
                        QStringLiteral("name")),
               conValor(QStringLiteral("env"), T(Txt::ayuda_pieEntorno),
                        QStringLiteral("name")),
               sinValor(QStringLiteral("headless"), T(Txt::ayuda_pieSinVentana)),
               enJson()},
              {QStringLiteral("lemon pie run casos\\login.lua"),
               QStringLiteral("lemon pie run casos\\login.lua --report informe.html"),
               QStringLiteral("lemon pie run casos\\login.lua --headless --json")}});

    // ── probar la interfaz ─────────────────────────────────
    //
    // Un caso es un archivo de texto con pasos. `ui` mueve la ventana un paso
    // cada vez, que es lo que hace falta para depurar un caso que falla.
    c.append({QStringLiteral("test"), T(Txt::ayuda_test),
              QStringLiteral("lemon test run <file|folder> | list <folder>"), 1, 2,
              {conValor(QStringLiteral("report"), T(Txt::ayuda_report),
                        QStringLiteral("folder")),
               enJson()},
              {QStringLiteral("lemon test run pruebas\\ui"),
               QStringLiteral("lemon test run pruebas\\ui --report informe --json")}});
    c.append({QStringLiteral("ui"), T(Txt::ayuda_ui),
              QStringLiteral("lemon ui <verb> [value]"),
              1, 3, {enJson()},
              {QStringLiteral("lemon ui key Ctrl+Enter"),
               QStringLiteral("lemon ui read footer"),
               QStringLiteral("lemon ui state --json")}});

    // ── macros ────────────────────────────────────────
    //
    // Todo lo de la ventana se puede desde aquí (2.6), y **sin ventana**: si la
    // tubería no responde, la macro corre en el propio proceso. Lo único que no
    // cruza esa puerta son los permisos: desde la consola no se conceden.
    c.append({QStringLiteral("macro"), T(Txt::ayuda_macro),
              QStringLiteral("lemon macro run <name>|--source <lua> | add <file>"
                             " | list | save | star | unstar | rm"
                             " | stop | status"),
              1, 2,
              {conValor(QStringLiteral("source"), T(Txt::ayuda_source),
                        QStringLiteral("lua")),
               conValor(QStringLiteral("alias"), T(Txt::ayuda_alias),
                        QStringLiteral("alias")),
               conValor(QStringLiteral("input"), T(Txt::ayuda_macroInput),
                        QStringLiteral("json")),
               enJson()},
              {QStringLiteral("lemon macro list --json"),
               QStringLiteral("lemon macro add ordenar.lua"),
               QStringLiteral("lemon macro run ordenar-las-descargas"),
               QStringLiteral("lemon macro star ordenar-las-descargas")}});

    // ── el registro de la empresa ───────────────────────────────────────
    c.append({QStringLiteral("audit"), T(Txt::ayuda_audit),
              QStringLiteral("lemon audit list|export|purge [--user <who>]"), 1, 2,
              {conValor(QStringLiteral("user"), T(Txt::ayuda_auditUser),
                        QStringLiteral("user")),
               enJson()},
              {QStringLiteral("lemon audit list --json"),
               QStringLiteral("lemon audit export --user ana"),
               QStringLiteral("lemon audit purge --user ana")}});

    // ── las bases de datos ──────────────────────────────────────
    //
    // Tiene que valer **sin la ventana**: en un agente de integracion
    // continua no hay sesion grafica, y ahi es donde mas vale poder
    // preguntarle algo a una base sin instalar un cliente entero.
    // ── las peticiones a APIs ────────────────────────────────────
    //
    // Tambien **sin la ventana**: un marco de pruebas termina y ejecuta
    // `lemon api run reporte-slack`. El codigo de salida sale del estado
    // HTTP, para que un script no tenga que ponerse a leer el texto.
    // ── el banco de pruebas ──────────────────────────────────────
    //
    // **Sin la ventana**, para los modulos que no la necesiten: un banco
    // que solo corre con la ventana delante no corre en un agente de
    // integracion continua, que es donde una regresion se caza el dia que
    // entra y no tres semanas despues.
    c.append({QStringLiteral("bench"), T(Txt::ayuda_bench),
              QStringLiteral("lemon bench list|run [module]|compare [a] [b]"),
              1, 3, {enJson()},
              {QStringLiteral("lemon bench list"),
               QStringLiteral("lemon bench run busqueda"),
               QStringLiteral("lemon bench run --json"),
               QStringLiteral("lemon bench compare")}});

    c.append({QStringLiteral("api"), T(Txt::ayuda_api),
              QStringLiteral("lemon api list|run|rm|env|cred [...]"), 1, 3,
              {conValor(QStringLiteral("env"), T(Txt::ayuda_apiEnv),
                        QStringLiteral("staging")),
               conValor(QStringLiteral("confirm"), T(Txt::ayuda_apiConfirm),
                        QStringLiteral("production")),
               conValor(QStringLiteral("timeout"), T(Txt::ayuda_apiTimeout),
                        QStringLiteral("30")),
               sinValor(QStringLiteral("yes"), T(Txt::ayuda_apiYes)),
               sinValor(QStringLiteral("production"), T(Txt::ayuda_apiProd)),
               sinValor(QStringLiteral("no-production"), T(Txt::ayuda_apiNoProd)),
               enJson()},
              {QStringLiteral("lemon api list --json"),
               QStringLiteral("lemon api run crear-cliente --env staging"),
               QStringLiteral("lemon api env staging https://pruebas.ejemplo.com"),
               QStringLiteral("lemon api cred nuestra-api")}});

    c.append({QStringLiteral("db"), T(Txt::ayuda_db),
              QStringLiteral("lemon db add|list|rm|default|test|refresh|schema|query [...]"),
              1, 3,
              {conValor(QStringLiteral("limit"), T(Txt::ayuda_dbLimit),
                        QStringLiteral("200")),
               conValor(QStringLiteral("confirm"), T(Txt::ayuda_dbConfirm),
                        QStringLiteral("name")),
               sinValor(QStringLiteral("writable"), T(Txt::ayuda_dbWritable)),
               sinValor(QStringLiteral("production"), T(Txt::ayuda_dbProduction)),
               enJson()},
              {QStringLiteral("lemon db add sales \"postgres://ana@server/sales\""),
               QStringLiteral("lemon db list --json"),
               QStringLiteral("lemon db test sales"),
               QStringLiteral("lemon db refresh sales"),
               QStringLiteral("lemon db schema sales customers"),
               QStringLiteral("lemon db query sales \"SELECT * FROM customers\"")}});

    // ── comandos ────────────────────────────────────────────────────────
    c.append({QStringLiteral("run"), T(Txt::ayuda_run),
              QStringLiteral("lemon run \"<command>\" [--stream]"), 1, 1,
              {sinValor(QStringLiteral("stream"),
                        T(Txt::ayuda_stream)),
               enJson()},
              {QStringLiteral("lemon run \"Get-Date\""),
               QStringLiteral("lemon run \"winget upgrade --all\" --stream")}});
    c.append({QStringLiteral("session"), T(Txt::ayuda_session),
              QStringLiteral("lemon session start|stop|status"), 1, 1, {enJson()}, {}});

    // ── configuración ───────────────────────────────────────────────────
    c.append({QStringLiteral("config"), T(Txt::ayuda_config),
              QStringLiteral("lemon config list|get|set|reset [...]"), 1, 3, {enJson()},
              {QStringLiteral("lemon config list --json"),
               QStringLiteral("lemon config set theme light"),
               QStringLiteral("lemon config reset hotkey.open")}});

    // ── sistema ─────────────────────────────────────────────────────────
    c.append({QStringLiteral("theme"), T(Txt::ayuda_theme),
              QStringLiteral("lemon theme dark|light|auto"), 0, 1, {enJson()}, {}});
    c.append({QStringLiteral("hotkey"), T(Txt::ayuda_hotkey),
              QStringLiteral("lemon hotkey set \"Ctrl+Shift+Space\""), 1, 2, {enJson()},
              {}});
    c.append({QStringLiteral("startup"), T(Txt::ayuda_startup),
              QStringLiteral("lemon startup on|off"), 0, 1, {enJson()}, {}});
    c.append({QStringLiteral("context-menu"),
              T(Txt::ayuda_contextMenu),
              QStringLiteral("lemon context-menu install|uninstall"), 0, 1, {enJson()},
              {}});
    c.append({QStringLiteral("doctor"),
              T(Txt::ayuda_doctor),
              QStringLiteral("lemon doctor"), 0, 0, {enJson()}, {}});
    c.append({QStringLiteral("version"), T(Txt::ayuda_version),
              QStringLiteral("lemon version"), 0, 0, {enJson()}, {}});

    return c;
}

// Los nombres de siempre, en español.
//
// No son una etapa de transición ni están en desuso: valen igual que los
// canónicos y van a seguir valiendo. Lo que no hacen es salir en la ayuda como
// si fueran otra orden, ni viajar por dentro: en cuanto se entiende lo que se
// escribió, todo pasa a ser el nombre inglés.
QHash<QString, QStringList> aliasDeLasOrdenes() {
    return {
        {QStringLiteral("show"), {QStringLiteral("mostrar")}},
        {QStringLiteral("hide"), {QStringLiteral("esconder")}},
        {QStringLiteral("toggle"), {QStringLiteral("alternar")}},
        {QStringLiteral("quit"), {QStringLiteral("salir")}},
        {QStringLiteral("search"), {QStringLiteral("buscar")}},
        {QStringLiteral("open"), {QStringLiteral("abrir")}},
        {QStringLiteral("reveal"), {QStringLiteral("ubicar")}},
        {QStringLiteral("copy-path"), {QStringLiteral("copiar-ruta")}},
        {QStringLiteral("trash"), {QStringLiteral("papelera")}},
        {QStringLiteral("delete"), {QStringLiteral("borrar")}},
        {QStringLiteral("assoc"), {QStringLiteral("asociar")}},
        {QStringLiteral("fav"), {QStringLiteral("favoritos")}},
        {QStringLiteral("destinations"), {QStringLiteral("destinos")}},
        {QStringLiteral("test"), {QStringLiteral("prueba")}},
        {QStringLiteral("macro"), {QStringLiteral("macros")}},
        {QStringLiteral("clip"), {QStringLiteral("portapapeles")}},
        {QStringLiteral("index"), {QStringLiteral("indice")}},
        {QStringLiteral("db"), {QStringLiteral("base"), QStringLiteral("bd")}},
        {QStringLiteral("api"), {QStringLiteral("peticion")}},
        {QStringLiteral("bench"), {QStringLiteral("banco")}},
        {QStringLiteral("install"), {QStringLiteral("instalar")}},
        {QStringLiteral("run"), {QStringLiteral("ejecutar")}},
        {QStringLiteral("session"), {QStringLiteral("sesion")}},
        {QStringLiteral("config"), {QStringLiteral("configuracion")}},
        {QStringLiteral("theme"), {QStringLiteral("tema")}},
        {QStringLiteral("hotkey"), {QStringLiteral("atajo")}},
        {QStringLiteral("startup"), {QStringLiteral("arranque")}},
        {QStringLiteral("context-menu"), {QStringLiteral("menu-contextual")}},
        {QStringLiteral("doctor"), {QStringLiteral("revision")}},
        {QStringLiteral("version"), {QStringLiteral("version")}},
    };
}

// Y lo mismo con las banderas. Van por nombre, no por orden: `--limite` es
// `--limit` la lleve quien la lleve.
QHash<QString, QStringList> aliasDeLasBanderas() {
    return {
        {QStringLiteral("limit"), {QStringLiteral("limite")}},
        {QStringLiteral("files"), {QStringLiteral("archivos")}},
        {QStringLiteral("folders"), {QStringLiteral("carpetas")}},
        {QStringLiteral("favorites"), {QStringLiteral("favoritos")}},
        {QStringLiteral("content"), {QStringLiteral("contenido")}},
        {QStringLiteral("sort"), {QStringLiteral("command")}},
        {QStringLiteral("with"), {QStringLiteral("con")}},
        {QStringLiteral("yes"), {QStringLiteral("si")}},
        {QStringLiteral("drive"), {QStringLiteral("unidad")}},
        {QStringLiteral("stream"), {QStringLiteral("en-vivo")}},
    };
}

QList<DefinicionOrden> catalogoConAlias() {
    QList<DefinicionOrden> c = construirCatalogo();
    const QHash<QString, QStringList> deOrdenes = aliasDeLasOrdenes();
    const QHash<QString, QStringList> deBanderas = aliasDeLasBanderas();

    for (DefinicionOrden& d : c) {
        // "version" es la misma palabra en los dos idiomas; no hace falta.
        for (const QString& a : deOrdenes.value(d.nombre))
            if (a != d.nombre) d.alias.append(a);
        for (Opcion& o : d.opciones) o.alias = deBanderas.value(o.nombre);
    }
    return c;
}

}  // namespace

QString subordenDeMacro(const QString& que) {
    static const QHash<QString, QString> kAlias = {
        {QStringLiteral("ejecutar"), QStringLiteral("run")},
        {QStringLiteral("correr"), QStringLiteral("run")},
        {QStringLiteral("lista"), QStringLiteral("list")},
        {QStringLiteral("listar"), QStringLiteral("list")},
        {QStringLiteral("anadir"), QStringLiteral("add")},
        {QString::fromUtf8("aÃ±adir"), QStringLiteral("add")},
        {QStringLiteral("guardar"), QStringLiteral("save")},
        {QStringLiteral("marcar"), QStringLiteral("star")},
        {QStringLiteral("desmarcar"), QStringLiteral("unstar")},
        {QStringLiteral("quitar"), QStringLiteral("rm")},
        {QStringLiteral("borrar"), QStringLiteral("rm")},
        {QStringLiteral("parar"), QStringLiteral("stop")},
        {QStringLiteral("cortar"), QStringLiteral("stop")},
        {QStringLiteral("estado"), QStringLiteral("status")},
    };
    const QString limpio = que.trimmed().toLower();
    return kAlias.value(limpio, limpio);
}

const QList<DefinicionOrden>& catalogoDeOrdenes() {
    // Se guarda hecho, pero atado al idioma con el que se hizo: dentro de la
    // ventana se puede cambiar de idioma sin reiniciar, y entonces esto se
    // quedaría explicando las órdenes en el idioma de antes.
    static QList<DefinicionOrden> c;
    static QString suIdioma;
    if (c.isEmpty() || suIdioma != Textos::idioma()) {
        c = catalogoConAlias();
        suIdioma = Textos::idioma();
    }
    return c;
}

const DefinicionOrden* buscarOrden(const QString& nombre) {
    for (const DefinicionOrden& d : catalogoDeOrdenes())
        if (d.nombre == nombre) return &d;
    // Y después por sus nombres de siempre. Primero los canónicos, para que un
    // alias nunca pueda tapar a una orden de verdad.
    for (const DefinicionOrden& d : catalogoDeOrdenes())
        if (d.alias.contains(nombre)) return &d;
    return nullptr;
}

// ── entender lo que se escribió ─────────────────────────────────────────────

int Peticion::numero(const QString& opcion, int siNo) const {
    bool bien = false;
    const int n = opciones.value(opcion).toInt(&bien);
    return bien ? n : siNo;
}

bool analizarOrden(const QStringList& argumentos, Peticion* fuera, QString* errorFuera) {
    const auto fallar = [&](const QString& texto) {
        if (errorFuera) *errorFuera = texto;
        return false;
    };

    if (argumentos.isEmpty()) return fallar(T(Txt::ayuda_nadaPedido));

    const QString nombre = argumentos.first();
    const DefinicionOrden* def = buscarOrden(nombre);
    if (!def)
        return fallar(F(Txt::ayuda_noEsOrden).con(QStringLiteral("que"), nombre));

    Peticion orden;
    // El nombre canónico, no el que se escribió: de aquí en adelante nadie más
    // tiene que saber que existían alias.
    orden.nombre = def->nombre;

    for (int i = 1; i < argumentos.size(); ++i) {
        const QString a = argumentos.at(i);

        if (!a.startsWith(QLatin1String("--"))) {
            orden.argumentos.append(a);
            continue;
        }

        // Se admite tanto «--limit 50» como «--limit=50».
        QString clave = a.mid(2);
        QString valor;
        bool traeValor = false;
        const int igual = clave.indexOf(QLatin1Char('='));
        if (igual > 0) {
            valor = clave.mid(igual + 1);
            clave = clave.left(igual);
            traeValor = true;
        }

        const Opcion* opcion = nullptr;
        for (const Opcion& o : def->opciones)
            if (o.nombre == clave) opcion = &o;
        if (!opcion)
            for (const Opcion& o : def->opciones)
                if (o.alias.contains(clave)) opcion = &o;

        if (!opcion)
            return fallar(F(Txt::ayuda_noAdmite)
                              .con(QStringLiteral("orden"), nombre)
                              .con(QStringLiteral("bandera"), clave));

        // También aquí: lo que se guarda es la bandera canónica.
        clave = opcion->nombre;

        if (opcion->llevaValor && !traeValor) {
            if (i + 1 >= argumentos.size())
                return fallar(F(Txt::ayuda_faltaValor).con(QStringLiteral("bandera"), clave));
            valor = argumentos.at(++i);
        }
        if (!opcion->llevaValor && traeValor)
            return fallar(F(Txt::ayuda_sinValor).con(QStringLiteral("bandera"), clave));

        orden.opciones.insert(clave, valor);
    }

    const int cuantos = static_cast<int>(orden.argumentos.size());
    if (cuantos < def->argumentosMinimos)
        return fallar(T(Txt::ayuda_faltanDatos) + QStringLiteral("\n  ")
                      + def->comoSeUsa);
    if (def->argumentosMaximos >= 0 && cuantos > def->argumentosMaximos)
        return fallar(T(Txt::ayuda_sobranDatos) + QStringLiteral("\n  ")
                      + def->comoSeUsa);

    if (fuera) *fuera = orden;
    return true;
}

// ── ir y venir en JSON ──────────────────────────────────────────────
//
// Las claves van en inglés y no cambian con el idioma de la interfaz. Esto lo
// lee un programa, no una persona.

QJsonObject Peticion::aJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("command"), nombre);
    o.insert(QStringLiteral("args"), QJsonArray::fromStringList(argumentos));

    QJsonObject ops;
    for (auto it = opciones.constBegin(); it != opciones.constEnd(); ++it)
        ops.insert(it.key(), it.value());
    o.insert(QStringLiteral("options"), ops);
    return o;
}

Peticion Peticion::desdeJson(const QJsonObject& o) {
    Peticion r;
    r.nombre = o.value(QStringLiteral("command")).toString();
    const QJsonArray args = o.value(QStringLiteral("args")).toArray();
    for (const QJsonValue& v : args) r.argumentos.append(v.toString());

    const QJsonObject ops = o.value(QStringLiteral("options")).toObject();
    for (auto it = ops.constBegin(); it != ops.constEnd(); ++it)
        r.opciones.insert(it.key(), it.value().toString());
    return r;
}

QJsonObject Respuesta::aJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("code"), codigo);
    o.insert(QStringLiteral("text"), texto);
    if (!datos.isNull() && !datos.isUndefined()) o.insert(QStringLiteral("data"), datos);
    return o;
}

Respuesta Respuesta::desdeJson(const QJsonObject& o) {
    Respuesta r;
    r.codigo = o.value(QStringLiteral("code")).toInt(salida::fallo);
    r.texto = o.value(QStringLiteral("text")).toString();
    r.datos = o.value(QStringLiteral("data"));
    return r;
}

Respuesta Respuesta::ok(const QString& texto, const QJsonValue& datos) {
    Respuesta r;
    r.codigo = salida::bien;
    r.texto = texto;
    r.datos = datos;
    return r;
}

Respuesta Respuesta::error(const QString& texto, int codigo) {
    Respuesta r;
    r.codigo = codigo;
    r.texto = texto;
    return r;
}

// ── la ayuda ────────────────────────────────────────────────────────────────

QJsonArray catalogoEnJson() {
    QJsonArray todas;
    for (const DefinicionOrden& d : catalogoDeOrdenes()) {
        QJsonObject o;
        o.insert(QStringLiteral("name"), d.nombre);
        o.insert(QStringLiteral("what"), d.queHace);
        o.insert(QStringLiteral("usage"), d.comoSeUsa);
        o.insert(QStringLiteral("minArgs"), d.argumentosMinimos);
        o.insert(QStringLiteral("maxArgs"), d.argumentosMaximos);
        o.insert(QStringLiteral("aliases"), QJsonArray::fromStringList(d.alias));

        QJsonArray banderas;
        for (const Opcion& op : d.opciones) {
            QJsonObject b;
            b.insert(QStringLiteral("name"), op.nombre);
            b.insert(QStringLiteral("what"), op.queHace);
            b.insert(QStringLiteral("takesValue"), op.llevaValor);
            if (op.llevaValor)
                b.insert(QStringLiteral("value"), op.ejemploDelValor);
            b.insert(QStringLiteral("aliases"), QJsonArray::fromStringList(op.alias));
            banderas.append(b);
        }
        o.insert(QStringLiteral("flags"), banderas);
        o.insert(QStringLiteral("examples"), QJsonArray::fromStringList(d.ejemplos));
        todas.append(o);
    }
    return todas;
}

// Los codigos con los que sale la consola, para poder documentarlos sin
// copiarlos a mano.
QJsonArray codigosDeSalida() {
    QJsonArray todos;
    const QList<QPair<int, QString>> cuales = {
        {salida::bien, QStringLiteral("ok")},
        {salida::fallo, QStringLiteral("failed")},
        {salida::malEscrito, QStringLiteral("misspelled")},
        {salida::noEsta, QStringLiteral("not-found")},
        {salida::sinLemon, QStringLiteral("no-lemon")},
    };
    for (const auto& c : cuales) {
        QJsonObject o;
        o.insert(QStringLiteral("code"), c.first);
        o.insert(QStringLiteral("meaning"), c.second);
        todos.append(o);
    }
    return todos;
}

QString ayudaGeneral() {
    QString t;
    t += T(Txt::ayuda_cabecera) + QStringLiteral("\n\n");
    t += QStringLiteral("  %1  %2\n").arg(QStringLiteral("lemon"), -34)
             .arg(T(Txt::ayuda_abreVentana));
    t += QStringLiteral("  %1\n").arg(T(Txt::ayuda_comoSeLlama));
    t += QStringLiteral("  %1  %2\n\n")
             .arg(QStringLiteral("lemon --help <command>"), -34)
             .arg(T(Txt::ayuda_queHaceEsa));
    t += T(Txt::ayuda_ordenes) + QLatin1Char('\n');

    int masLargo = 0;
    for (const DefinicionOrden& d : catalogoDeOrdenes())
        masLargo = qMax(masLargo, static_cast<int>(d.nombre.size()));

    for (const DefinicionOrden& d : catalogoDeOrdenes())
        t += QStringLiteral("  %1  %2\n")
                 .arg(d.nombre, -masLargo)
                 .arg(d.queHace);

    t += QLatin1Char('\n') + T(Txt::ayuda_todasJson) + QLatin1Char('\n');
    t += T(Txt::ayuda_tambienEspanol) + QLatin1Char('\n');
    return t;
}

QString ayudaDe(const QString& nombre) {
    const DefinicionOrden* d = buscarOrden(nombre);
    if (!d)
        return F(Txt::ayuda_noEsOrden).con(QStringLiteral("que"), nombre)
               + QLatin1Char('\n');

    QString t;
    t += d->queHace + QStringLiteral("\n\n  ") + d->comoSeUsa + QStringLiteral("\n");

    if (!d->opciones.isEmpty()) {
        t += QLatin1Char('\n') + T(Txt::ayuda_opciones) + QLatin1Char('\n');
        int masLargo = 0;
        for (const Opcion& o : d->opciones) {
            const int largo = o.nombre.size()
                              + (o.llevaValor ? o.ejemploDelValor.size() + 3 : 0);
            masLargo = qMax(masLargo, largo);
        }
        for (const Opcion& o : d->opciones) {
            QString izquierda = QStringLiteral("--") + o.nombre;
            if (o.llevaValor)
                izquierda += QStringLiteral(" <") + o.ejemploDelValor + QStringLiteral(">");
            t += QStringLiteral("  %1  %2\n").arg(izquierda, -(masLargo + 2)).arg(o.queHace);
        }
    }

    if (!d->ejemplos.isEmpty()) {
        t += QLatin1Char('\n') + T(Txt::ayuda_ejemplos) + QLatin1Char('\n');
        for (const QString& e : d->ejemplos) t += QStringLiteral("  ") + e + QLatin1Char('\n');
    }
    return t;
}

}  // namespace lemon
