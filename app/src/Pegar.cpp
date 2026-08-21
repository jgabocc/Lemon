#include "Pegar.h"

#include <QApplication>
#include <QClipboard>
#include <QThread>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace lemon::pegar {

namespace {

#ifdef Q_OS_WIN
HWND g_dondeEstabas = nullptr;

// Windows no deja que una aplicación cualquiera se ponga delante porque sí.
//
// La regla es que solo puede hacerlo quien tiene el foco, y aquí el foco lo
// tiene Lemon. El apaño de toda la vida es engancharse al hilo de aquella
// ventana durante un instante: mientras dos hilos comparten su cola de
// entrada, para Windows son uno, y entonces sí deja.
class ComoSiFueramosElMismo {
public:
    explicit ComoSiFueramosElMismo(HWND otra) {
        m_suyo = ::GetWindowThreadProcessId(otra, nullptr);
        m_nuestro = ::GetCurrentThreadId();
        if (m_suyo != 0 && m_suyo != m_nuestro)
            m_enganchado = ::AttachThreadInput(m_nuestro, m_suyo, TRUE);
    }
    ~ComoSiFueramosElMismo() {
        if (m_enganchado) ::AttachThreadInput(m_nuestro, m_suyo, FALSE);
    }

private:
    DWORD m_suyo = 0;
    DWORD m_nuestro = 0;
    bool m_enganchado = false;
};

void unaTecla(WORD tecla, bool soltando) {
    INPUT entrada{};
    entrada.type = INPUT_KEYBOARD;
    entrada.ki.wVk = tecla;
    entrada.ki.dwFlags = soltando ? KEYEVENTF_KEYUP : 0;
    ::SendInput(1, &entrada, sizeof(INPUT));
}

// Ctrl+V, y con cuidado.
//
// Si quien pulsó el atajo todavía tiene el Ctrl o el Alt hundidos —muy probable,
// porque el atajo es Ctrl+Alt+V— hay que soltarlos primero. Si no, lo que llega
// a la otra aplicación es Ctrl+Alt+V otra vez y no pega nada.
void mandarPegar() {
    for (const WORD t : {VK_LMENU, VK_RMENU, VK_LSHIFT, VK_RSHIFT, VK_LWIN, VK_RWIN}) {
        if (::GetAsyncKeyState(t) & 0x8000) unaTecla(t, true);
    }
    for (const WORD t : {VK_LCONTROL, VK_RCONTROL, VK_CONTROL}) {
        if (::GetAsyncKeyState(t) & 0x8000) unaTecla(t, true);
    }

    unaTecla(VK_CONTROL, false);
    unaTecla('V', false);
    unaTecla('V', true);
    unaTecla(VK_CONTROL, true);
}
#endif

}  // namespace

void recordarDondeEstabas() {
#ifdef Q_OS_WIN
    const HWND delante = ::GetForegroundWindow();
    // Si ya es una ventana nuestra, no se pisa lo que hubiera apuntado: quiere
    // decir que el atajo se pulsó con Lemon abierto.
    if (delante && ::GetWindowThreadProcessId(delante, nullptr)
                       != ::GetCurrentThreadId())
        g_dondeEstabas = delante;
#endif
}

bool hayDondeVolver() {
#ifdef Q_OS_WIN
    return g_dondeEstabas != nullptr && ::IsWindow(g_dondeEstabas);
#else
    return false;
#endif
}

void soloCopiar(const QString& texto) {
    if (QClipboard* p = QApplication::clipboard()) p->setText(texto);
}

bool ahiDonde(const QString& texto) {
    soloCopiar(texto);
    return soloPegarAhi();
}

bool soloPegarAhi() {
#ifdef Q_OS_WIN
    if (!hayDondeVolver()) return false;

    const HWND destino = g_dondeEstabas;
    {
        ComoSiFueramosElMismo truco(destino);
        // Solo traerla al frente. **Sin `SetFocus`**: eso le daria el foco a la
        // ventana de arriba, y se lo quitaria al cuadro de texto de dentro, que
        // es justo donde hay que pegar. Al traer una ventana al frente, Windows
        // le devuelve el foco al hijo que lo tenia, que es lo que queremos.
        ::SetForegroundWindow(destino);
    }

    // Un respiro para que la otra ventana termine de despertarse. Sin esto, la
    // pulsación llega antes de que tenga el foco y se pierde.
    QThread::msleep(60);

    if (::GetForegroundWindow() != destino) return false;
    mandarPegar();
    return true;
#else
    return false;
#endif
}

}  // namespace lemon::pegar
