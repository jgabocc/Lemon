#include "VigilanteDelPortapapeles.h"

#include "lemon/Conexiones.h"
#include "lemon/Credenciales.h"
#include "lemon/PeticionesGuardadas.h"
#include "lemon/RegistroDeAcciones.h"

#include <QApplication>
#include <QClipboard>
#include <QMimeData>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#include "lemon/Portapapeles.h"

namespace lemon {

namespace {

#ifdef Q_OS_WIN
// ¿Está puesto ese formato en el portapapeles?
bool hayFormato(const wchar_t* nombre) {
    const UINT formato = ::RegisterClipboardFormatW(nombre);
    return formato != 0 && ::IsClipboardFormatAvailable(formato);
}

// Algunos de estos formatos no valen por estar: llevan un número dentro, y es
// ese número el que dice que sí o que no. Cero es que no.
//
// Leerlo obliga a abrir el portapapeles, que puede estar ocupado por otro. Si
// no se puede abrir se contesta «no lo sé», y quien pregunta decide.
bool diceQueNo(const wchar_t* nombre, bool* seSupo) {
    *seSupo = false;
    const UINT formato = ::RegisterClipboardFormatW(nombre);
    if (formato == 0 || !::IsClipboardFormatAvailable(formato)) return false;

    // Presente pero ilegible ya es señal suficiente: nadie pone esto para
    // decir que sí.
    *seSupo = true;
    if (!::OpenClipboard(nullptr)) return true;

    bool que = true;
    if (const HANDLE h = ::GetClipboardData(formato)) {
        if (const void* datos = ::GlobalLock(h)) {
            if (::GlobalSize(h) >= sizeof(DWORD))
                que = *static_cast<const DWORD*>(datos) == 0;
            ::GlobalUnlock(h);
        }
    }
    ::CloseClipboard();
    return que;
}
#endif

}  // namespace

VigilanteDelPortapapeles::VigilanteDelPortapapeles(Portapapeles& donde, QObject* padre)
    : QObject(padre), m_donde(donde) {}

bool VigilanteDelPortapapeles::esReservado() {
#ifdef Q_OS_WIN
    // Este vale por estar puesto: es el que dice «no me apuntes en ningún
    // historial», sin más.
    if (hayFormato(L"ExcludeClipboardContentFromMonitorProcessing")) return true;

    // Estos dos llevan un número dentro y hay que leerlo.
    bool seSupo = false;
    if (diceQueNo(L"CanIncludeInClipboardHistory", &seSupo) && seSupo) return true;
    if (diceQueNo(L"CanUploadToCloudClipboard", &seSupo) && seSupo) return true;
    return false;
#else
    return false;
#endif
}

// ¿Esto es el valor de una credencial que Lemon conoce?
//
// Se compara con el valor entero, no por trozos: un token es una cadena larga y
// buscar pedazos suyos dentro de un texto normal daría falsos positivos que
// harían que la gente aprendiera a ignorar el aviso.
//
// **Y no se apunta nada.** Apuntar que existió sería contestarle que sí a quien
// dijo que eso no existe para nadie. La regla 7 no admite matices.
bool VigilanteDelPortapapeles::llevaUnaCredencial(const QString& texto) const {
    if (texto.trimmed().size() < 8) return false;   // nada corto es un token

    QStringList cuales;
    for (const Peticion_API& p : PeticionesGuardadas::todas()) {
        if (!p.credencial.isEmpty()) cuales.append(p.credencial);
        if (!p.jwt.isEmpty()) cuales.append(p.jwt);
    }
    for (const Conexion& c : Conexiones::todas())
        if (!c.credencial.isEmpty()) cuales.append(c.credencial);
    cuales.removeDuplicates();

    for (const QString& nombre : cuales) {
        const QString valor = Credenciales::leer(nombre);
        if (valor.trimmed().size() < 8) continue;
        if (texto.contains(valor)) return true;
    }
    return false;
}

void VigilanteDelPortapapeles::arrancar() {
    if (m_enMarcha) return;
    if (QClipboard* p = QApplication::clipboard()) {
        connect(p, &QClipboard::dataChanged, this,
                &VigilanteDelPortapapeles::alCambiarElPortapapeles);
        m_enMarcha = true;
    }
}

void VigilanteDelPortapapeles::parar() {
    if (!m_enMarcha) return;
    if (QClipboard* p = QApplication::clipboard()) disconnect(p, nullptr, this, nullptr);
    m_enMarcha = false;
}

void VigilanteDelPortapapeles::loPusimosNosotros(const QString& texto) {
    m_loNuestro = texto;
}

void VigilanteDelPortapapeles::alCambiarElPortapapeles() {
    QClipboard* p = QApplication::clipboard();
    if (!p) return;

    // Solo texto. Una imagen no se puede editar aquí ni se lee en una fila, y
    // guardarla costaría megas por cada captura de pantalla que alguien haga.
    const QMimeData* que = p->mimeData();
    if (!que || !que->hasText()) return;

    const QString texto = p->text();
    if (texto.isEmpty()) return;

    // Lo que acabamos de poner nosotros para pegarlo no se vuelve a apuntar.
    if (!m_loNuestro.isEmpty() && texto == m_loNuestro) {
        m_loNuestro.clear();
        return;
    }

    // Y lo que su dueño marcó como reservado, tampoco. Nunca.
    //
    // **Ni siquiera genera línea de auditoría.** Quien marca algo como
    // reservado está diciendo «esto no existe para nadie», y apuntar que existió
    // sería contestarle que sí. La regla 7 no admite matices.
    if (esReservado()) return;

    // ── el cruce con la fase F: una credencial resuelta no entra ────────
    //
    // Copiar un trozo de la respuesta de una API es normal, y una respuesta es
    // de los sitios donde más probable es que haya un token dentro. Si lo que se
    // va a guardar **es** el valor de una credencial del Almacén, no entra: ni
    // se encola, ni se apunta, ni se resume.
    //
    // Solo se miran las credenciales que Lemon conoce por su nombre —las de las
    // peticiones guardadas y las de las conexiones—, no el Almacén entero: leer
    // todas las contraseñas del equipo en cada copia sería peor que el problema
    // que resuelve.
    if (llevaUnaCredencial(texto)) {
        emit seBloqueo();
        return;
    }

    // Los patrones, **antes de encolar y en memoria**.
    //
    // El énfasis es impedir, no anotar: la auditoría llega tarde y Lemon está en
    // el camino. Lo que se bloquea no llega a ninguna estructura de Lemon.
    const QString reconocido = m_patrones.queReconoce(texto);
    if (!reconocido.isEmpty()) {
        if (m_auditar) {
            RegistroDeAcciones::DelPortapapeles suyo;
            suyo.clase = QStringLiteral("text");
            suyo.tamano = texto.toUtf8().size();
            suyo.resumen = RegistroDeAcciones::resumenDe(texto.toUtf8());
            suyo.clasificacion = reconocido;
            suyo.bloqueado = true;
            RegistroDeAcciones::elDelProceso().apuntarDelPortapapeles(suyo);
        }
        emit seBloqueo();
        return;
    }

    // Y lo que sí entra, apuntado: qué clase era, cuánto ocupaba y su resumen.
    // **Ni una muestra, ni los primeros caracteres.**
    if (m_auditar) {
        RegistroDeAcciones::DelPortapapeles suyo;
        suyo.clase = QStringLiteral("text");
        suyo.tamano = texto.toUtf8().size();
        suyo.resumen = RegistroDeAcciones::resumenDe(texto.toUtf8());
        RegistroDeAcciones::elDelProceso().apuntarDelPortapapeles(suyo);
    }

    m_donde.anadir(texto);
}

}  // namespace lemon
