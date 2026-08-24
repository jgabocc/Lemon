#include "lemon/plataforma/QuienPuedeLeer.h"

#include <QDir>

#ifdef Q_OS_WIN
#include <windows.h>

#include <aclapi.h>
#include <securitybaseapi.h>
#endif

namespace lemon {

#ifdef Q_OS_WIN
namespace {

// El testigo del usuario que consulta, prestado una vez.
//
// `AccessCheck` pide un testigo de **suplantación**, no el del proceso. Se
// duplica una sola vez: duplicarlo por cada carpeta costaría más que la propia
// comprobación, y no cambia entre una pregunta y la siguiente.
HANDLE elTestigo() {
    static HANDLE suyo = nullptr;
    static bool intentado = false;
    if (intentado) return suyo;
    intentado = true;

    HANDLE delProceso = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_DUPLICATE | TOKEN_QUERY,
                          &delProceso))
        return nullptr;

    HANDLE prestado = nullptr;
    if (!DuplicateToken(delProceso, SecurityImpersonation, &prestado))
        prestado = nullptr;
    CloseHandle(delProceso);

    suyo = prestado;
    return suyo;
}

}  // namespace

bool QuienPuedeLeer::preguntarleAWindows(const QString& carpeta) {
    if (carpeta.trimmed().isEmpty()) return true;

    HANDLE testigo = elTestigo();
    if (!testigo) return true;   // sin con qué preguntar, no se esconde nada

    PSECURITY_DESCRIPTOR descriptor = nullptr;
    const QString nativa = QDir::toNativeSeparators(carpeta);
    const DWORD salio = GetNamedSecurityInfoW(
        reinterpret_cast<LPCWSTR>(nativa.utf16()), SE_FILE_OBJECT,
        OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION
            | DACL_SECURITY_INFORMATION,
        nullptr, nullptr, nullptr, nullptr, &descriptor);

    // Si Windows no deja ni mirar los permisos, es que no se llega: eso ya es
    // una respuesta, y es «no».
    if (salio != ERROR_SUCCESS || !descriptor) {
        if (descriptor) LocalFree(descriptor);
        return salio != ERROR_SUCCESS && salio != ERROR_ACCESS_DENIED;
    }

    GENERIC_MAPPING mapa;
    mapa.GenericRead = FILE_GENERIC_READ;
    mapa.GenericWrite = FILE_GENERIC_WRITE;
    mapa.GenericExecute = FILE_GENERIC_EXECUTE;
    mapa.GenericAll = FILE_ALL_ACCESS;

    DWORD pedido = FILE_LIST_DIRECTORY;
    MapGenericMask(&pedido, &mapa);

    PRIVILEGE_SET privilegios;
    DWORD cuantosPrivilegios = sizeof(privilegios);
    DWORD concedido = 0;
    BOOL puede = FALSE;

    const BOOL respondio = AccessCheck(descriptor, testigo, pedido, &mapa,
                                       &privilegios, &cuantosPrivilegios,
                                       &concedido, &puede);
    LocalFree(descriptor);

    // Si la pregunta ni siquiera se pudo hacer, no se esconde nada: esconder por
    // no saber convertiría un fallo nuestro en resultados que faltan, y eso es
    // peor que enseñar de más.
    if (!respondio) return true;
    return puede == TRUE;
}

#else

bool QuienPuedeLeer::preguntarleAWindows(const QString&) { return true; }

#endif

bool QuienPuedeLeer::puedeLeer(const QString& carpeta) {
    if (!m_encendido) return true;

    ++m_preguntas;
    const auto it = m_dicho.constFind(carpeta);
    if (it != m_dicho.constEnd()) {
        ++m_aciertos;
        return it.value();
    }

    const bool puede = preguntarleAWindows(carpeta);
    m_dicho.insert(carpeta, puede);
    return puede;
}

void QuienPuedeLeer::olvidar() { m_dicho.clear(); }

}  // namespace lemon
