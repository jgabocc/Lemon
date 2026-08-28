#include "VigilanteDelPortapapeles.h"

#include "lemon/Conexiones.h"
#include "lemon/Credenciales.h"
#include "lemon/PeticionesGuardadas.h"
#include "lemon/RegistroDeAcciones.h"

#include <QApplication>
#include <QtConcurrent>
#include <QFutureWatcher>
#include <QEventLoop>
#include <QElapsedTimer>
#include <QCoreApplication>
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

// Cambió algo. **No se mira ahora.**
//
// Ver `VigilanteDelPortapapeles.h`: abrir el portapapeles en el mismo instante
// en que otro programa lo está escribiendo es lo que le hace fallar a él. Se
// espera un respiro y se mira una vez.
void VigilanteDelPortapapeles::alCambiarElPortapapeles() {
    if (!m_espera) {
        m_espera = new QTimer(this);
        m_espera->setSingleShot(true);
        // Suficiente para que el que copió haya soltado, y poco para que la
        // lista de Lemon no parezca que va con retraso.
        m_espera->setInterval(150);
        connect(m_espera, &QTimer::timeout, this,
                &VigilanteDelPortapapeles::mirarLoCopiado);
    }
    // Reiniciar: si llegan tres copias seguidas, se mira **la última**, que es
    // la que se quedó puesta.
    m_espera->start();
}

void VigilanteDelPortapapeles::mirarLoCopiado() {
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

    // ── y lo caro, **fuera del hilo de la ventana** ──────────────────
    //
    // Mirar los patrones cuesta en proporción a lo copiado **y a cuántos
    // patrones tenga puestos la empresa**: medido, un milisegundo por patrón y
    // mega. Con treinta patrones propios y diez megas copiados son casi cuatro
    // décimas de ventana congelada, y eso corre en **cada copia**.
    //
    // La regla 3 dice que lo que tarda va fuera. Aquí no hace falta otro proceso
    // —mandar lo copiado por una tubería sería darle otra puerta a lo que las
    // reglas 6 y 7 protegen—: basta con otro hilo, que no lo saca de este
    // proceso y no lo escribe en ningún sitio.
    //
    // **Y nada entra hasta que vuelve.** El énfasis sigue siendo impedir, no
    // anotar: lo que se bloquea no llega a ninguna estructura de Lemon, y lo que
    // pasa se encola cuando ya se sabe que pasa.
    const quint64 esta = ++m_cual;
    ++m_mirando;

    auto* elQueMira = new QFutureWatcher<LoQueSalio>(this);
    connect(elQueMira, &QFutureWatcher<LoQueSalio>::finished, this,
            [this, elQueMira, texto, esta] {
                const LoQueSalio salio = elQueMira->result();
                elQueMira->deleteLater();
                --m_mirando;

                // Si mientras se miraba llegó otra copia, esta ya no vale:
                // encolarla pondría en la lista algo que ya no está en el
                // portapapeles.
                if (esta != m_cual) return;
                conLoQueSalio(texto, salio);
            });
    elQueMira->setFuture(QtConcurrent::run(
        [this, texto] { return mirarLoQueCuesta(texto); }));
}

// Lo caro, en el hilo que sea. **No toca nada de Lemon**: mira y contesta.
VigilanteDelPortapapeles::LoQueSalio VigilanteDelPortapapeles::mirarLoQueCuesta(
    const QString& texto) const {
    LoQueSalio salio;

    // El cruce con la fase F: una credencial resuelta no entra. Copiar un trozo
    // de la respuesta de una API es normal, y una respuesta es de los sitios
    // donde más probable es que haya un token dentro.
    if (llevaUnaCredencial(texto)) {
        salio.esUnaCredencial = true;
        return salio;
    }
    salio.reconocido = m_patrones.queReconoce(texto);
    return salio;
}

// Y esto ya de vuelta, en el hilo de la ventana: aquí es donde se toca la cola y
// el registro, que son de este hilo y de nadie más.
void VigilanteDelPortapapeles::conLoQueSalio(const QString& texto,
                                             const LoQueSalio& salio) {
    if (salio.esUnaCredencial) {
        // Ni se encola, ni se apunta, ni se resume: apuntar que existió sería
        // contestarle que sí a quien dijo que eso no existe para nadie.
        emit seBloqueo();
        return;
    }

    const QString reconocido = salio.reconocido;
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

// Esperar a que acabe de mirar. **Solo para pruebas.**
//
// En la ventana nadie espera —de eso va este cambio—, pero una prueba que mire
// la cola justo después de copiar estaría mirando el estado de antes.
bool VigilanteDelPortapapeles::esperarAQueAcabe(int topeMs) {
    QElapsedTimer reloj;
    reloj.start();

    // **Primero se deja llegar el aviso.**
    //
    // En Windows, `dataChanged` viene por un mensaje de ventana: no llega en el
    // momento de copiar, llega cuando alguien atiende la cola. Sin este
    // respiro, esperar «a que acabe» volvia enseguida porque todavia no habia
    // empezado nada, y la prueba miraba la cola vacia y se lo creia.
    const quint64 elDeAntes = m_cual;
    // Y ahora hay dos esperas: la del aviso y **el respiro que se le da al que
    // copió** antes de abrir el portapapeles. Sin contar la segunda, esto
    // volvia mientras el reloj todavia estaba corriendo.
    while (m_cual == elDeAntes && m_mirando == 0
           && (!m_espera || !m_espera->isActive()) && reloj.elapsed() < 500)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);

    while (m_espera && m_espera->isActive() && reloj.elapsed() < topeMs)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);

    while (m_mirando > 0 && reloj.elapsed() < topeMs)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    return m_mirando == 0;
}

}  // namespace lemon
