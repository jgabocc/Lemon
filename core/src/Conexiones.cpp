#include "lemon/Conexiones.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStringList>
#include <QUrl>

#include "lemon/Ajustes.h"
#include "lemon/Credenciales.h"

namespace lemon {
namespace {

constexpr const char* kClave = "db.connections";
constexpr const char* kCualPorDefecto = "db.default";

}  // namespace

QJsonObject Conexion::aJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("name"), nombre);
    o.insert(QStringLiteral("engine"), motor);
    o.insert(QStringLiteral("server"), servidor);
    o.insert(QStringLiteral("database"), base);
    o.insert(QStringLiteral("user"), usuario);
    o.insert(QStringLiteral("credential"), credencial);
    if (!opciones.isEmpty()) o.insert(QStringLiteral("options"), opciones);
    o.insert(QStringLiteral("writable"), escribible);
    o.insert(QStringLiteral("production"), esProduccion);
    return o;
}

Conexion Conexion::desdeJson(const QJsonObject& o) {
    Conexion c;
    c.nombre = o.value(QStringLiteral("name")).toString();
    c.motor = o.value(QStringLiteral("engine")).toString().toLower();
    c.servidor = o.value(QStringLiteral("server")).toString();
    c.base = o.value(QStringLiteral("database")).toString();
    c.usuario = o.value(QStringLiteral("user")).toString();
    c.credencial = o.value(QStringLiteral("credential")).toString();
    c.opciones = o.value(QStringLiteral("options")).toString();
    c.escribible = o.value(QStringLiteral("writable")).toBool();
    c.esProduccion = o.value(QStringLiteral("production")).toBool();
    return c;
}

QString Conexion::comoLoLlamaQt() const {
    // SQL Server va por ODBC, que es lo nativo de Windows y lo que ya trae Qt
    // compilado. MySQL y MariaDB comparten controlador.
    static const QHash<QString, QString> kCuales = {
        {QStringLiteral("sqlite"), QStringLiteral("QSQLITE")},
        {QStringLiteral("postgres"), QStringLiteral("QPSQL")},
        {QStringLiteral("postgresql"), QStringLiteral("QPSQL")},
        {QStringLiteral("mysql"), QStringLiteral("QMYSQL")},
        {QStringLiteral("mariadb"), QStringLiteral("QMYSQL")},
        {QStringLiteral("sqlserver"), QStringLiteral("QODBC")},
        {QStringLiteral("mssql"), QStringLiteral("QODBC")},
        {QStringLiteral("odbc"), QStringLiteral("QODBC")},
    };
    return kCuales.value(motor.trimmed().toLower());
}

QStringList Conexiones::motores() {
    return {QStringLiteral("sqlite"), QStringLiteral("postgres"),
            QStringLiteral("mysql"), QStringLiteral("sqlserver")};
}

QList<Conexion> Conexiones::todas() {
    Ajustes a;
    a.cargar();

    QList<Conexion> fuera;
    const QJsonArray guardadas =
        QJsonDocument::fromJson(a.texto(QString::fromLatin1(kClave)).toUtf8())
            .array();
    for (const QJsonValue& v : guardadas) {
        const Conexion c = Conexion::desdeJson(v.toObject());
        if (c.vale()) fuera.append(c);
    }
    return fuera;
}

bool Conexiones::guardar(const QList<Conexion>& cuales) {
    QJsonArray lista;
    for (const Conexion& c : cuales)
        if (c.vale()) lista.append(c.aJson());

    Ajustes a;
    a.cargar();
    if (!a.establecer(QString::fromLatin1(kClave),
                      QString::fromUtf8(
                          QJsonDocument(lista).toJson(QJsonDocument::Compact))))
        return false;
    return a.guardar();
}

Conexion Conexiones::porNombre(const QString& nombre) {
    for (const Conexion& c : todas())
        if (c.nombre.compare(nombre, Qt::CaseInsensitive) == 0) return c;
    return {};
}

Conexion Conexiones::laPorDefecto() {
    Ajustes a;
    a.cargar();
    const QString cual = a.texto(QString::fromLatin1(kCualPorDefecto));
    if (!cual.isEmpty()) {
        const Conexion c = porNombre(cual);
        if (c.vale()) return c;
    }
    // Sin ninguna elegida, la primera que haya: quien tiene una sola conexión no
    // tiene por qué elegirla.
    const QList<Conexion> cuales = todas();
    return cuales.isEmpty() ? Conexion{} : cuales.first();
}

bool Conexiones::establecerLaPorDefecta(const QString& nombre) {
    if (!nombre.isEmpty() && !porNombre(nombre).vale()) return false;

    Ajustes a;
    a.cargar();
    if (!a.establecer(QString::fromLatin1(kCualPorDefecto), nombre)) return false;
    return a.guardar();
}

bool Conexiones::poner(const Conexion& cual) {
    if (!cual.vale()) return false;

    QList<Conexion> cuales = todas();
    bool reemplazada = false;
    for (Conexion& c : cuales) {
        if (c.nombre.compare(cual.nombre, Qt::CaseInsensitive) != 0) continue;
        c = cual;
        reemplazada = true;
        break;
    }
    if (!reemplazada) cuales.append(cual);
    return guardar(cuales);
}

bool Conexiones::quitar(const QString& nombre) {
    QList<Conexion> cuales = todas();
    const int antes = int(cuales.size());
    for (int n = int(cuales.size()) - 1; n >= 0; --n)
        if (cuales.at(n).nombre.compare(nombre, Qt::CaseInsensitive) == 0)
            cuales.removeAt(n);
    if (int(cuales.size()) == antes) return false;

    // Y la credencial se va con ella: dejarla suelta es una contraseña de
    // producción viviendo en el almacén sin que nadie sepa de qué era.
    const Conexion suya = porNombre(nombre);
    if (!suya.credencial.isEmpty()) Credenciales::borrar(suya.credencial);

    return guardar(cuales);
}

Conexion Conexiones::desdeCadena(const QString& cadena, QString* contrasenaFuera) {
    Conexion c;
    QStringList sobra;

    // ── la forma de dirección ──────────────────────────────────────
    //
    //     postgres://ana:clave@servidor:5432/ventas
    //     sqlite:///D:/datos/tuyo.db
    //
    // Es como se escriben en todas partes y es lo que alguien va a teclear.
    // La otra forma —`Server=…;Database=…`— es la de ODBC y sigue valiendo:
    // es la que trae pegada quien copia una cadena de una aplicación vieja.
    const QString limpia = cadena.trimmed();
    const int dosPuntos = limpia.indexOf(QStringLiteral("://"));
    if (dosPuntos > 0) {
        c.motor = limpia.left(dosPuntos).toLower();

        QString resto = limpia.mid(dosPuntos + 3);

        // SQLite no tiene servidor ni usuario: lo que hay detrás es la ruta del
        // archivo, y punto. Tratarla como un anónimo «anfitrión» partiría
        // `D:/datos/tuyo.db` por la primera barra.
        if (c.comoLoLlamaQt() == QLatin1String("QSQLITE")) {
            c.base = QDir::fromNativeSeparators(resto);
            // `sqlite:///ruta` lleva una barra de más por la parte de anfitrión
            // vacía, que es como se escribe una ruta absoluta en una dirección.
            if (c.base.startsWith(QLatin1Char('/')) && c.base.size() > 2
                && c.base.at(2) == QLatin1Char(':'))
                c.base.remove(0, 1);
            return c;
        }

        const int barra = resto.indexOf(QLatin1Char('/'));
        if (barra >= 0) {
            c.base = resto.mid(barra + 1);
            resto = resto.left(barra);
        }

        // La arroba **por la derecha**: una contraseña puede llevar arrobas, y
        // un anfitrión no.
        const int arroba = resto.lastIndexOf(QLatin1Char('@'));
        if (arroba >= 0) {
            const QString quien = resto.left(arroba);
            resto = resto.mid(arroba + 1);
            const int dosP = quien.indexOf(QLatin1Char(':'));
            if (dosP >= 0) {
                c.usuario = QUrl::fromPercentEncoding(quien.left(dosP).toUtf8());
                // **Aquí es donde se corta.** La contraseña sale de la cadena y
                // no vuelve a entrar: quien llame la guarda en el Almacén.
                if (contrasenaFuera)
                    *contrasenaFuera =
                        QUrl::fromPercentEncoding(quien.mid(dosP + 1).toUtf8());
            } else {
                c.usuario = QUrl::fromPercentEncoding(quien.toUtf8());
            }
        }
        c.servidor = resto;
        return c;
    }

    for (const QString& trozo :
         cadena.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const int igual = trozo.indexOf(QLatin1Char('='));
        if (igual <= 0) continue;

        const QString cual = trozo.left(igual).trimmed().toLower().remove(
            QLatin1Char(' '));
        const QString valor = trozo.mid(igual + 1).trimmed();

        if (cual == QLatin1String("server") || cual == QLatin1String("host")
            || cual == QLatin1String("datasource") || cual == QLatin1String("addr")) {
            c.servidor = valor;
        } else if (cual == QLatin1String("database")
                   || cual == QLatin1String("initialcatalog")
                   || cual == QLatin1String("dbname")) {
            c.base = valor;
        } else if (cual == QLatin1String("userid") || cual == QLatin1String("user")
                   || cual == QLatin1String("uid")) {
            c.usuario = valor;
        } else if (cual == QLatin1String("password") || cual == QLatin1String("pwd")) {
            // **Aquí es donde se corta.** La contraseña sale de la cadena y no
            // vuelve a entrar: quien llame la guarda en el Almacén.
            if (contrasenaFuera) *contrasenaFuera = valor;
        } else {
            sobra.append(trozo.trimmed());
        }
    }
    c.opciones = sobra.join(QLatin1Char(';'));

    // Una cadena de ODBC sin motor escrito **es** ODBC: es la única que se
    // escribe así. Sin esto la conexión se guardaba sin motor y luego no había
    // con qué abrirla, diciendo solo «no se sabe hablar con «»».
    if (c.motor.isEmpty() && !cadena.trimmed().isEmpty())
        c.motor = QStringLiteral("odbc");
    return c;
}

}  // namespace lemon
