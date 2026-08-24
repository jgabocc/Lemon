// Atajo global en Windows: RegisterHotKey sobre una ventana de solo mensajes.
//
// Se usa una ventana propia (HWND_MESSAGE) en lugar de registrar el atajo al
// hilo, para que WM_HOTKEY llegue siempre, sin depender de cómo Qt reparta los
// mensajes de hilo.
#include "lemon/plataforma/AtajoGlobal.h"

#ifdef Q_OS_WIN

#include <QKeySequence>

#include <windows.h>

namespace lemon {
namespace {

constexpr int kIdAtajo = 0x1EE7;

// Traduce la tecla de Qt al código virtual de Windows.
UINT teclaVirtual(Qt::Key tecla) {
    if (tecla >= Qt::Key_A && tecla <= Qt::Key_Z)
        return static_cast<UINT>('A' + (tecla - Qt::Key_A));
    if (tecla >= Qt::Key_0 && tecla <= Qt::Key_9)
        return static_cast<UINT>('0' + (tecla - Qt::Key_0));
    if (tecla >= Qt::Key_F1 && tecla <= Qt::Key_F24)
        return static_cast<UINT>(VK_F1 + (tecla - Qt::Key_F1));

    switch (tecla) {
        case Qt::Key_Space:     return VK_SPACE;
        case Qt::Key_Return:
        case Qt::Key_Enter:     return VK_RETURN;
        case Qt::Key_Tab:       return VK_TAB;
        case Qt::Key_Escape:    return VK_ESCAPE;
        case Qt::Key_Backspace: return VK_BACK;
        case Qt::Key_Insert:    return VK_INSERT;
        case Qt::Key_Delete:    return VK_DELETE;
        case Qt::Key_Home:      return VK_HOME;
        case Qt::Key_End:       return VK_END;
        case Qt::Key_PageUp:    return VK_PRIOR;
        case Qt::Key_PageDown:  return VK_NEXT;
        case Qt::Key_Left:      return VK_LEFT;
        case Qt::Key_Right:     return VK_RIGHT;
        case Qt::Key_Up:        return VK_UP;
        case Qt::Key_Down:      return VK_DOWN;
        case Qt::Key_Print:     return VK_SNAPSHOT;
        case Qt::Key_Pause:     return VK_PAUSE;
        case Qt::Key_Comma:     return VK_OEM_COMMA;
        case Qt::Key_Period:    return VK_OEM_PERIOD;
        case Qt::Key_Minus:     return VK_OEM_MINUS;
        case Qt::Key_Plus:      return VK_OEM_PLUS;
        case Qt::Key_Slash:     return VK_OEM_2;
        case Qt::Key_Backslash: return VK_OEM_5;
        case Qt::Key_Semicolon: return VK_OEM_1;
        case Qt::Key_Apostrophe:return VK_OEM_7;
        case Qt::Key_BracketLeft:  return VK_OEM_4;
        case Qt::Key_BracketRight: return VK_OEM_6;
        case Qt::Key_QuoteLeft: return VK_OEM_3;
        default: break;
    }
    return 0;
}

UINT modificadores(Qt::KeyboardModifiers m) {
    UINT r = 0;
    if (m & Qt::ControlModifier) r |= MOD_CONTROL;
    if (m & Qt::ShiftModifier)   r |= MOD_SHIFT;
    if (m & Qt::AltModifier)     r |= MOD_ALT;
    if (m & Qt::MetaModifier)    r |= MOD_WIN;
    return r;
}

class AtajoGlobalWin : public AtajoGlobal {
public:
    explicit AtajoGlobalWin(QObject* padre) : AtajoGlobal(padre) { crearVentana(); }

    ~AtajoGlobalWin() override {
        liberar();
        if (m_hwnd) {
            ::DestroyWindow(m_hwnd);
            m_hwnd = nullptr;
        }
    }

    Resultado registrar(const QString& atajo) override {
        liberar();
        if (!m_hwnd) return Resultado::NoDisponible;

        const QKeySequence seq(atajo, QKeySequence::PortableText);
        if (seq.isEmpty() || seq.count() != 1) return Resultado::Invalido;

        const QKeyCombination combo = seq[0];
        const UINT vk  = teclaVirtual(combo.key());
        const UINT mod = modificadores(combo.keyboardModifiers());
        if (vk == 0 || mod == 0) return Resultado::Invalido;

        // MOD_NOREPEAT evita que mantener pulsado abra y cierre en bucle.
        if (!::RegisterHotKey(m_hwnd, kIdAtajo, mod | MOD_NOREPEAT, vk)) {
            const DWORD err = ::GetLastError();
            return err == ERROR_HOTKEY_ALREADY_REGISTERED ? Resultado::YaTomado
                                                          : Resultado::Invalido;
        }
        m_actual = seq.toString(QKeySequence::PortableText);
        return Resultado::Registrado;
    }

    void liberar() override {
        if (m_hwnd && !m_actual.isEmpty()) ::UnregisterHotKey(m_hwnd, kIdAtajo);
        m_actual.clear();
    }

    void avisar() { emit activado(); }

    // El mismo mensaje que pone Windows, en la misma cola, a la misma ventana.
    // Lo que corre a partir de aquí es el procedimiento de ventana de verdad.
    bool dispararComoElSistema() override {
        if (!m_hwnd || m_actual.isEmpty()) return false;
        return ::PostMessageW(m_hwnd, WM_HOTKEY, kIdAtajo, 0) != FALSE;
    }

private:
    void crearVentana();

    HWND m_hwnd = nullptr;
};

constexpr wchar_t kClaseVentana[] = L"LemonAtajoGlobal";

LRESULT CALLBACK procedimiento(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_HOTKEY && static_cast<int>(wp) == kIdAtajo) {
        auto* dueno = reinterpret_cast<AtajoGlobalWin*>(
            ::GetWindowLongPtrW(h, GWLP_USERDATA));
        if (dueno) dueno->avisar();
        return 0;
    }
    return ::DefWindowProcW(h, msg, wp, lp);
}

void AtajoGlobalWin::crearVentana() {
    static bool registrada = false;
    HINSTANCE instancia = ::GetModuleHandleW(nullptr);
    if (!registrada) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = procedimiento;
        wc.hInstance = instancia;
        wc.lpszClassName = kClaseVentana;
        if (!::RegisterClassExW(&wc) &&
            ::GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
            return;
        registrada = true;
    }
    m_hwnd = ::CreateWindowExW(0, kClaseVentana, L"Lemon", 0, 0, 0, 0, 0,
                               HWND_MESSAGE, nullptr, instancia, nullptr);
    if (m_hwnd)
        ::SetWindowLongPtrW(m_hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
}

}  // namespace

std::unique_ptr<AtajoGlobal> crearAtajoGlobal(QObject* padre) {
    return std::make_unique<AtajoGlobalWin>(padre);
}

}  // namespace lemon

#endif  // Q_OS_WIN
