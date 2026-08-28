#include "AnfitrionDeMacro.h"

#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QStandardPaths>
#include <QUrl>

#include "Acciones.h"
#include "lemon/Ajustes.h"
#include "lemon/Buscador.h"
#include "lemon/Destinos.h"
#include "lemon/Exclusiones.h"
#include "lemon/Indice.h"
#include "lemon/Textos.h"

namespace lemon {
namespace {


// Los argumentos llegan numerados desde Lua, que no tiene nombres para ellos.
QString comoTexto(const QJsonObject& args, int cual) {
    return args.value(QString::number(cual)).toString();
}
QJsonValue comoEsta(const QJsonObject& args, int cual) {
    return args.value(QString::number(cual));
}

// Una entrada del índice, como tabla para la macro.
//
// Las claves son **las mismas que `--json`**: `path`, `name`, `extension`,
// `size`, `modified`, `type`, `favorite`. Quien sepa leer la salida de
// `lemon search --json` sabe leer esto, y el ejemplo de §1 escribe
// `cosa.extension` sin tener que mirar nada.
QJsonObject comoTabla(const Resultado& r) {
    QJsonObject o;
    o.insert(QStringLiteral("path"), r.ruta());
    o.insert(QStringLiteral("name"), r.nombre());
    o.insert(QStringLiteral("extension"), r.entrada.extension);
    o.insert(QStringLiteral("size"), double(r.entrada.tamano));
    o.insert(QStringLiteral("type"), r.entrada.esCarpeta() ? QStringLiteral("folder")
                                                           : QStringLiteral("file"));
    o.insert(QStringLiteral("favorite"), r.favorito);
    if (r.entrada.modificado.isValid())
        o.insert(QStringLiteral("modified"),
                 r.entrada.modificado.toUTC().toString(Qt::ISODate));
    return o;
}

// Las carpetas que una macro puede nombrar, por su nombre y no por su ruta.
//
// `lemon.folder("downloads")` en vez de `C:\\Users\\quien-sea\\Downloads`: una
// macro escrita en un equipo tiene que correr en otro, y el nombre de usuario
// cambia. Los nombres van en inglés porque son contrato, como los verbos.
QString carpetaConocida(const QString& cual) {
    static const QHash<QString, QStandardPaths::StandardLocation> kCuales = {
        {QStringLiteral("downloads"), QStandardPaths::DownloadLocation},
        {QStringLiteral("descargas"), QStandardPaths::DownloadLocation},
        {QStringLiteral("documents"), QStandardPaths::DocumentsLocation},
        {QStringLiteral("documentos"), QStandardPaths::DocumentsLocation},
        {QStringLiteral("desktop"), QStandardPaths::DesktopLocation},
        {QStringLiteral("escritorio"), QStandardPaths::DesktopLocation},
        {QStringLiteral("pictures"), QStandardPaths::PicturesLocation},
        {QStringLiteral("imagenes"), QStandardPaths::PicturesLocation},
        {QStringLiteral("music"), QStandardPaths::MusicLocation},
        {QStringLiteral("musica"), QStandardPaths::MusicLocation},
        {QStringLiteral("videos"), QStandardPaths::MoviesLocation},
        {QStringLiteral("home"), QStandardPaths::HomeLocation},
        {QStringLiteral("temp"), QStandardPaths::TempLocation},
    };
    const auto it = kCuales.constFind(cual.trimmed().toLower());
    if (it == kCuales.constEnd()) return {};
    return QDir::toNativeSeparators(QStandardPaths::writableLocation(*it));
}

// Lo que un permiso significa, en lenguaje llano.
//
// La pantalla que los concede la mira gente que no programa: ahí no dice `read`,
// dice lo que eso quiere decir. Sale del catálogo de textos, así que va traducido
// como todo lo demás —y el nombre del permiso, que es contrato, no.
}  // namespace

QString queSignifica(Permiso p) {
    switch (p) {
        case Permiso::Leer: return T(Txt::permiso_leer);
        case Permiso::Abrir: return T(Txt::permiso_abrir);
        case Permiso::Mover: return T(Txt::permiso_mover);
        case Permiso::Papelera: return T(Txt::permiso_papelera);
        case Permiso::Favoritos: return T(Txt::permiso_favoritos);
        case Permiso::Portapapeles: return T(Txt::permiso_portapapeles);
        case Permiso::Ejecutar: return T(Txt::permiso_ejecutar);
        case Permiso::Red: return T(Txt::permiso_red);
        case Permiso::Ninguno: break;
    }
    return {};
}

AnfitrionDeMacro::AnfitrionDeMacro(Piezas piezas, Voces voces)
    : m_piezas(piezas), m_voces(std::move(voces)) {}

// ¿Puede esta macro hablar con este sitio?
//
// Se compara por etiquetas enteras: `api.ejemplo.com` casa con `ejemplo.com`, y
// `malejemplo.com` **no**. Comparar por el final a pelo dejaria pasar
// `noesejemplo.com`, que es el fallo clasico de las listas de dominios.
bool AnfitrionDeMacro::alcanzaA(const QString& anfitrion) const {
    if (m_dominios.isEmpty()) return false;
    const QString suyo = anfitrion.trimmed().toLower();
    if (suyo.isEmpty()) return false;
    for (const QString& uno : m_dominios) {
        const QString cual = uno.trimmed().toLower();
        if (cual.isEmpty()) continue;
        if (suyo == cual || suyo.endsWith(QLatin1Char('.') + cual)) return true;
    }
    return false;
}

bool AnfitrionDeMacro::puedeConLaBase(const QString& conexion) const {
    // **Sin lista, ninguna.** Es la misma regla que los dominios: un permiso
    // `db` a secas seria un permiso para entrar en todas las bases
    // configuradas, y en una de ellas estan los clientes.
    if (m_conexiones.isEmpty()) return false;

    // Sin nombre, la macro esta pidiendo la de por defecto. Solo vale si la
    // declaro por su nombre: dejar pasar un hueco seria dejar que la lista
    // dependa de que tenga puesto quien la corre.
    const QString suya = conexion.trimmed().toLower();
    if (suya.isEmpty()) return false;

    for (const QString& una : m_conexiones)
        if (una.trimmed().toLower() == suya) return true;
    return false;
}

bool AnfitrionDeMacro::noLlegaAhi(const QString& ruta, QString* porque) const {
    if (ruta.trimmed().isEmpty()) return false;

    // Las mismas reglas que el escaneo, leídas del índice. No hay una lista
    // aparte para las macros: si una carpeta está fuera del índice, está fuera
    // para todos.
    Exclusiones reglas;
    if (!m_piezas.indice || !reglas.cargar(*m_piezas.indice))
        reglas = Exclusiones::porDefecto();

    const QString nativa = QDir::toNativeSeparators(ruta);
    if (!reglas.excluye(nativa, QFileInfo(nativa).fileName())) return false;
    if (porque)
        *porque = F(Txt::macro_fueraDeAlcance).con(QStringLiteral("ruta"), ruta);
    return true;
}

bool AnfitrionDeMacro::atender(const QString& verbo, const QJsonObject& args,
                               QJsonValue* valor, QString* porque) {
    const DefinicionVerbo* d = buscarVerbo(verbo);
    if (!d) {
        *porque = F(Txt::macro_noEsUnVerbo).con(QStringLiteral("que"), verbo);
        return false;
    }
    // **Lo que no se declara, no se puede** (`MACROS.md` §6).
    //
    // Se comprueba aquí y no en el intérprete, y esa es toda la diferencia: el
    // proceso de la macro puede pedir lo que quiera —saltarse su propia tabla,
    // escribir la peticion a mano por la tuberia— y rebota igual. Aunque
    // alguien lograra escapar del interprete, el sitio donde esta no tiene con
    // que hacer dano.
    if (d->permiso != Permiso::Ninguno
        && !m_permisos.contains(d->permiso)) {
        *porque = F(Txt::macro_sinPermiso)
                      .con(QStringLiteral("que"), queSignifica(d->permiso));
        return false;
    }

    const QString nombre = QString::fromLatin1(d->nombre);

    // ── buscar y mirar ──────────────────────────────────────────────────
    if (nombre == QLatin1String("search")) {
        Consulta c;
        c.texto = comoTexto(args, 1);
        c.limite = 200;
        const QJsonObject opciones = comoEsta(args, 2).toObject();
        const QString dentroDe = opciones.value(QStringLiteral("folder")).toString();
        if (opciones.contains(QStringLiteral("limit")))
            c.limite = opciones.value(QStringLiteral("limit")).toInt(200);

        if (!m_piezas.buscador) {
            *porque = T(Txt::macro_sinIndice);
            return false;
        }
        QJsonArray fuera;
        for (const Resultado& r : m_piezas.buscador->buscar(c).enOrden()) {
            if (!dentroDe.isEmpty()
                && !QDir::toNativeSeparators(r.ruta())
                        .startsWith(QDir::toNativeSeparators(dentroDe),
                                    Qt::CaseInsensitive))
                continue;
            fuera.append(comoTabla(r));
        }
        *valor = fuera;
        return true;
    }

    if (nombre == QLatin1String("details")) {
        const QString ruta = comoTexto(args, 1);
        if (noLlegaAhi(ruta, porque)) return false;
        const QFileInfo info(ruta);
        if (!info.exists()) {
            *valor = QJsonValue();   // `nil`, y la macro decide
            return true;
        }
        QJsonObject o;
        o.insert(QStringLiteral("path"), QDir::toNativeSeparators(info.absoluteFilePath()));
        o.insert(QStringLiteral("name"), info.fileName());
        o.insert(QStringLiteral("extension"), info.suffix().toLower());
        o.insert(QStringLiteral("size"), double(info.size()));
        o.insert(QStringLiteral("type"), info.isDir() ? QStringLiteral("folder")
                                                      : QStringLiteral("file"));
        o.insert(QStringLiteral("modified"),
                 info.lastModified().toUTC().toString(Qt::ISODate));
        *valor = o;
        return true;
    }

    if (nombre == QLatin1String("exists")) {
        const QString ruta = comoTexto(args, 1);
        if (noLlegaAhi(ruta, porque)) return false;
        *valor = QFileInfo::exists(ruta);
        return true;
    }

    if (nombre == QLatin1String("folder")) {
        const QString donde = carpetaConocida(comoTexto(args, 1));
        if (donde.isEmpty()) {
            *porque = F(Txt::macro_noEsUnaCarpeta)
                          .con(QStringLiteral("que"), comoTexto(args, 1));
            return false;
        }
        *valor = donde;
        return true;
    }

    if (nombre == QLatin1String("favorites")) {
        QJsonArray fuera;
        for (const QString& ruta : m_piezas.indice->favoritos()) {
            QJsonObject o;
            o.insert(QStringLiteral("path"), ruta);
            o.insert(QStringLiteral("name"), QFileInfo(ruta).fileName());
            fuera.append(o);
        }
        *valor = fuera;
        return true;
    }

    // ── actuar ──────────────────────────────────────────────────────────
    if (nombre == QLatin1String("open") || nombre == QLatin1String("reveal")
        || nombre == QLatin1String("open_with")) {
        const QString ruta = comoTexto(args, 1);
        if (noLlegaAhi(ruta, porque)) return false;
        if (!QFileInfo::exists(ruta)) {
            *porque = F(Txt::macro_noEsta).con(QStringLiteral("ruta"), ruta);
            return false;
        }
        bool bien = false;
        if (nombre == QLatin1String("open")) {
            bien = Acciones::abrir(ruta);
        } else if (nombre == QLatin1String("reveal")) {
            bien = Acciones::verLaCarpetaQueLoContiene(ruta);
        } else {
            // Por su nombre, igual que `lemon assoc set`: nadie se sabe de
            // memoria el identificador de un destino.
            const QString cual = comoTexto(args, 2);
            const QList<Destino> casan = m_piezas.destinos->paraAbrir(ruta, cual, 1);
            if (casan.isEmpty()) {
                *porque = F(Txt::macro_noHayDestino).con(QStringLiteral("que"), cual);
                return false;
            }
            bien = Acciones::abrirEn(ruta, casan.first(),
                                     m_piezas.ajustes->texto(QStringLiteral("web.browser")));
        }
        if (!bien) {
            *porque = F(Txt::macro_noSePudoAbrir).con(QStringLiteral("ruta"), ruta);
            return false;
        }
        *valor = true;
        return true;
    }

    // ── el portapapeles ─────────────────────────────────────────────────
    if (nombre == QLatin1String("copy_path")) {
        const QString ruta = comoTexto(args, 1);
        if (noLlegaAhi(ruta, porque)) return false;
        *valor = Acciones::copiarLaRuta(ruta);
        return true;
    }
    if (nombre == QLatin1String("copy")) {
        if (QClipboard* c = QGuiApplication::clipboard()) c->setText(comoTexto(args, 1));
        *valor = true;
        return true;
    }

    // ── mover cosas ─────────────────────────────────────────────────────
    if (nombre == QLatin1String("move") || nombre == QLatin1String("copy_file")) {
        const QString deDonde = comoTexto(args, 1);
        const QString aDonde = comoTexto(args, 2);
        if (noLlegaAhi(deDonde, porque)) return false;
        if (noLlegaAhi(aDonde, porque)) return false;
        if (!QFileInfo::exists(deDonde)) {
            *porque = F(Txt::macro_noEsta).con(QStringLiteral("ruta"), deDonde);
            return false;
        }
        const bool bien = nombre == QLatin1String("move")
                              ? Acciones::mover(deDonde, aDonde)
                              : Acciones::copiar(deDonde, aDonde);
        if (!bien) {
            *porque = F(Txt::macro_noSePudoMover).con(QStringLiteral("ruta"), deDonde);
            return false;
        }
        *valor = true;
        return true;
    }

    if (nombre == QLatin1String("make_folder")) {
        const QString ruta = comoTexto(args, 1);
        if (noLlegaAhi(ruta, porque)) return false;
        if (!Acciones::crearCarpeta(ruta)) {
            *porque = F(Txt::macro_noSePudoCrear).con(QStringLiteral("ruta"), ruta);
            return false;
        }
        *valor = true;
        return true;
    }

    if (nombre == QLatin1String("rename")) {
        const QString ruta = comoTexto(args, 1);
        if (noLlegaAhi(ruta, porque)) return false;
        if (!QFileInfo::exists(ruta)) {
            *porque = F(Txt::macro_noEsta).con(QStringLiteral("ruta"), ruta);
            return false;
        }
        if (!Acciones::renombrar(ruta, comoTexto(args, 2))) {
            *porque = F(Txt::macro_noSePudoRenombrar).con(QStringLiteral("ruta"), ruta);
            return false;
        }
        *valor = true;
        return true;
    }

    // ── tirar cosas ─────────────────────────────────────────────────────
    if (nombre == QLatin1String("trash")) {
        const QString ruta = comoTexto(args, 1);
        if (noLlegaAhi(ruta, porque)) return false;
        if (!QFileInfo::exists(ruta)) {
            *porque = F(Txt::macro_noEsta).con(QStringLiteral("ruta"), ruta);
            return false;
        }
        if (!Acciones::aLaPapelera(ruta)) {
            *porque = F(Txt::macro_noSePudoTirar).con(QStringLiteral("ruta"), ruta);
            return false;
        }
        *valor = true;
        return true;
    }

    // ── hablar con quien la ejecuta ─────────────────────────────────────
    if (nombre == QLatin1String("say")) {
        if (m_voces.decir) m_voces.decir(comoTexto(args, 1));
        *valor = true;
        return true;
    }

    if (nombre == QLatin1String("message")) {
        // El mensaje de Lemon, tal como esta escrito en `ESTADO.md` §2: la
        // ventana aparece con su animacion, la barra dice una frase en lugar
        // del hueco de escribir, y al segundo se va con la misma animacion al
        // reves. Sin panel y sin robar el foco.
        //
        // **Si la ventana esta cerrada, no se abre.** `avisarYDesaparecer` la
        // abriria -es lo correcto cuando lo pide una persona- pero aqui lo pide
        // una macro que puede estar corriendo mientras el usuario hace otra
        // cosa, y la regla 4 manda: nada interrumpe. Se dice que no se enseno,
        // y la macro sigue.
        if (!m_voces.avisar) {
            *valor = false;
            return true;
        }
        // El segundo argumento son milisegundos. **Cero significa que se queda
        // hasta que lo descarten**, con una tecla o un clic.
        //
        // De fabrica se queda: un mensaje de macro es un resultado que hay que
        // leer, y desaparecer solo a los mil milisegundos es justo lo que
        // impide leerlo. Quien quiera el aviso de un segundo lo pide.
        const int cuanto = args.contains(QStringLiteral("2"))
                               ? comoEsta(args, 2).toInt(0)
                               : 0;
        *valor = m_voces.avisar(comoTexto(args, 1), cuanto);
        return true;
    }

    if (nombre == QLatin1String("progress")) {
        // Va a la barra que ya existe, por el mismo camino que las de la fase 9.
        // No se dibuja nada nuevo.
        const int hechos = comoEsta(args, 1).toInt();
        const int total = comoEsta(args, 2).toInt();
        const QString que = comoTexto(args, 3);
        if (m_voces.avanzar) m_voces.avanzar(hechos, total, que);
        *valor = true;
        return true;
    }

    if (nombre == QLatin1String("ask") || nombre == QLatin1String("pick_file")) {
        // **Con la ventana cerrada, devuelve `nil`.**
        //
        // Una macro sobrevive a que se cierre la ventana (`MACROS.md` §11.3), y
        // una que corre sin ventana y pregunta no puede quedarse esperando para
        // siempre. Se contesta lo mismo que si se hubiera cerrado el diálogo,
        // que es una respuesta que la macro ya tiene que saber manejar: no hay
        // un caso nuevo que aprender.
        QString elegido;
        if (!m_voces.preguntar
            || !m_voces.preguntar(nombre, args, &elegido)) {
            *valor = QJsonValue();
            return true;
        }
        *valor = elegido;
        return true;
    }

    // ── la salida a Windows ─────────────────────────────────────────────
    //
    // Aqui una macro alcanza todo Windows. Lo unico que separa esto de
    // cualquier cosa es el permiso, y ese permiso no se concede nunca en
    // silencio: la comprobacion de arriba ya rebota si no esta concedido.
    if (nombre == QLatin1String("run")) {
        if (!m_voces.ejecutar) {
            *porque = T(Txt::macro_sinPuente);
            return false;
        }
        QJsonObject resultado;
        if (!m_voces.ejecutar(comoTexto(args, 1), &resultado, porque)) return false;
        *valor = resultado;
        return true;
    }

    // ── una petición guardada ───────────────────────────────────────────
    //
    // **Por la misma puerta que la consola**, no por una suya. Ahí dentro están
    // el entorno, la credencial y la pregunta antes de lo que cambia cosas, y
    // dos caminos a lo mismo es uno de los dos quedándose corto.
    //
    // Y a dónde va **no lo dice la macro**: lo dice lo guardado, después de
    // resolver el entorno. Por eso el permiso no se puede comprobar aquí, con el
    // nombre en la mano; se manda como pregunta y se contesta cuando ya se sabe
    // la dirección. Comprobarlo antes sería no comprobarlo: la misma petición
    // apunta a un sitio en pruebas y a otro en producción.
    if (nombre == QLatin1String("api_run")) {
        if (!m_voces.dispararGuardada) {
            *porque = T(Txt::macro_sinRed);
            return false;
        }
        QJsonObject resultado;
        if (!m_voces.dispararGuardada(
                comoTexto(args, 1), comoEsta(args, 2).toObject(),
                [this](const QString& anfitrion) { return alcanzaA(anfitrion); },
                &resultado, porque))
            return false;
        *valor = resultado;
        return true;
    }

    // ── una petición escrita en la propia macro ─────────────────────────
    //
    // Aquí sí la escribe la macro entera, así que la dirección se sabe ya y la
    // comprobación es **de este lado**: el proceso de la macro puede pedir lo
    // que quiera —escribirla a mano por la tubería— y rebota igual. El
    // intérprete pide; Lemon mira si le corresponde.
    if (nombre == QLatin1String("api_request")) {
        if (!m_voces.pedirALaRed) {
            *porque = T(Txt::macro_sinRed);
            return false;
        }

        const QJsonObject que = comoEsta(args, 1).toObject();

        // **Sin dirección no va a ninguna parte.** Antes se dejaba pasar lo que
        // no traía `url`, y lo que no trae dirección tampoco trae anfitrión que
        // comprobar: era un hueco por donde se colaba una petición sin permiso.
        const QString direccion = que.value(QStringLiteral("url")).toString();
        const QString anfitrion = QUrl(direccion).host();
        if (!alcanzaA(anfitrion)) {
            *porque = F(Txt::macro_dominioNoDeclarado)
                          .con(QStringLiteral("donde"),
                               anfitrion.isEmpty() ? QStringLiteral("?") : anfitrion);
            return false;
        }

        QJsonObject resultado;
        if (!m_voces.pedirALaRed(que, &resultado, porque)) return false;
        *valor = resultado;
        return true;
    }

    // ── las bases de datos ────────────────────────────────────
    //
    // Igual que la red: el permiso `db` no basta, hace falta que la conexion
    // este en la lista que la macro declaro. Y se comprueba **de este lado**:
    // el proceso de la macro puede escribir lo que quiera en la tuberia y
    // rebota igual.
    if (nombre == QLatin1String("db_query")
        || nombre == QLatin1String("db_schema")) {
        if (!m_voces.preguntarALaBase) {
            *porque = T(Txt::macro_sinBase);
            return false;
        }

        const QString conexion = comoTexto(args, 1);
        if (!puedeConLaBase(conexion)) {
            *porque = F(Txt::macro_baseNoDeclarada)
                          .con(QStringLiteral("donde"),
                               conexion.isEmpty() ? QStringLiteral("*") : conexion);
            return false;
        }

        QJsonObject que;
        que.insert(QStringLiteral("connection"), conexion);
        if (nombre == QLatin1String("db_query")) {
            que.insert(QStringLiteral("do"), QStringLiteral("query"));
            que.insert(QStringLiteral("sql"), comoTexto(args, 2));
            const QJsonValue opciones = comoEsta(args, 3);
            if (opciones.isObject()) {
                const QJsonObject o = opciones.toObject();
                if (o.contains(QStringLiteral("limit")))
                    que.insert(QStringLiteral("limit"),
                               o.value(QStringLiteral("limit")).toInt());
                if (o.contains(QStringLiteral("confirm")))
                    que.insert(QStringLiteral("confirm"),
                               o.value(QStringLiteral("confirm")).toString());
            }
        } else {
            que.insert(QStringLiteral("do"), QStringLiteral("schema"));
            que.insert(QStringLiteral("table"), comoTexto(args, 2));
        }

        QJsonObject resultado;
        if (!m_voces.preguntarALaBase(que, &resultado, porque)) return false;
        *valor = resultado;
        return true;
    }

    // ── favoritos ───────────────────────────────────────────────────────
    if (nombre == QLatin1String("add_favorite")) {
        const QString ruta = comoTexto(args, 1);
        if (noLlegaAhi(ruta, porque)) return false;
        if (!QFileInfo::exists(ruta)) {
            *porque = F(Txt::macro_noEsta).con(QStringLiteral("ruta"), ruta);
            return false;
        }
        m_piezas.indice->anadirFavorito(ruta);
        const QString alias = comoTexto(args, 2);
        if (!alias.isEmpty()) m_piezas.indice->ponerAlias(alias, ruta);
        *valor = true;
        return true;
    }

    if (nombre == QLatin1String("remove_favorite")) {
        m_piezas.indice->quitarFavorito(comoTexto(args, 1));
        *valor = true;
        return true;
    }

    *porque = F(Txt::macro_noEsUnVerbo).con(QStringLiteral("que"), verbo);
    return false;
}

}  // namespace lemon
