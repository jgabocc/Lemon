#include "lemon/Ajustes.h"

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

bool validarTema(QVariant& v) {
    ModoTema m;
    if (!modoDesdeNombre(v.toString(), &m)) return false;
    v = nombreModo(m);
    return true;
}

}  // namespace

Ajustes::Ajustes(QObject* padre) : QObject(padre) {
    // Fase 1: solo lo que hace falta para abrir la ventana.
    declarar(QStringLiteral("theme"), QStringLiteral("dark"), validarTema);
    declarar(QStringLiteral("hotkey.open"), QStringLiteral("Alt+Space"), validarAtajo);
    // Quién manda al abrir un archivo: Windows o las asociaciones que el
    // usuario haya definido dentro de Lemon.
    declarar(QStringLiteral("windows.respectAssoc"), true, validarBooleano);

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
    return m_valores.value(clave);
}

QVariant Ajustes::porDefecto(const QString& clave) const {
    const auto it = m_def.constFind(clave);
    return it == m_def.constEnd() ? QVariant() : it->porDefecto;
}

bool Ajustes::establecer(const QString& clave, const QVariant& nuevo) {
    const auto it = m_def.constFind(clave);
    if (it == m_def.constEnd()) return false;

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

QString Ajustes::atajoAbrir() const {
    return m_valores.value(QStringLiteral("hotkey.open")).toString();
}

bool Ajustes::establecerAtajoAbrir(const QString& atajo) {
    return establecer(QStringLiteral("hotkey.open"), atajo);
}

}  // namespace lemon
