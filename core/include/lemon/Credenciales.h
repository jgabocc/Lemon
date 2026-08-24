// Los tokens, donde tienen que estar: en el Almacén de credenciales de Windows.
//
// **No van en el archivo de la petición ni en la configuración exportable. Sin
// excepción**: un archivo con un token de producción termina en un repositorio
// en dos semanas, y desde ahí ya no se puede recoger.
//
// La petición nombra la credencial; el valor se resuelve **en memoria** al
// disparar. No aparece en el registro, ni en pantalla, ni en el archivo temporal
// de la respuesta.
//
// ── las cuentas de servicio ─────────────────────────────────────────────────
//
// El almacén es por usuario, así que en un agente de integración continua —donde
// no hay usuario interactivo— no sirve. Ahí se resuelve desde
// `LEMON_CRED_<nombre>`, **solo si no hay nada en el almacén**: el almacén manda
// siempre que exista, para que una variable de entorno mal puesta no pueda pisar
// la credencial buena de un equipo de verdad.
//
// El nombre admite **solo ASCII y guion bajo**: un agente de integración en
// Linux no acepta variables de entorno con tildes, y una credencial que funciona
// aquí y no allí es peor que una que no funciona en ninguno de los dos.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Tokens where they belong: in the Windows Credential Manager.
//
// **They do not go in the request file or in exportable settings. No
// exceptions**: a file with a production token ends up in a repository within
// two weeks.
//
// For service accounts, where a per-user store is no use, it resolves from
// `LEMON_CRED_<name>`, **only if the store has nothing**.
#pragma once

#include <QString>

namespace lemon {

class Credenciales {
public:
    // Guarda un valor con este nombre. Devuelve si se pudo.
    static bool guardar(const QString& nombre, const QString& valor);
    // Lo lee. Vacío si no está.
    static QString leer(const QString& nombre);
    static bool borrar(const QString& nombre);
    // Los nombres que hay, sin sus valores.
    static QStringList nombres();

    // ¿Vale este nombre? Solo ASCII, cifras y guion bajo.
    static bool nombreVale(const QString& nombre);

    // La variable de entorno que corresponde a un nombre.
    static QString comoVariable(const QString& nombre) {
        return QStringLiteral("LEMON_CRED_") + nombre.toUpper();
    }

private:
    static QString comoSeGuarda(const QString& nombre);
};

}  // namespace lemon
