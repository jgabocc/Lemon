#include "lemon/Credenciales.h"

#include <QStringList>

#ifdef Q_OS_WIN
#include <windows.h>

#include <wincred.h>
#endif

namespace lemon {

bool Credenciales::nombreVale(const QString& nombre) {
    if (nombre.isEmpty() || nombre.size() > 64) return false;
    for (const QChar c : nombre) {
        if (c.unicode() > 127) return false;
        if (!c.isLetterOrNumber() && c != QLatin1Char('_')
            && c != QLatin1Char('-'))
            return false;
    }
    return true;
}

QString Credenciales::comoSeGuarda(const QString& nombre) {
    // Con prefijo propio: el almacén es de todo el equipo y una credencial
    // llamada «api» a secas se pisaría con la de cualquier otro programa.
    return QStringLiteral("Lemon:") + nombre;
}

#ifdef Q_OS_WIN

bool Credenciales::guardar(const QString& nombre, const QString& valor) {
    if (!nombreVale(nombre)) return false;

    const QString clave = comoSeGuarda(nombre);
    const QByteArray dato = valor.toUtf8();

    CREDENTIALW c{};
    c.Type = CRED_TYPE_GENERIC;
    c.TargetName = const_cast<LPWSTR>(reinterpret_cast<LPCWSTR>(clave.utf16()));
    c.CredentialBlobSize = DWORD(dato.size());
    c.CredentialBlob =
        reinterpret_cast<LPBYTE>(const_cast<char*>(dato.constData()));
    // **Local a la máquina.** `CRED_PERSIST_ENTERPRISE` lo sincronizaría con el
    // dominio, y un token de producción viajando por el perfil móvil de alguien
    // es exactamente lo que esto viene a evitar.
    c.Persist = CRED_PERSIST_LOCAL_MACHINE;

    return CredWriteW(&c, 0) == TRUE;
}

QString Credenciales::leer(const QString& nombre) {
    if (!nombreVale(nombre)) return {};

    const QString clave = comoSeGuarda(nombre);
    PCREDENTIALW c = nullptr;
    if (CredReadW(reinterpret_cast<LPCWSTR>(clave.utf16()), CRED_TYPE_GENERIC, 0,
                  &c)
        == TRUE) {
        const QString valor = QString::fromUtf8(
            reinterpret_cast<const char*>(c->CredentialBlob),
            int(c->CredentialBlobSize));
        CredFree(c);
        return valor;
    }

    // Y si no está, la variable de entorno de las cuentas de servicio. **Solo
    // si no está**: el almacén manda siempre que exista, para que una variable
    // mal puesta no pueda pisar la credencial buena de un equipo de verdad.
    return qEnvironmentVariable(comoVariable(nombre).toLocal8Bit().constData());
}

bool Credenciales::borrar(const QString& nombre) {
    if (!nombreVale(nombre)) return false;
    const QString clave = comoSeGuarda(nombre);
    return CredDeleteW(reinterpret_cast<LPCWSTR>(clave.utf16()), CRED_TYPE_GENERIC,
                       0)
           == TRUE;
}

QStringList Credenciales::nombres() {
    QStringList fuera;
    DWORD cuantas = 0;
    PCREDENTIALW* cuales = nullptr;

    const QString filtro = QStringLiteral("Lemon:*");
    if (CredEnumerateW(reinterpret_cast<LPCWSTR>(filtro.utf16()), 0, &cuantas,
                       &cuales)
        != TRUE)
        return fuera;

    for (DWORD n = 0; n < cuantas; ++n) {
        const QString entera = QString::fromWCharArray(cuales[n]->TargetName);
        fuera.append(entera.mid(QStringLiteral("Lemon:").size()));
    }
    CredFree(cuales);
    fuera.sort();
    return fuera;
}

#else

bool Credenciales::guardar(const QString&, const QString&) { return false; }
QString Credenciales::leer(const QString& nombre) {
    return qEnvironmentVariable(comoVariable(nombre).toLocal8Bit().constData());
}
bool Credenciales::borrar(const QString&) { return false; }
QStringList Credenciales::nombres() { return {}; }

#endif

}  // namespace lemon
