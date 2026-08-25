#include "Banco.h"

#include <QElapsedTimer>
#include <QJsonArray>
#include <QMap>
#include <QThread>

#include <algorithm>

#ifdef Q_OS_WIN
#include <windows.h>
// `psapi.h` va **después** de `windows.h`: por sí solo no compila.
#include <psapi.h>
#endif

namespace lemon {
namespace {

// El registro. Un `QMap` y no un `QHash` a propósito: el orden de los módulos en
// el informe tiene que ser el mismo entre dos vueltas, o comparar es adivinar
// cuál era cuál.
QMap<QString, Banco::Modulo>& elRegistro() {
    static QMap<QString, Banco::Modulo> suyo;
    return suyo;
}

int& laLentitudPuesta() {
    static int suya = 0;
    return suya;
}

// El tiempo de CPU de **este** proceso, en milisegundos.
double cpuDelProceso() {
#ifdef Q_OS_WIN
    FILETIME creado{}, salido{}, enNucleo{}, enUsuario{};
    if (!::GetProcessTimes(::GetCurrentProcess(), &creado, &salido, &enNucleo,
                           &enUsuario))
        return 0;
    const auto comoNumero = [](const FILETIME& f) {
        return (qulonglong(f.dwHighDateTime) << 32) | f.dwLowDateTime;
    };
    // Los `FILETIME` van en unidades de 100 ns.
    return double(comoNumero(enNucleo) + comoNumero(enUsuario)) / 10000.0;
#else
    return 0;
#endif
}

// El pico de memoria de este proceso, en MB. **Pico y no final**: lo que hay que
// saber es cuánto llegó a pedir, no cuánto le quedaba puesto al terminar.
double picoDeMemoria() {
#ifdef Q_OS_WIN
    PROCESS_MEMORY_COUNTERS datos{};
    datos.cb = sizeof(datos);
    if (!::GetProcessMemoryInfo(::GetCurrentProcess(), &datos, sizeof(datos)))
        return 0;
    return double(datos.PeakWorkingSetSize) / (1024.0 * 1024.0);
#else
    return 0;
#endif
}

double medianaDe(QList<double> muestras) {
    if (muestras.isEmpty()) return 0;
    std::sort(muestras.begin(), muestras.end());
    const int n = int(muestras.size());
    if (n % 2 == 1) return muestras.at(n / 2);
    return (muestras.at(n / 2 - 1) + muestras.at(n / 2)) / 2.0;
}

}  // namespace

// ── lo que se guarda ────────────────────────────────────────────────────────

QJsonObject Medicion::aJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("module"), modulo);
    o.insert(QStringLiteral("what"), que);
    o.insert(QStringLiteral("unit"), unidad);
    o.insert(QStringLiteral("median"), mediana);
    o.insert(QStringLiteral("worst"), peor);
    o.insert(QStringLiteral("samples"), muestras);
    o.insert(QStringLiteral("cpuMs"), cpuMs);
    o.insert(QStringLiteral("peakMB"), picoMB);
    o.insert(QStringLiteral("limit"), limite);
    return o;
}

Medicion Medicion::desdeJson(const QJsonObject& o) {
    Medicion m;
    m.modulo = o.value(QStringLiteral("module")).toString();
    m.que = o.value(QStringLiteral("what")).toString();
    m.unidad = o.value(QStringLiteral("unit")).toString(QStringLiteral("ms"));
    m.mediana = o.value(QStringLiteral("median")).toDouble();
    m.peor = o.value(QStringLiteral("worst")).toDouble();
    m.muestras = o.value(QStringLiteral("samples")).toInt();
    m.cpuMs = o.value(QStringLiteral("cpuMs")).toDouble();
    m.picoMB = o.value(QStringLiteral("peakMB")).toDouble();
    m.limite = o.value(QStringLiteral("limit")).toDouble();
    return m;
}

QJsonObject ComoEstabaElEquipo::aJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("backgroundCpu"), cpuDeFondo);
    o.insert(QStringLiteral("cores"), nucleos);
    return o;
}

ComoEstabaElEquipo ComoEstabaElEquipo::desdeJson(const QJsonObject& o) {
    ComoEstabaElEquipo c;
    c.cpuDeFondo = o.value(QStringLiteral("backgroundCpu")).toDouble();
    c.nucleos = o.value(QStringLiteral("cores")).toInt();
    return c;
}

QJsonObject Vuelta::aJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("when"), cuando);
    o.insert(QStringLiteral("machine"), equipo);
    o.insert(QStringLiteral("version"), version);
    o.insert(QStringLiteral("machineState"), comoEstaba.aJson());
    QJsonArray cuales;
    for (const Medicion& m : mediciones) cuales.append(m.aJson());
    o.insert(QStringLiteral("measurements"), cuales);
    QJsonArray reiniciado;
    for (const QString& q : loQueSeReinicia) reiniciado.append(q);
    o.insert(QStringLiteral("reset"), reiniciado);
    return o;
}

Vuelta Vuelta::desdeJson(const QJsonObject& o) {
    Vuelta v;
    v.cuando = o.value(QStringLiteral("when")).toString();
    v.equipo = o.value(QStringLiteral("machine")).toString();
    v.version = o.value(QStringLiteral("version")).toString();
    v.comoEstaba =
        ComoEstabaElEquipo::desdeJson(o.value(QStringLiteral("machineState")).toObject());
    for (const QJsonValue& x : o.value(QStringLiteral("measurements")).toArray())
        v.mediciones.append(Medicion::desdeJson(x.toObject()));
    for (const QJsonValue& x : o.value(QStringLiteral("reset")).toArray())
        v.loQueSeReinicia.append(x.toString());
    return v;
}

// ── el registro ─────────────────────────────────────────────────────────────

void Banco::registrar(const QString& modulo, Modulo como) {
    if (modulo.isEmpty() || !como) return;
    elRegistro().insert(modulo, std::move(como));
}

QStringList Banco::modulos() { return elRegistro().keys(); }

void Banco::ponerUnaLentitud(int ms) { laLentitudPuesta() = qMax(0, ms); }
int Banco::laLentitud() { return laLentitudPuesta(); }

// ── cómo está el equipo ─────────────────────────────────────────────────────
//
// Se mira **antes** de empezar. Tres de los cuatro fallos previos eran ruido de
// fondo y se perdieron horas decidiendo si eran reales; con esto apuntado, la
// pregunta se contesta mirando el informe.
ComoEstabaElEquipo Banco::mirarElEquipo() {
    ComoEstabaElEquipo como;
    como.nucleos = QThread::idealThreadCount();

#ifdef Q_OS_WIN
    const auto comoNumero = [](const FILETIME& f) {
        return double((qulonglong(f.dwHighDateTime) << 32) | f.dwLowDateTime);
    };
    FILETIME parado1{}, enNucleo1{}, enUsuario1{};
    if (!::GetSystemTimes(&parado1, &enNucleo1, &enUsuario1)) return como;

    // Trescientos milisegundos bastan para saber si hay algo comiéndose el
    // equipo, y no retrasan la vuelta lo bastante como para que moleste.
    ::Sleep(300);

    FILETIME parado2{}, enNucleo2{}, enUsuario2{};
    if (!::GetSystemTimes(&parado2, &enNucleo2, &enUsuario2)) return como;

    const double parado = comoNumero(parado2) - comoNumero(parado1);
    const double todo = (comoNumero(enNucleo2) - comoNumero(enNucleo1))
                        + (comoNumero(enUsuario2) - comoNumero(enUsuario1));
    if (todo > 0) como.cpuDeFondo = qBound(0.0, 1.0 - parado / todo, 1.0);
#endif
    return como;
}

// ── medir ───────────────────────────────────────────────────────────────────

Medicion Banco::medir(const QString& modulo, const QString& que,
                      const std::function<void()>& hacerlo, int cuantas,
                      double limite) {
    Medicion m;
    m.modulo = modulo;
    m.que = que;
    m.unidad = QStringLiteral("ms");
    m.limite = limite;
    if (!hacerlo) return m;

    // **Calentar y descartar.** La primera vuelta paga la caché fría, el
    // cargador y la primera reserva de memoria: mezclarla con las demás da un
    // número que no es ni lo uno ni lo otro.
    for (int n = 0; n < 2; ++n) hacerlo();

    const double cpuAntes = cpuDelProceso();
    QList<double> muestras;
    muestras.reserve(cuantas);

    for (int n = 0; n < qMax(1, cuantas); ++n) {
        QElapsedTimer reloj;
        reloj.start();
        hacerlo();
        // La lentitud de mentira, para las pruebas del propio banco.
        if (laLentitudPuesta() > 0) QThread::msleep(laLentitudPuesta());
        muestras.append(double(reloj.nsecsElapsed()) / 1e6);
    }

    m.muestras = int(muestras.size());
    m.mediana = medianaDe(muestras);
    m.peor = *std::max_element(muestras.begin(), muestras.end());
    m.cpuMs = cpuDelProceso() - cpuAntes;
    m.picoMB = picoDeMemoria();
    return m;
}

Medicion Banco::medirCifra(const QString& modulo, const QString& que,
                           const QString& unidad,
                           const std::function<double()>& cuanto, int cuantas,
                           double limite) {
    Medicion m;
    m.modulo = modulo;
    m.que = que;
    m.unidad = unidad;
    m.limite = limite;
    if (!cuanto) return m;

    // **Calentar solo cuando compensa.**
    //
    // Una medicion que se toma una o dos veces suele ser cara —montar un indice
    // de cien mil, generar cuatrocientas mil rutas— y calentarla es pagarla otra
    // vez entera para nada: lo que hay dentro ya arrastra su propio arranque, y
    // la primera vuelta no es distinta de la segunda porque no hay cache que
    // llenar. Con tres muestras o mas si compensa, que ahi el arranque si se
    // nota y mezclarlo da un numero que no es ni lo uno ni lo otro.
    if (cuantas >= 3) cuanto();

    const double cpuAntes = cpuDelProceso();
    QList<double> muestras;
    for (int n = 0; n < qMax(1, cuantas); ++n) muestras.append(cuanto());

    m.muestras = int(muestras.size());
    m.mediana = medianaDe(muestras);
    m.peor = *std::max_element(muestras.begin(), muestras.end());
    m.cpuMs = cpuDelProceso() - cpuAntes;
    m.picoMB = picoDeMemoria();
    return m;
}

// ── correr ──────────────────────────────────────────────────────────────────

Vuelta Banco::correr(const QString& modulo) {
    Vuelta v;
    v.comoEstaba = mirarElEquipo();

    for (auto it = elRegistro().constBegin(); it != elRegistro().constEnd(); ++it) {
        if (!modulo.isEmpty() && it.key() != modulo) continue;
        v.mediciones += it.value()();
    }
    return v;
}

}  // namespace lemon
