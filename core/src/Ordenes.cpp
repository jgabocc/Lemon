#include "lemon/Ordenes.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>

namespace lemon {

namespace {

// La opción que llevan todas: pedir la salida en JSON.
Opcion enJson() {
    return {QStringLiteral("json"), false,
            QStringLiteral("La respuesta en JSON, para tratarla con un programa"), {}};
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
    c.append({QStringLiteral("show"), QStringLiteral("Abre la ventana de Lemon"),
              QStringLiteral("lemon show"), 0, 0, {enJson()}, {}});
    c.append({QStringLiteral("hide"), QStringLiteral("Esconde la ventana"),
              QStringLiteral("lemon hide"), 0, 0, {enJson()}, {}});
    c.append({QStringLiteral("toggle"),
              QStringLiteral("Abre la ventana si está escondida, y al revés"),
              QStringLiteral("lemon toggle"), 0, 0, {enJson()}, {}});
    c.append({QStringLiteral("quit"), QStringLiteral("Cierra Lemon del todo"),
              QStringLiteral("lemon quit"), 0, 0, {enJson()}, {}});

    // ── buscar ──────────────────────────────────────────────────────────
    c.append({QStringLiteral("search"),
              QStringLiteral("Busca en el equipo"),
              QStringLiteral("lemon search <consulta> [opciones]"), 1, 1,
              {sinValor(QStringLiteral("apps"), QStringLiteral("Solo aplicaciones")),
               sinValor(QStringLiteral("files"), QStringLiteral("Solo archivos")),
               sinValor(QStringLiteral("folders"), QStringLiteral("Solo carpetas")),
               sinValor(QStringLiteral("favorites"), QStringLiteral("Solo favoritos")),
               sinValor(QStringLiteral("content"),
                        QStringLiteral("Buscar también dentro de los archivos")),
               conValor(QStringLiteral("limit"),
                        QStringLiteral("Cuántos resultados como mucho (20)"),
                        QStringLiteral("n")),
               conValor(QStringLiteral("sort"),
                        QStringLiteral("name | size | modified | relevance"),
                        QStringLiteral("criterio")),
               enJson()},
              {QStringLiteral("lemon search \"*.jpg\" --limit 50"),
               QStringLiteral("lemon search factura --content --json")}});

    // ── actuar ──────────────────────────────────────────────────────────
    c.append({QStringLiteral("open"),
              QStringLiteral("Abre algo. #n es la posición en la última búsqueda"),
              QStringLiteral("lemon open <ruta|#n> [--with <app>]"), 1, 1,
              {conValor(QStringLiteral("with"), QStringLiteral("Con qué aplicación"),
                        QStringLiteral("app")),
               enJson()},
              {QStringLiteral("lemon open #1"),
               QStringLiteral("lemon open D:\\notas.txt --with Notepad")}});
    c.append({QStringLiteral("reveal"),
              QStringLiteral("Abre la carpeta que lo contiene, con eso seleccionado"),
              QStringLiteral("lemon reveal <ruta>"), 1, 1, {enJson()}, {}});
    c.append({QStringLiteral("copy-path"), QStringLiteral("Copia la ruta al portapapeles"),
              QStringLiteral("lemon copy-path <ruta>"), 1, 1, {enJson()}, {}});
    c.append({QStringLiteral("trash"), QStringLiteral("Manda algo a la papelera"),
              QStringLiteral("lemon trash <ruta> [--yes]"), 1, 1,
              {sinValor(QStringLiteral("yes"), QStringLiteral("Sin preguntar")),
               enJson()},
              {}});
    c.append({QStringLiteral("delete"),
              QStringLiteral("Borra del disco, sin papelera y sin vuelta atrás"),
              QStringLiteral("lemon delete <ruta> --yes"), 1, 1,
              {sinValor(QStringLiteral("yes"),
                        QStringLiteral("Obligatoria: esto no se puede deshacer")),
               enJson()},
              {}});
    c.append({QStringLiteral("assoc"),
              QStringLiteral("Con qué abre Lemon cada tipo de archivo"),
              QStringLiteral("lemon assoc set <extensión> <app> | list | clear <extensión>"),
              1, 3, {enJson()},
              {QStringLiteral("lemon assoc set .psd Photopea"),
               QStringLiteral("lemon assoc list")}});

    // ── favoritos ───────────────────────────────────────────────────────
    c.append({QStringLiteral("fav"), QStringLiteral("Los favoritos"),
              QStringLiteral("lemon fav add|remove|list|move|order|alias|unalias [...]"),
              1, 3, {enJson()},
              {QStringLiteral("lemon fav add D:\\Proyectos"),
               QStringLiteral("lemon fav move D:\\Proyectos 0"),
               QStringLiteral("lemon fav order alpha"),
               QStringLiteral("lemon fav alias D:\\Proyectos\\atsol tolls"),
               QStringLiteral("lemon fav unalias tolls")}});

    // ── el portapapeles ──────────────────────────────────────
    c.append({QStringLiteral("clip"),
              QString::fromUtf8("Lo que has copiado"),
              QStringLiteral("lemon clip list|copy|pin|unpin|remove|clear [#n]"),
              0, 2, {enJson()},
              {QStringLiteral("lemon clip list"),
               QStringLiteral("lemon clip copy #2"),
               QStringLiteral("lemon clip pin #1"),
               QStringLiteral("lemon clip clear")}});

    // ── el índice ───────────────────────────────────────────────────────
    c.append({QStringLiteral("index"), QStringLiteral("El índice de lo que hay en el equipo"),
              QStringLiteral("lemon index status|rebuild|pause|resume|add|exclude|"
                             "include|paths [...]"),
              1, 2,
              {conValor(QStringLiteral("drive"), QStringLiteral("Solo esa unidad"),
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
              QStringLiteral("Las herramientas que Lemon sabe instalar"),
              QStringLiteral("lemon install [qué] [--list]"), 0, 1,
              {sinValor(QStringLiteral("list"),
                        QStringLiteral("Solo enseñarlas, sin abrir la ventana")),
               enJson()},
              {QStringLiteral("lemon install --list --json"),
               QStringLiteral("lemon install git")}});

    // ── comandos ────────────────────────────────────────────────────────
    c.append({QStringLiteral("run"), QStringLiteral("Ejecuta un comando de PowerShell"),
              QStringLiteral("lemon run \"<comando>\" [--stream]"), 1, 1,
              {sinValor(QStringLiteral("stream"),
                        QStringLiteral("Enseña la salida según se produce")),
               enJson()},
              {QStringLiteral("lemon run \"Get-Date\""),
               QStringLiteral("lemon run \"winget upgrade --all\" --stream")}});
    c.append({QStringLiteral("session"), QStringLiteral("La sesión de comandos"),
              QStringLiteral("lemon session start|stop|status"), 1, 1, {enJson()}, {}});

    // ── configuración ───────────────────────────────────────────────────
    c.append({QStringLiteral("config"), QStringLiteral("Las preferencias"),
              QStringLiteral("lemon config list|get|set|reset [...]"), 1, 3, {enJson()},
              {QStringLiteral("lemon config list --json"),
               QStringLiteral("lemon config set theme light"),
               QStringLiteral("lemon config reset hotkey.open")}});

    // ── sistema ─────────────────────────────────────────────────────────
    c.append({QStringLiteral("theme"), QStringLiteral("El tema: dark, light o auto"),
              QStringLiteral("lemon theme dark|light|auto"), 0, 1, {enJson()}, {}});
    c.append({QStringLiteral("hotkey"), QStringLiteral("La combinación que abre Lemon"),
              QStringLiteral("lemon hotkey set \"Ctrl+Shift+Space\""), 1, 2, {enJson()},
              {}});
    c.append({QStringLiteral("startup"), QStringLiteral("Aparecer al encender el equipo"),
              QStringLiteral("lemon startup on|off"), 0, 1, {enJson()}, {}});
    c.append({QStringLiteral("context-menu"),
              QStringLiteral("La entrada del menú del clic derecho"),
              QStringLiteral("lemon context-menu install|uninstall"), 0, 1, {enJson()},
              {}});
    c.append({QStringLiteral("doctor"),
              QStringLiteral("Revisa que todo esté en su sitio y dice qué falta"),
              QStringLiteral("lemon doctor"), 0, 0, {enJson()}, {}});
    c.append({QStringLiteral("version"), QStringLiteral("Qué versión es esta"),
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
        {QStringLiteral("clip"), {QStringLiteral("portapapeles")}},
        {QStringLiteral("index"), {QStringLiteral("indice")}},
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

const QList<DefinicionOrden>& catalogoDeOrdenes() {
    static const QList<DefinicionOrden> c = catalogoConAlias();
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

    if (argumentos.isEmpty()) return fallar(QStringLiteral("No se pidió nada."));

    const QString nombre = argumentos.first();
    const DefinicionOrden* def = buscarOrden(nombre);
    if (!def)
        return fallar(QStringLiteral("«%1» no es una orden de Lemon. Prueba con "
                                     "«lemon --help».")
                          .arg(nombre));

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
            return fallar(QStringLiteral("«%1» no admite la opción «--%2».")
                              .arg(nombre, clave));

        // También aquí: lo que se guarda es la bandera canónica.
        clave = opcion->nombre;

        if (opcion->llevaValor && !traeValor) {
            if (i + 1 >= argumentos.size())
                return fallar(QStringLiteral("A «--%1» le falta el valor.").arg(clave));
            valor = argumentos.at(++i);
        }
        if (!opcion->llevaValor && traeValor)
            return fallar(QStringLiteral("«--%1» no lleva valor.").arg(clave));

        orden.opciones.insert(clave, valor);
    }

    const int cuantos = static_cast<int>(orden.argumentos.size());
    if (cuantos < def->argumentosMinimos)
        return fallar(QStringLiteral("Faltan datos.\n  %1").arg(def->comoSeUsa));
    if (def->argumentosMaximos >= 0 && cuantos > def->argumentosMaximos)
        return fallar(QStringLiteral("Sobran datos.\n  %1").arg(def->comoSeUsa));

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

QString ayudaGeneral() {
    QString t;
    t += QStringLiteral("Lemon — encuentra lo que hay en tu equipo.\n\n");
    t += QStringLiteral("  lemon                      abre la ventana\n");
    t += QStringLiteral("  lemon <orden> [datos] [--opciones]\n");
    t += QStringLiteral("  lemon --help <orden>       lo que hace esa orden\n\n");
    t += QStringLiteral("Órdenes:\n");

    int masLargo = 0;
    for (const DefinicionOrden& d : catalogoDeOrdenes())
        masLargo = qMax(masLargo, static_cast<int>(d.nombre.size()));

    for (const DefinicionOrden& d : catalogoDeOrdenes())
        t += QStringLiteral("  %1  %2\n")
                 .arg(d.nombre, -masLargo)
                 .arg(d.queHace);

    t += QStringLiteral("\nTodas admiten --json para que la respuesta se pueda tratar "
                        "con un programa.\n");
    return t;
}

QString ayudaDe(const QString& nombre) {
    const DefinicionOrden* d = buscarOrden(nombre);
    if (!d)
        return QStringLiteral("«%1» no es una orden de Lemon. Prueba con "
                              "«lemon --help».\n")
            .arg(nombre);

    QString t;
    t += d->queHace + QStringLiteral("\n\n  ") + d->comoSeUsa + QStringLiteral("\n");

    if (!d->opciones.isEmpty()) {
        t += QStringLiteral("\nOpciones:\n");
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
        t += QStringLiteral("\nEjemplos:\n");
        for (const QString& e : d->ejemplos) t += QStringLiteral("  ") + e + QLatin1Char('\n');
    }
    return t;
}

}  // namespace lemon
