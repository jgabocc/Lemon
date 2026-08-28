#include "lemon/Ajustes.h"

#include "lemon/Textos.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QSaveFile>
#include <QStandardPaths>

namespace lemon {

namespace {

// Un atajo es válido si Qt sabe leerlo y trae al menos una tecla con
// modificador. "Alt+Espacio" se escribe siempre en la forma portable de Qt.
bool validarAtajo(QVariant& v) {
    const QString texto = v.toString().trimmed();
    if (texto.isEmpty()) return false;
    const QKeySequence seq(texto, QKeySequence::PortableText);
    if (seq.isEmpty() || seq.count() != 1) return false;
    const QKeyCombination combo = seq[0];
    if (combo.key() == Qt::Key_unknown) return false;
    if (combo.keyboardModifiers() == Qt::NoModifier) return false;
    v = seq.toString(QKeySequence::PortableText);
    return true;
}

// Una lista de carpetas. Desde la consola llega como texto con `;` en medio,
// que es lo unico que se puede escribir en una linea.
bool validarLista(QVariant& v) {
    if (v.typeId() == QMetaType::QStringList) return true;

    // Al leerse del archivo vuelve como lista de variantes, no como lista de
    // textos: JSON no distingue las dos cosas. Sin esto, un ajuste de lista se
    // guarda bien y se relee como algo que no es igual a lo que se guardo.
    if (v.typeId() == QMetaType::QVariantList) {
        QStringList fuera;
        for (const QVariant& uno : v.toList())
            if (!uno.toString().trimmed().isEmpty())
                fuera.append(QDir::toNativeSeparators(uno.toString().trimmed()));
        v = fuera;
        return true;
    }
    QStringList fuera;
    for (const QString& t : v.toString().split(QLatin1Char(';'), Qt::SkipEmptyParts))
        if (!t.trimmed().isEmpty()) fuera.append(QDir::toNativeSeparators(t.trimmed()));
    v = fuera;
    return true;
}

// Cuantos dias se guarda el registro. Con tope: un registro sin caducidad es un
// problema esperando, y noventa dias es lo que aguanta cualquier auditoria.
bool validarDias(QVariant& v) {
    bool vale = false;
    const int n = v.toInt(&vale);
    if (!vale) return false;
    v = qBound(1, n, 3650);
    return true;
}

bool validarBooleano(QVariant& v) {
    if (v.typeId() == QMetaType::Bool) return true;
    const QString texto = v.toString().trimmed().toLower();
    if (texto == QLatin1String("true") || texto == QLatin1String("1")
        || texto == QLatin1String("si") || texto == QString::fromUtf8("sí")) {
        v = true;
        return true;
    }
    if (texto == QLatin1String("false") || texto == QLatin1String("0")
        || texto == QLatin1String("no")) {
        v = false;
        return true;
    }
    return false;
}

// El monitor donde aparece Lemon: donde esté el cursor, el principal, o el
// número de una pantalla concreta.
bool validarMonitor(QVariant& v) {
    const QString t = v.toString().trimmed().toLower();
    if (t == QLatin1String("cursor") || t == QLatin1String("principal")) {
        v = t;
        return true;
    }
    if (t == QLatin1String("primary")) {
        v = QStringLiteral("principal");
        return true;
    }
    bool entero = false;
    const int n = t.toInt(&entero);
    if (entero && n >= 0 && n < 32) {
        v = QString::number(n);
        return true;
    }
    return false;
}

// Cómo se ordenan los favoritos: como los colocó el usuario, por lo que más
// abre, o por orden alfabético.
bool validarOrdenFav(QVariant& v) {
    const QString t = v.toString().trimmed().toLower();
    for (const char* bueno : {"manual", "usados", "alfabetico"})
        if (t == QLatin1String(bueno)) {
            v = t;
            return true;
        }
    if (t == QString::fromUtf8("más usados") || t == QLatin1String("used")) {
        v = QStringLiteral("usados");
        return true;
    }
    if (t == QString::fromUtf8("alfabético") || t == QLatin1String("alpha")) {
        v = QStringLiteral("alfabetico");
        return true;
    }
    return false;
}

// El prefijo de los comandos. Tiene que llevar algo y acabar en dos puntos,
// para que no se confunda con lo que se escribe al buscar.
bool validarPrefijo(QVariant& v) {
    QString t = v.toString().trimmed();
    if (t.isEmpty() || t.size() > 15) return false;
    if (t.contains(QLatin1Char(' '))) return false;

    // Los dos puntos solo hacen falta cuando el prefijo es una palabra: sin
    // ellos, «PWSLL algo» no se distingue de buscar un archivo que se llame
    // así. Un signo como «>» ya se distingue solo, y ponerle dos puntos
    // detrás obligaría a teclear «>:», que no escribe nadie.
    const QChar ultima = t.at(t.size() - 1);
    if (ultima.isLetterOrNumber()) t += QLatin1Char(':');

    v = t;
    return true;
}

// Un texto cualquiera, incluido vacío: vacío es "el navegador que ya use
// Windows", que es lo que viene de fábrica.
bool validarTextoLibre(QVariant& v) {
    v = v.toString().trimmed();
    return true;
}

// El idioma tiene que ser uno de los que hay, o «auto».
bool validarIdioma(QVariant& v) {
    const QString t = v.toString().trimmed().toLower();
    if (t.isEmpty() || t == QLatin1String("auto")) {
        v = QStringLiteral("auto");
        return true;
    }
    if (!Textos::idiomas().contains(t)) return false;
    v = t;
    return true;
}

bool validarTema(QVariant& v) {
    ModoTema m;
    if (!modoDesdeNombre(v.toString(), &m)) return false;
    v = nombreModo(m);
    return true;
}

}  // namespace

Ajustes::Ajustes(QObject* padre) : QObject(padre) {
    // El catálogo entero. Cada clave con su valor de fábrica y su validador: un
    // archivo editado a mano o estropeado nunca deja a Lemon sin arrancar,
    // porque la clave que no vale vuelve a su valor de fábrica.
    //
    // El orden de declaración es el orden en que se enseñan.

    // Inicio
    //
    // Arrancar con Windows y la entrada del menú del clic derecho escriben en
    // el registro del usuario. Lemon no lo hace por su cuenta la primera vez:
    // lo deja encendido el instalador, o lo enciende quien quiera desde la
    // configuración. Por eso vienen apagadas aunque la pantalla las ofrezca.
    declarar(QStringLiteral("startup.enabled"), false, validarBooleano);
    declarar(QStringLiteral("tray.visible"), true, validarBooleano);
    declarar(QStringLiteral("hotkey.open"), QStringLiteral("Alt+Space"), validarAtajo);
    declarar(QStringLiteral("hotkey.clipboard"), QStringLiteral("Ctrl+Alt+V"),
             validarAtajo);
    declarar(QStringLiteral("hotkey.capture"), QStringLiteral("Ctrl+Alt+C"),
             validarAtajo);

    // Apariencia
    declarar(QStringLiteral("theme"), QStringLiteral("dark"), validarTema);

    // El idioma de la ventana.
    //
    // «auto» sigue al de Windows, que es lo que espera quien nunca entra aquí.
    // Lo que sale por la consola no cambia con esto: eso es contrato.
    declarar(QStringLiteral("ui.language"), QStringLiteral("auto"), validarIdioma);
    declarar(QStringLiteral("transparency"), true, validarBooleano);
    declarar(QStringLiteral("sound.enabled"), true, validarBooleano);
    declarar(QStringLiteral("monitor"), QStringLiteral("cursor"), validarMonitor);

    // Búsqueda
    declarar(QStringLiteral("search.appsFirst"), true, validarBooleano);
    declarar(QStringLiteral("search.wildcards"), true, validarBooleano);
    declarar(QStringLiteral("search.content"), true, validarBooleano);
    declarar(QStringLiteral("search.web"), true, validarBooleano);
    declarar(QStringLiteral("browser"), QString(), validarTextoLibre);

    // Comandos
    declarar(QStringLiteral("ps.enabled"), true, validarBooleano);
    // «>» es el de fábrica y «PWSLL:» sigue reconociéndose siempre: ver
    // `Ajustes::prefijosDeComandos`.
    declarar(QStringLiteral("ps.prefix"), QStringLiteral(">"), validarPrefijo);
    declarar(QStringLiteral("ps.confirm"), false, validarBooleano);
    declarar(QStringLiteral("ps.history"), true, validarBooleano);

    // Integración con Windows
    declarar(QStringLiteral("windows.contextMenu"), false, validarBooleano);
    // Quién manda al abrir un archivo: Windows o las asociaciones que se hayan
    // definido dentro de Lemon.
    declarar(QStringLiteral("windows.respectAssoc"), true, validarBooleano);

    // Favoritos
    declarar(QStringLiteral("favorites.order"), QStringLiteral("manual"), validarOrdenFav);
    declarar(QStringLiteral("favorites.showOnOpen"), true, validarBooleano);

    // Contenido indexado
    declarar(QStringLiteral("index.watch"), true, validarBooleano);
    declarar(QStringLiteral("index.systemFiles"), true, validarBooleano);
    declarar(QStringLiteral("index.folderSizes"), true, validarBooleano);

    // Filtrar los resultados por lo que el usuario que consulta puede leer.
    //
    // **Apagado de fabrica**: en un equipo de una sola persona no protege de
    // nadie, y lo que no protege de nadie no se paga. Se enciende donde hay
    // varios -RDP, VDI, un servidor compartido-, que es donde una ruta que no te
    // corresponde ya cuenta media historia.
    declarar(QStringLiteral("search.permissions"), false, validarBooleano);

    // Las carpetas de red que se miran. **Carpetas concretas, no discos
    // enteros**: un recurso de empresa tiene millones de archivos que no le
    // importan a nadie, y meterlos todos seria pagar el escaneo y la memoria de
    // algo que nunca se busca.
    //
    // De fabrica, ninguna: quien tenga un servidor lo dira.
    declarar(QStringLiteral("network.folders"), QStringList(), validarLista);

    // Las bases de datos guardadas (fase G) y cual es la de siempre.
    //
    // Se declaran aqui como cualquier otro ajuste —y no en un archivo aparte—
    // porque **la politica tiene que poder fijarlas**: una empresa que despliega
    // Lemon quiere poner las conexiones de la casa y que nadie las cambie. Un
    // archivo suelto se quedaria fuera de ese camino.
    //
    // **Ninguna contrasena vive aqui.** Lo guardado es el *nombre* de la
    // credencial; el valor esta en el Almacen de Windows.
    declarar(QStringLiteral("db.connections"), QString(), nullptr);
    // Y lo de la fase F: las peticiones guardadas, los entornos y los juegos de
    // cabeceras. **Ni un token aqui dentro**: lo guardado es el nombre de la
    // credencial, y el valor vive en el Almacen de Windows.
    declarar(QStringLiteral("api.requests"), QString(), nullptr);
    declarar(QStringLiteral("api.environments"), QString(), nullptr);
    declarar(QStringLiteral("api.headerSets"), QString(), nullptr);
    declarar(QStringLiteral("db.default"), QString(), nullptr);
    // Y los flujos: consultas, peticiones y macros encadenadas. Lo guardado
    // es **la forma del flujo** —que pasos hay y de donde sale cada valor—;
    // ni una credencial, igual que en las peticiones.
    //
    // Hay que declararlo aqui: lo que no esta declarado **no se guarda y no
    // se lee**, en silencio. Sin esta linea el editor decia que no se pudo
    // guardar y `&` no encontraba nunca nada.
    declarar(QStringLiteral("flow.workflows"), QString(), nullptr);

    // Y el contenido por dentro, **apagado en remoto**. Leer doscientos gigas
    // por SMB para buscar dentro no es aceptable; se enciende a sabiendas.
    declarar(QStringLiteral("network.content"), false, validarBooleano);

    // Lo que un departamento de TI querria poder apagar (fase D). Existen como
    // opciones de verdad -alguien puede no querer el portapapeles y ya esta- y
    // ademas son las que la politica puede fijar.
    declarar(QStringLiteral("clipboard.enabled"), true, validarBooleano);
    declarar(QStringLiteral("capture.enabled"), true, validarBooleano);
    declarar(QStringLiteral("macros.enabled"), true, validarBooleano);

    // El registro de acciones (fase D). **Apagado de fabrica**: un equipo de
    // una persona no tiene a quien responder. El tope de dias tiene maximo de
    // fabrica de 90, que es lo que pide el encargo.
    declarar(QStringLiteral("audit.enabled"), false, validarBooleano);
    declarar(QStringLiteral("audit.days"), 90, validarDias);
    declarar(QStringLiteral("audit.maxMB"), 64, validarDias);

    // La auditoria del portapapeles (fase D2). **De fabrica, nada encendido**:
    // quien lo encienda sabe lo que enciende.
    declarar(QStringLiteral("clipboard.block"), false, validarBooleano);
    declarar(QStringLiteral("clipboard.audit"), false, validarBooleano);
    // El usuario como identificador seudonimo estable. Lo pide una empresa
    // europea que quiera responder por el registro sin llevar el nombre de
    // nadie escrito en cada linea.
    declarar(QStringLiteral("audit.pseudonym"), false, validarBooleano);
    // Los patrones que pone la empresa, como `nombre=expresion;nombre=expresion`.
    // Vacio de fabrica: los de serie son los que no dependen del pais.
    declarar(QStringLiteral("clipboard.patterns"), QString(), nullptr);

    for (const QString& c : m_orden) m_valores[c] = m_def[c].porDefecto;
}

QString Ajustes::carpetaDatos() {
    const QByteArray forzada = qgetenv("LEMON_DATA_DIR");
    if (!forzada.isEmpty()) return QString::fromLocal8Bit(forzada);

    // %ProgramData%\Lemon. Qt lo expone como GenericDataLocation del sistema.
    const QByteArray programData = qgetenv("ProgramData");
    if (!programData.isEmpty())
        return QDir(QString::fromLocal8Bit(programData)).filePath(QStringLiteral("Lemon"));

    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .filePath(QStringLiteral("Lemon"));
}

QString Ajustes::rutaArchivo() {
    return QDir(carpetaDatos()).filePath(QStringLiteral("config.json"));
}

void Ajustes::declarar(const QString& clave, QVariant porDefecto,
                       std::function<bool(QVariant&)> validar) {
    m_def.insert(clave, Definicion{std::move(porDefecto), std::move(validar)});
    m_orden.append(clave);
}

QStringList Ajustes::claves() const { return m_orden; }

QVariant Ajustes::valor(const QString& clave) const {
    // **La política, primero.** Si la empresa lo fijó, eso es lo que vale, y da
    // igual lo que haya en el archivo de configuración de este usuario.
    if (m_politica.fija(clave)) return m_politica.valor(clave);
    return m_valores.value(clave);
}

bool Ajustes::fijadoPorPolitica(const QString& clave) const {
    return m_politica.fija(clave);
}

void Ajustes::releerLaPolitica() { m_politica = Politica::leer(); }

QVariant Ajustes::porDefecto(const QString& clave) const {
    const auto it = m_def.constFind(clave);
    return it == m_def.constEnd() ? QVariant() : it->porDefecto;
}

bool Ajustes::establecer(const QString& clave, const QVariant& nuevo) {
    const auto it = m_def.constFind(clave);
    if (it == m_def.constEnd()) return false;

    // Lo que fija la política **no se cambia**, ni desde la ventana ni desde la
    // consola. Se devuelve que no se pudo, y quien llame lo dirá: fingir que se
    // guardó y que al releerlo salga otra cosa es peor que decir que no.
    if (m_politica.fija(clave)) return false;

    QVariant v = nuevo;
    if (it->validar && !it->validar(v)) return false;
    if (m_valores.value(clave) == v) return true;

    m_valores[clave] = v;
    emit cambio(clave, v);
    return true;
}

bool Ajustes::restablecer(const QString& clave) {
    const auto it = m_def.constFind(clave);
    if (it == m_def.constEnd()) return false;
    return establecer(clave, it->porDefecto);
}

void Ajustes::restablecerTodo() {
    for (const QString& c : m_orden) restablecer(c);
}

bool Ajustes::cargar() {
    // La política, antes que el archivo: lo que fija la empresa gana, y hay que
    // saberlo antes de aceptar nada de lo que hubiera guardado el usuario.
    releerLaPolitica();

    QFile f(rutaArchivo());
    if (!f.exists()) return true;  // sin archivo, mandan los valores por defecto
    if (!f.open(QIODevice::ReadOnly)) return false;

    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    f.close();
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return false;

    const QJsonObject obj = doc.object();
    for (const QString& clave : m_orden) {
        const auto it = obj.constFind(clave);
        if (it == obj.constEnd()) continue;
        // Un valor inválido no rompe nada: se ignora y queda el de por defecto.
        establecer(clave, it->toVariant());
    }
    return true;
}

bool Ajustes::guardar() {
    QDir().mkpath(carpetaDatos());

    QJsonObject obj;
    for (const QString& clave : m_orden)
        obj.insert(clave, QJsonValue::fromVariant(m_valores.value(clave)));

    // QSaveFile escribe a un temporal y renombra: nunca deja el archivo a medias.
    QSaveFile f(rutaArchivo());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    return f.commit();
}

ModoTema Ajustes::tema() const {
    ModoTema m = ModoTema::Oscuro;
    modoDesdeNombre(m_valores.value(QStringLiteral("theme")).toString(), &m);
    return m;
}

bool Ajustes::establecerTema(ModoTema modo) {
    return establecer(QStringLiteral("theme"), nombreModo(modo));
}

bool Ajustes::activo(const QString& clave) const {
    // Por `valor`, no por la tabla: lo que fija la politica manda tambien
    // aqui. Leer la tabla directamente era la forma de saltarsela sin
    // querer, y **el resto de Lemon lee casi todo por estos dos atajos**.
    return valor(clave).toBool();
}

QStringList Ajustes::prefijosDeComandos() const {
    QStringList cuales;
    const QString suyo = texto(QStringLiteral("ps.prefix"));
    if (!suyo.isEmpty()) cuales.append(suyo);

    for (const QString& viejo : {QStringLiteral(">"), QStringLiteral("PWSLL:")})
        if (!cuales.contains(viejo, Qt::CaseInsensitive)) cuales.append(viejo);
    return cuales;
}

QString Ajustes::texto(const QString& clave) const {
    return valor(clave).toString();
}

QString Ajustes::atajoAbrir() const {
    return m_valores.value(QStringLiteral("hotkey.open")).toString();
}

bool Ajustes::establecerAtajoAbrir(const QString& atajo) {
    return establecer(QStringLiteral("hotkey.open"), atajo);
}

}  // namespace lemon
