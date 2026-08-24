#include "VigilanteDelPortapapeles.h"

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
